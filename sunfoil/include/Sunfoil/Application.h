// SPDX-License-Identifier: MIT

#pragma once

#include <RmlUi/Core/FileInterface.h>
#include <memory>
#include <string>
#include <vector>

union SDL_Event;

namespace Sunfoil {

class Window;
namespace GLib {
class Application;
}

// Create and drive one Application on the main thread. The runtime owns
// RmlUi and SDL video and must outlive its windows.
class Application {
public:
	struct Options {
		std::string app_id;
		std::string resource_root;
	};

	Application();
	explicit Application(Options options);
	// Try providers in order before the default title: provider. Providers
	// receive the full path and return zero from Open if they cannot open it.
	Application(Options options, std::vector<std::unique_ptr<Rml::FileInterface>> providers);
	virtual ~Application();

	Application(const Application&) = delete;
	Application& operator=(const Application&) = delete;

	// Call once, after constructing the application and any initial window.
	int Run();
	void Quit();

	// Schedule an update from any thread while the application is alive.
	void Wake() noexcept;

protected:
	virtual void OnStart() {}
	// Receives application-wide SDL events. Return true to claim the event.
	virtual bool OnEvent(const SDL_Event& event);

private:
	friend class Window;
	friend class GLib::Application;

	void RunTurn();
	int WaitTimeout() const;
	bool HasWindows() const;
	bool QuitRequested() const;
	virtual void OnWindowChanged(bool /*opened*/) {}
	struct Data;
	std::unique_ptr<Data> data;
};

} // namespace Sunfoil
