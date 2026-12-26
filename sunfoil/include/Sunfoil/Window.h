// SPDX-License-Identifier: MIT

#pragma once

#include <memory>
#include <string>

struct SDL_Window;
union SDL_Event;

namespace Rml {
class Context;
}

namespace Sunfoil {

class Application;

class Window {
public:
	struct Options {
		std::string title;
		int width = 1280;
		int height = 720;
	};

	Window(Application& application, const Options& options);
	virtual ~Window();

	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	// Close the native window after the current callback returns.
	void Close();

	// Only available while the window is open.
	Rml::Context& GetContext() const;
	// Returns nullptr after the window closes.
	SDL_Window* GetNativeWindow() const;

protected:
	// Return true to claim the event. Call the base handler to offer input
	// to RmlUi or accept a close request.
	virtual bool OnEvent(const SDL_Event& event);

private:
	friend class Application;
	void DispatchEvent(const SDL_Event& event);
	void FinishClose();
	struct Data;
	std::unique_ptr<Data> data;
};

} // namespace Sunfoil
