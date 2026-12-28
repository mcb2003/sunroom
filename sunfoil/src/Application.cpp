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
	bridge.emplace([this](Rml::AccessibilityContext* target) { Wake(target); });
	bridge->RegisterStandardElementSemantics();
	styles.emplace();
}

Application::Data::~Data()
{
	// RmlUi still uses the interfaces and plugins during shutdown.
	if (rml_initialised)
		Rml::Shutdown();
}

void Application::Data::Wake(Rml::AccessibilityContext* target) const noexcept
{
	SDL_Event event{};
	event.type = wake_event;
	// The accessibility callback can run off-thread. Carry its context as an opaque token.
	event.user.data1 = target;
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

void Application::RunTurn()
{
	SDL_Event event{};
	// Dispatch pending input and wake events before updating the UI. Limit the
	// batch so a steady stream of input can't starve ready frames.
	for (int i = 0; i < 128 && !data->quit_requested && SDL_PollEvent(&event); ++i)
	{
		if (event.type == data->wake_event)
		{
			for (auto [id, window] : data->windows)
			{
				if (!event.user.data1 || event.user.data1 == window->data->accessibility)
					window->data->needs_update = true;
			}
		}
		else if (auto* target = SDL_GetWindowFromEvent(&event))
		{
			const auto found = data->windows.find(SDL_GetWindowID(target));
			if (found != data->windows.end() && !found->second->data->close_requested)
				found->second->DispatchEvent(event);
		}
		else
			OnEvent(event);
	}

	// Snapshot the IDs before running window callbacks. Opening or closing
	// windows can invalidate iterators into the registry.
	std::vector<SDL_WindowID> window_ids;
	window_ids.reserve(data->windows.size());
	for (auto [id, window] : data->windows)
		window_ids.push_back(id);

	// Update windows with new work or a due UI timer, then present any ready
	// redraws. Finish deferred closes after update callbacks have returned.
	for (auto id : window_ids)
	{
		if (data->quit_requested)
			break;
		const auto found = data->windows.find(id);
		if (found == data->windows.end())
			continue;
		auto& window = *found->second;
		auto& state = *window.data;
		if (!state.close_requested && (state.needs_update || Clock::now() >= state.update_deadline))
			state.Update();
		if (state.close_requested)
		{
			window.FinishClose();
			continue;
		}
		if (data->quit_requested)
			break;

		const bool drawable = state.CanDraw();
		if (state.redraw && drawable && Clock::now() >= state.frame_retry_at)
			state.Render();

		// Pace immediate animation updates when presentation is unavailable.
		const auto now = Clock::now();
		if (state.update_deadline <= now)
		{
			if (!drawable)
				state.update_deadline = now + 33ms;
			else if (state.frame_retry_at > now)
				state.update_deadline = state.frame_retry_at;
		}
	}
}

int Application::WaitTimeout() const
{
	if (data->quit_requested)
		return 0;

	// The earliest UI update or frame retry bounds how long the event loop
	// can wait. A pending update or close is ready immediately.
	auto deadline = TimePoint::max();
	for (auto [id, window] : data->windows)
	{
		const auto& state = *window->data;
		if (state.needs_update || state.close_requested)
			return 0;
		deadline = std::min(deadline, state.update_deadline);
		if (state.redraw && state.CanDraw())
			deadline = std::min(deadline, state.frame_retry_at);
	}
	return WaitMilliseconds(deadline);
}

bool Application::HasWindows() const
{
	return !data->windows.empty();
}

bool Application::QuitRequested() const
{
	return data->quit_requested;
}

int Application::Run()
{
	if (std::exchange(data->started, true))
		throw std::logic_error("Sunfoil's application loop can only run once");
	OnStart();

	// Standalone mode waits in SDL between turns. An external event loop
	// can drive the same nonblocking turn and handle waiting itself.
	while (!QuitRequested() && HasWindows())
	{
		RunTurn();

		// A callback may have quit or closed the last window during this turn.
		if (!QuitRequested() && HasWindows())
			SDL_WaitEventTimeout(nullptr, WaitTimeout());
	}
	return 0;
}

} // namespace Sunfoil
