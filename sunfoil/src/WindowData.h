// SPDX-License-Identifier: MIT

#pragma once

#include "sdl/SdlPlatform.h"
#include "vulkan/VulkanRenderer.h"
#include <Sunfoil/Application.h>
#include <Sunfoil/Window.h>
#include <chrono>

namespace Rml {
class AccessibilityContext;
}

namespace Sunfoil {

using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;

struct Window::Data {
	Data(Application::Data& application, const Options& options);
	~Data();

	// Run after construction so an error unwinds the native and render resources.
	void Initialise();
	void Resize();
	void Update();
	void Render();
	bool CanDraw() const;

	Application::Data& application;
	std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> native{nullptr, SDL_DestroyWindow};
	VulkanRenderer renderer;
	TextInputMethodEditor_SDL ime;
	SDL_WindowID id;
	Rml::Context* context = nullptr;
	Rml::AccessibilityContext* accessibility = nullptr;
	Rml::Vector2i pixels{};
	Rml::Vector2i configured_pixels{};
	TimePoint update_deadline = TimePoint::max();
	TimePoint frame_retry_at = TimePoint::min();
	bool close_requested = false;
	bool renderer_ready = false;
	bool needs_update = true;
	bool redraw = true;
};

} // namespace Sunfoil
