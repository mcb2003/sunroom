// SPDX-License-Identifier: MIT

#pragma once

#include <memory>
#include <string>

struct SDL_Window;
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

	// The initial runtime supports one window per process.
	Window(Application& application, const Options& options);
	virtual ~Window();

	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	Rml::Context& GetContext() const;
	SDL_Window* GetNativeWindow() const;

protected:
	virtual void OnFocusChanged(bool /*focused*/) {}
	virtual void OnResize(int /*pixel_width*/, int /*pixel_height*/) {}
	virtual bool OnCloseRequested() { return true; }

private:
	friend class Application;
	struct Data;
	std::unique_ptr<Data> data;
};

} // namespace Sunfoil
