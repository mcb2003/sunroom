// SPDX-License-Identifier: GPL-3.0-only

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ScrollTypes.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_video.h>
#include <Sunfoil/GLib/Application.h>
#include <Sunfoil/Resources.h>
#include <Sunfoil/Window.h>
#include <giomm/appinfo.h>
#include <giomm/appinfomonitor.h>
#include <giomm/fileicon.h>
#include <giomm/init.h>
#include <giomm/themedicon.h>
#include <sigc++/connection.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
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

std::vector<App> ReadApps(int scale)
{
	const std::unique_ptr<NkXdgThemeContext, decltype(&nk_xdg_theme_context_free)> theme(
		nk_xdg_theme_context_new(nullptr, nullptr), nk_xdg_theme_context_free);
	std::vector<App> apps;
	for (const auto& info : Gio::AppInfo::get_all())
	{
		if (info->should_show())
			apps.push_back({info->get_id(), info->get_display_name(), AppIcon(*info, theme.get(), scale), info});
	}

	std::ranges::sort(apps, [](const App& a, const App& b) {
		const int order = g_utf8_collate(a.name.c_str(), b.name.c_str());
		return order == 0 ? a.id < b.id : order < 0;
	});
	return apps;
}

class LauncherWindow final : public Sunfoil::Window {
public:
	explicit LauncherWindow(Sunfoil::Application& application) :
		Window(application, {.title = "Sunpane"}), application(application)
	{
		auto& context = GetContext();
		auto binding = context.CreateDataModel("launcher");
		auto app = binding.RegisterStruct<App>();
		app.RegisterMember("id", &App::id);
		app.RegisterMember("name", &App::name);
		app.RegisterMember("icon", &App::icon);
		binding.RegisterArray<std::vector<App>>();
		binding.Bind("apps", &apps);
		binding.Bind("status", &status);
		binding.BindEventCallback("launch", &LauncherWindow::Launch, this);
		model = binding.GetModelHandle();

		document = context.LoadDocument("title:sunpane.rml");
		if (!document)
			throw std::runtime_error("Could not load sunpane.rml");

		document->Show();
		monitor = Gio::AppInfoMonitor::get();
		app_changes = monitor->signal_changed().connect([this] { Refresh(); });
		Refresh();
	}

	~LauncherWindow() override
	{
		app_changes.disconnect();
	}

private:
	void Refresh()
	{
		if (!GetNativeWindow())
			return;

		auto& context = GetContext();
		const auto& focused_id = context.GetFocusElement()->GetId();
		const auto focused = std::ranges::find(apps, focused_id, &App::id);
		const auto index = focused == apps.end() ? 0 : static_cast<std::size_t>(focused - apps.begin());
		auto updated = ReadApps(static_cast<int>(std::ceil(context.GetDensityIndependentPixelRatio())));
		auto next = std::ranges::find(updated, focused_id, &App::id);
		if (next == updated.end() && !updated.empty())
			next = updated.begin() + std::min(index, updated.size() - 1);

		// RmlUi's data-for reuses buttons by row index. Clear focus before a
		// focused button is reused for another app, then focus by desktop ID.
		if (focused != apps.end() && (index >= updated.size() || updated[index].id != focused_id))
			document->Focus();

		const std::string next_id = next == updated.end() ? std::string() : next->id;
		apps = std::move(updated);
		model.DirtyVariable("apps");
		context.Update();

		if (!next_id.empty())
		{
			auto* tile = document->GetElementById(next_id);
			if (tile && tile != context.GetFocusElement() && tile->Focus(true))
				tile->ScrollIntoView({Rml::ScrollAlignment::Nearest});
		}
		application.Wake();
	}

	void Launch(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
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

	Sunfoil::Application& application;
	Rml::ElementDocument* document = nullptr;
	Rml::DataModelHandle model;
	std::vector<App> apps;
	std::string status;
	Glib::RefPtr<Gio::AppInfoMonitor> monitor;
	sigc::connection app_changes;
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
