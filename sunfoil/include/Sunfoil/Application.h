// SPDX-License-Identifier: MIT

#pragma once

#include <memory>
#include <string>

namespace Sunfoil {

class ResourceProvider;
class Window;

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
	Application(Options options, std::unique_ptr<ResourceProvider> resources);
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

private:
	friend class Window;
	struct Data;
	std::unique_ptr<Data> data;
};

} // namespace Sunfoil
