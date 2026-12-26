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
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
		throw std::runtime_error(SDL_GetError());

	active = true;
}

Application::Data::SdlSession::~SdlSession()
{
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
	active = false;
}

Application::Data::Data(const Options& options, std::vector<std::unique_ptr<Rml::FileInterface>> providers) :
	sdl(options.app_id), files(std::move(providers))
{
	files.AddProvider(OpenTitleResources(options.resource_root));
}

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
Application::Application(Options options, std::vector<std::unique_ptr<Rml::FileInterface>> providers) :
	data(std::make_unique<Data>(options, std::move(providers)))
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

bool Application::OnEvent(const SDL_Event& event)
{
	if (event.type != SDL_EVENT_QUIT)
		return false;

	Quit();
	return true;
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
			if (event.type == data->wake_event)
				window.data->needs_update = true;
			else if (auto* target = SDL_GetWindowFromEvent(&event))
			{
				if (target == window.GetNativeWindow())
					window.DispatchEvent(event);
			}
			else
				OnEvent(event);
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
