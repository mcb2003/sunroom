// SPDX-License-Identifier: MIT

#include <Sunfoil/GLib/Application.h>
#include <Sunfoil/Window.h>
#include <SDL3/SDL.h>
#include <giomm/applicationcommandline.h>
#include <giomm/init.h>
#include <glibmm/main.h>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {

void Check(bool condition, const char* message)
{
	if (!condition)
		throw std::runtime_error(message);
}

class TestApplication final : public Sunfoil::GLib::Application {
public:
	TestApplication() : Glib::ObjectBase(typeid(TestApplication)),
		Application("org.sunroom.GLibTest", Flags::HANDLES_COMMAND_LINE) {}

private:
	void on_startup() override
	{
		Gio::Application::on_startup();
		add_action("close", [this] {
			CheckMainThread();
			window->Close();
			Glib::signal_timeout().connect([this] {
				if (window->GetNativeWindow())
					return true;
				Report("closed");
				return false;
			}, 20);
		});
	}

	void on_activate() override
	{
		CheckMainThread();
		++activations;
		if (window)
			return;

		hold(); // Keep running after the window releases its hold.
		window = std::make_unique<Sunfoil::Window>(GetSunfoil(), Sunfoil::Window::Options{.title = "GLib test"});
		sdl_event = SDL_RegisterEvents(1);
		Check(sdl_event != 0, SDL_GetError());
		sender = std::jthread([type = sdl_event] {
			using namespace std::chrono_literals;
			std::this_thread::sleep_for(150ms);
			SDL_Event event{};
			event.type = type;
			SDL_PushEvent(&event);
		});

		Glib::signal_timeout().connect_once([this] {
			CheckMainThread();
			timer_seen = true;
			ReportReady();
		}, 300);
	}

	int on_command_line(const Glib::RefPtr<Gio::ApplicationCommandLine>& command_line) override
	{
		CheckMainThread();
		int argc = 0;
		std::unique_ptr<char*, decltype(&g_strfreev)> argv(command_line->get_arguments(argc), g_strfreev);
		if (argc == 2 && std::string_view(argv.get()[1]) == "--finish")
		{
			Check(activations == 2, "Remote activation did not reach the primary");
			Check(window && !window->GetNativeWindow(), "Exported action did not close the window");
			Check(sdl_seen && timer_seen, "SDL and GLib did not both dispatch");
			release();
			return 17;
		}

		activate();
		return 0;
	}

	bool OnEvent(const SDL_Event& event) override
	{
		if (event.type != sdl_event)
			return Application::OnEvent(event);

		CheckMainThread();
		sdl_seen = true;
		ReportReady();
		return true;
	}

	void CheckMainThread() const
	{
		Check(main_thread == std::this_thread::get_id(), "Callback did not run on the main thread");
	}

	void ReportReady() const
	{
		if (sdl_seen && timer_seen)
			Report("ready");
	}

	static void Report(const char* message)
	{
		std::puts(message);
		std::fflush(stdout);
	}

	const std::thread::id main_thread = std::this_thread::get_id();
	std::unique_ptr<Sunfoil::Window> window;
	std::jthread sender;
	Uint32 sdl_event = 0;
	int activations = 0;
	bool sdl_seen = false;
	bool timer_seen = false;
};

} // namespace

int main(int argc, char** argv)
{
	Gio::init();
	auto app = Glib::make_refptr_for_instance(new TestApplication());
	return app->run(argc, argv);
}
