// SPDX-License-Identifier: MIT

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <SDL3/SDL.h>
#include <Sunfoil/Application.h>
#include <Sunfoil/Window.h>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>

namespace {

void Check(bool condition, const char* message)
{
	if (!condition)
		throw std::runtime_error(message);
}

class TestWindow final : public Sunfoil::Window {
public:
	explicit TestWindow(Sunfoil::Application& app) : Window(app, {.title = "Test window"})
	{
		auto* document = GetContext().LoadDocumentFromMemory(
			"<rml><body style='background: #3172a5'></body></rml>");
		Check(document, "Could not create the test document");
		document->Show();
	}

	int keys = 0;
	bool veto_close = false;

private:
	bool OnEvent(const SDL_Event& event) override
	{
		if (event.type == SDL_EVENT_KEY_DOWN)
		{
			++keys;
			return true;
		}
		if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && veto_close)
			return true;
		return Window::OnEvent(event);
	}
};

void Send(TestWindow& window, Uint32 type)
{
	SDL_Event event{};
	const auto id = SDL_GetWindowID(window.GetNativeWindow());
	event.type = type;
	if (type == SDL_EVENT_KEY_DOWN)
	{
		event.key.windowID = id;
		event.key.key = SDLK_RIGHT;
	}
	else
		event.window.windowID = id;
	Check(SDL_PushEvent(&event), SDL_GetError());
}

class TestApplication final : public Sunfoil::Application {
public:
	Uint32 tick = SDL_RegisterEvents(1);
	TestWindow* closing = nullptr;
	TestWindow* survivor = nullptr;
	std::string closing_context;

private:
	bool OnEvent(const SDL_Event& event) override
	{
		if (event.type != tick)
			return Application::OnEvent(event);
		switch (phase)
		{
		case 0:
			Send(*closing, SDL_EVENT_KEY_DOWN);
			Send(*survivor, SDL_EVENT_KEY_DOWN);
			closing->veto_close = true;
			Send(*closing, SDL_EVENT_WINDOW_CLOSE_REQUESTED);
			break;
		case 1:
			if (closing->keys == 0 || survivor->keys == 0)
				return true;
			Check(closing->keys == 1 && survivor->keys == 1, "Key went to the wrong window");
			Check(closing->GetNativeWindow(), "Close veto was ignored");
			closing->veto_close = false;
			Send(*closing, SDL_EVENT_WINDOW_CLOSE_REQUESTED);
			break;
		case 2:
			if (closing->GetNativeWindow())
				return true;
			Check(!Rml::GetContext(closing_context), "Closed context is still registered");
			Check(survivor->GetNativeWindow(), "Accepted close destroyed the other window");
			Send(*survivor, SDL_EVENT_KEY_DOWN);
			break;
		case 3:
			if (survivor->keys == 1)
				return true;
			Check(survivor->keys == 2, "Surviving window stopped receiving input");
			Send(*survivor, SDL_EVENT_WINDOW_CLOSE_REQUESTED);
			break;
		default: return true;
		}
		++phase;
		return true;
	}

	int phase = 0;
};

} // namespace

int main(int argc, char** argv)
{
	try
	{
		TestApplication app;
		Check(app.tick != 0, SDL_GetError());
		TestWindow first(app), second(app);
		const bool close_first = argc > 1 && std::string(argv[1]) == "first";
		app.closing = close_first ? &first : &second;
		app.survivor = close_first ? &second : &first;
		app.closing_context = app.closing->GetContext().GetName();
		Check(app.closing_context != app.survivor->GetContext().GetName(), "Contexts share a name");

		std::jthread ticker([type = app.tick](std::stop_token stop) {
			using namespace std::chrono_literals;
			while (!stop.stop_requested())
			{
				std::this_thread::sleep_for(40ms);
				SDL_Event event{};
				event.type = type;
				SDL_PushEvent(&event);
			}
		});
		const int status = app.Run();
		Check(!app.survivor->GetNativeWindow(), "Application exited while a window was open");
		return status;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
}
