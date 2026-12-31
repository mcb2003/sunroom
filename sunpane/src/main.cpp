// SPDX-License-Identifier: GPL-3.0-only

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/ElementDocument.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_video.h>
#include <Sunfoil/GLib/Application.h>
#include <Sunfoil/Resources.h>
#include <Sunfoil/Window.h>
#include <giomm/appinfo.h>
#include <giomm/fileicon.h>
#include <giomm/init.h>
#include <giomm/themedicon.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

extern "C" {
#include <nkutils-xdg-theme.h>
}

namespace {

struct App {
	std::string id;
	std::string name;
	std::string icon;
	Glib::RefPtr<Gio::AppInfo> info;
};

std::string FindIcon(NkXdgThemeContext* theme, const char* name, int scale)
{
	// Use the desktop's theme preferences without prepending a Sunpane theme.
	const char* const themes[] = {nullptr};
	const std::unique_ptr<char, decltype(&g_free)> path(
		nk_xdg_theme_get_icon(theme, themes, nullptr, name, 48, scale, true), g_free);
	return path ? std::string("file:") + path.get() : std::string();
}

std::string AppIcon(const Gio::AppInfo& app, NkXdgThemeContext* theme, int scale)
{
	const auto icon = app.get_icon();
	if (auto file = std::dynamic_pointer_cast<const Gio::FileIcon>(icon))
	{
		const auto path = file->get_file()->get_path();
		if (g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR))
			return "file:" + path;
	}
	if (auto themed = std::dynamic_pointer_cast<const Gio::ThemedIcon>(icon))
	{
		for (const auto& name : themed->get_names())
		{
			auto path = FindIcon(theme, name.c_str(), scale);
			if (!path.empty())
				return path;
		}
	}
	return FindIcon(theme, "application-x-executable", scale);
}

std::vector<std::unique_ptr<Rml::FileInterface>> IconResources()
{
	std::vector<std::unique_ptr<Rml::FileInterface>> providers;
	providers.push_back(Sunfoil::OpenFileResources());
	return providers;
}

class LauncherWindow final : public Sunfoil::Window {
public:
	explicit LauncherWindow(Sunfoil::Application& application) : Window(application, {.title = "Sunpane"})
	{
		auto& context = GetContext();
		const int scale = static_cast<int>(std::ceil(context.GetDensityIndependentPixelRatio()));
		const std::unique_ptr<NkXdgThemeContext, decltype(&nk_xdg_theme_context_free)> theme(
			nk_xdg_theme_context_new(nullptr, nullptr), nk_xdg_theme_context_free);
		for (const auto& info : Gio::AppInfo::get_all())
		{
			if (info->should_show())
				apps.push_back({info->get_id(), info->get_display_name(), AppIcon(*info, theme.get(), scale), info});
		}

		std::ranges::sort(apps, [](const App& a, const App& b) {
			const int order = g_utf8_collate(a.name.c_str(), b.name.c_str());
			return order == 0 ? a.id < b.id : order < 0;
		});
		if (apps.empty())
			status = "No applications found.";

		auto model = context.CreateDataModel("launcher");
		auto app = model.RegisterStruct<App>();
		app.RegisterMember("id", &App::id);
		app.RegisterMember("name", &App::name);
		app.RegisterMember("icon", &App::icon);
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
		Application("org.sunroom.Sunpane", Flags::NONE, std::move(assets), IconResources()) {}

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
