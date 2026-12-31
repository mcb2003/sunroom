// SPDX-License-Identifier: GPL-3.0-only

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/ElementDocument.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_video.h>
#include <Sunfoil/GLib/Application.h>
#include <Sunfoil/Window.h>
#include <giomm/appinfo.h>
#include <giomm/init.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

struct App {
	std::string id;
	std::string name;
	Glib::RefPtr<Gio::AppInfo> info;
};

class LauncherWindow final : public Sunfoil::Window {
public:
	explicit LauncherWindow(Sunfoil::Application& application) : Window(application, {.title = "Sunpane"})
	{
		for (const auto& info : Gio::AppInfo::get_all())
		{
			if (info->should_show())
				apps.push_back({info->get_id(), info->get_display_name(), info});
		}

		std::ranges::sort(apps, [](const App& a, const App& b) {
			const int order = g_utf8_collate(a.name.c_str(), b.name.c_str());
			return order == 0 ? a.id < b.id : order < 0;
		});
		if (apps.empty())
			status = "No applications found.";

		auto& context = GetContext();
		auto model = context.CreateDataModel("launcher");
		auto app = model.RegisterStruct<App>();
		app.RegisterMember("id", &App::id);
		app.RegisterMember("name", &App::name);
		model.RegisterArray<std::vector<App>>();
		model.Bind("apps", &apps);
		model.Bind("status", &status);
		model.BindEventCallback("launch", &LauncherWindow::Launch, this);

		auto* document = context.LoadDocument("title:sunpane.rml");
		if (!document)
			throw std::runtime_error("Could not load sunpane.rml");

		document->Show();
		context.Update();
		if (!apps.empty())
			document->GetElementById(apps.front().id)->Focus(true);
	}

private:
	void Launch(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList& arguments)
	{
		const auto app = std::ranges::find(apps, arguments.front().Get<Rml::String>(), &App::id);
		if (app == apps.end())
			return;

		status.clear();
		try
		{
			if (!app->info->launch(std::vector<Glib::RefPtr<Gio::File>>{}))
				status = "Could not launch " + app->name + ".";
		}
		catch (const Glib::Error& error)
		{
			status = "Could not launch " + app->name + ".";
			std::fprintf(stderr, "Sunpane: %s\n", error.what());
		}
		model.DirtyVariable("status");
	}

	std::vector<App> apps;
	std::string status;
};

class Launcher final : public Sunfoil::GLib::Application {
public:
	explicit Launcher(std::string assets) : Glib::ObjectBase(typeid(Launcher)),
		Application("org.sunroom.Sunpane", Flags::NONE, std::move(assets)) {}

	int Run(int argc, char** argv)
	{
		const int result = run(argc, argv);
		return startup_failed ? 1 : result;
	}

private:
	void on_activate() override
	{
		if (window && window->GetNativeWindow())
		{
			SDL_RaiseWindow(window->GetNativeWindow());
			return;
		}

		try
		{
			auto& sunfoil = GetSunfoil();
			if (!Rml::LoadFontFace("title:fonts/LatoLatin-Regular.ttf"))
				throw std::runtime_error("Could not load Sunpane's font");
			window.emplace(sunfoil);
		}
		catch (const std::exception& error)
		{
			std::fprintf(stderr, "Sunpane: %s\n", error.what());
			startup_failed = true;
			quit();
		}
	}

	std::optional<LauncherWindow> window;
	bool startup_failed = false;
};

} // namespace

int main(int argc, char* argv[])
{
	const char* base_path = SDL_GetBasePath();
	if (!base_path)
	{
		std::fprintf(stderr, "Sunpane: %s\n", SDL_GetError());
		return 1;
	}

	Gio::init();
	const auto assets = (std::filesystem::path(base_path) / SUNPANE_ASSET_PATH).lexically_normal();
	auto launcher = Glib::make_refptr_for_instance(new Launcher(assets.string()));
	return launcher->Run(argc, argv);
}
