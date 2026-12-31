// SPDX-License-Identifier: MIT

#pragma once

#include <Sunfoil/Application.h>
#include <giomm/application.h>

namespace Sunfoil::GLib {

class Application : public Gio::Application {
public:
	// Call Gio::init() before constructing the application.
	explicit Application(const Glib::ustring& app_id, Flags flags = Flags::NONE, std::string resource_root = {},
		std::vector<std::unique_ptr<Rml::FileInterface>> providers = {});
	~Application() override;

protected:
	// The primary instance creates its UI on demand, typically in on_activate().
	Sunfoil::Application& GetSunfoil();
	virtual bool OnEvent(const SDL_Event& event);

private:
	struct Data;
	std::unique_ptr<Data> data;
};

} // namespace Sunfoil::GLib
