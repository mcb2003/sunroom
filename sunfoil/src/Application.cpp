// SPDX-License-Identifier: MIT

#include "ApplicationData.h"
#include "WindowData.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <Sunfoil/Resources.h>
#include <algorithm>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <utility>

namespace Sunfoil {
namespace {

using namespace std::chrono_literals;

int WaitMilliseconds(TimePoint deadline)
{
	if (deadline == TimePoint::max())
		return -1;

	const auto delay = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count();
	return static_cast<int>(std::clamp(delay, decltype(delay)(0), decltype(delay)(std::numeric_limits<int>::max())));
}

} // namespace

Application::Data::SdlSession::SdlSession(const std::string& app_id)
{
	if (active)
		throw std::logic_error("Only one Sunfoil application may run in a process");

	if (!app_id.empty() && !SDL_SetAppMetadataProperty(SDL_PROP_APP_METADATA_IDENTIFIER_STRING, app_id.c_str()))
		throw std::runtime_error(SDL_GetError());

	SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
		throw std::runtime_error(SDL_GetError());

	active = true;
}

Application::Data::SdlSession::~SdlSession()
{
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
	active = false;
}

Application::Data::Data(const Options& options, std::unique_ptr<ResourceProvider> custom_provider) :
	sdl(options.app_id),
	provider(custom_provider ? std::move(custom_provider) : OpenTitleResources(options.resource_root)), files(*provider)
{}

void Application::Data::Initialise()
{
	wake_event = SDL_RegisterEvents(1);
	if (!wake_event)
		throw std::runtime_error(SDL_GetError());

	Rml::SetSystemInterface(&system);
	Rml::SetFileInterface(&files);
	Rml::SetFontEngineInterface(&fonts);
	if (!Rml::Initialise())
		throw std::runtime_error("Could not initialise RmlUi");
	rml_initialised = true;

	fonts.RegisterLanguage("en", "Latn", TextFlowDirection::LeftToRight);
	fonts.RegisterLanguage("ar", "Arab", TextFlowDirection::RightToLeft);
	fonts.RegisterLanguage("hi", "Deva", TextFlowDirection::LeftToRight);
	bridge.emplace([this](Rml::AccessibilityContext*) { Wake(); });
	bridge->RegisterStandardElementSemantics();
	styles.emplace();
}

Application::Data::~Data()
{
	// RmlUi still uses the interfaces and plugins during shutdown.
	if (rml_initialised)
		Rml::Shutdown();
}

void Application::Data::Wake() const noexcept
{
	SDL_Event event{};
	event.type = wake_event;
	SDL_PushEvent(&event);
}

Application::Application() : Application(Options{}) {}
Application::Application(Options options) : Application(std::move(options), {}) {}
Application::Application(Options options, std::unique_ptr<ResourceProvider> resources) :
	data(std::make_unique<Data>(options, std::move(resources)))
{
	data->Initialise();
}
Application::~Application() = default;

void Application::Quit()
{
	data->quit_requested = true;
}

void Application::Wake() noexcept
{
	data->Wake();
}

int Application::Run()
{
	if (std::exchange(data->started, true))
		throw std::logic_error("Sunfoil's application loop can only run once");
	OnStart();

	SDL_Event event{};
	bool have_event = false;
	while (!data->quit_requested && data->window)
	{
		// Limit the batch so high-rate motion cannot starve ready frames.
		for (int i = 0; i < 128 && data->window && !data->quit_requested; ++i)
		{
			if (!std::exchange(have_event, false) && !SDL_PollEvent(&event))
				break;

			auto& window = *data->window;
			auto& state = *window.data;
			if (event.type == data->wake_event)
			{
				state.needs_update = true;
				continue;
			}
			if (event.type == SDL_EVENT_QUIT)
			{
				if (window.OnCloseRequested())
					Quit();
				continue;
			}
			if (SDL_GetWindowFromEvent(&event) != state.native.get())
				continue;

			switch (event.type)
			{
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				if (window.OnCloseRequested())
					Quit();
				break;
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
			case SDL_EVENT_WINDOW_FOCUS_LOST:
			{
				const bool focused = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
				state.accessibility->SetWindowFocus(focused);
				if (!focused)
					state.context->ProcessMouseLeave();
				state.needs_update = true;
				window.OnFocusChanged(focused);
				break;
			}
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
				state.Resize();
				state.needs_update = true;
				state.frame_retry_at = TimePoint::min();
				window.OnResize(state.pixels.x, state.pixels.y);
				break;
			case SDL_EVENT_WINDOW_EXPOSED:
			case SDL_EVENT_WINDOW_RESTORED:
			case SDL_EVENT_WINDOW_SHOWN:
				state.redraw = true;
				state.frame_retry_at = TimePoint::min();
				break;
			case SDL_EVENT_TEXT_EDITING:
				state.ime.HandleEdit(event.edit);
				state.needs_update = true;
				break;
			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
			case SDL_EVENT_TEXT_INPUT:
			case SDL_EVENT_MOUSE_MOTION:
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			case SDL_EVENT_MOUSE_WHEEL:
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
				RmlSDL::InputEventHandler(state.context, state.native.get(), event);
				state.needs_update = true;
				break;
			default: break;
			}
		}

		if (data->quit_requested || !data->window)
			break;

		auto& state = *data->window->data;
		if (state.needs_update || Clock::now() >= state.update_deadline)
			state.Update();
		if (data->quit_requested || !data->window)
			break;

		const bool drawable = state.CanDraw();
		if (state.redraw && drawable && Clock::now() >= state.frame_retry_at)
			state.Render();
		if (data->quit_requested || !data->window)
			break;

		// A continuous animation may request another update immediately.
		// Pace it while presentation is unavailable, but still wake on input.
		const auto now = Clock::now();
		if (state.update_deadline <= now)
		{
			if (!drawable)
				state.update_deadline = now + 33ms;
			else if (state.frame_retry_at > now)
				state.update_deadline = state.frame_retry_at;
		}

		auto deadline = state.update_deadline;
		if (state.redraw && drawable)
			deadline = std::min(deadline, state.frame_retry_at);

		have_event = SDL_WaitEventTimeout(&event, WaitMilliseconds(deadline));
	}
	return 0;
}

} // namespace Sunfoil
