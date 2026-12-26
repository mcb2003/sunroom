// SPDX-License-Identifier: MIT

#include "WindowData.h"
#include "ApplicationData.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Sunfoil {
namespace {

using namespace std::chrono_literals;

// Back off when the renderer can't present, so a pending redraw doesn't spin.
constexpr auto frame_retry_delay = 16ms;

TimePoint UpdateDeadline(double delay)
{
	if (!std::isfinite(delay))
		return TimePoint::max();

	const auto now = Clock::now();
	const auto max_delay = std::chrono::duration<double>(TimePoint::max() - now).count();
	if (delay >= max_delay)
		return TimePoint::max();
	return now + std::chrono::ceil<Clock::duration>(std::chrono::duration<double>(std::max(0.0, delay)));
}

} // namespace

Window::Data::Data(Application::Data& application, const Options& options) : application(application)
{
	if (application.window)
		throw std::logic_error("Sunfoil currently supports one window per process");

	native.reset(SDL_CreateWindow(options.title.c_str(), options.width, options.height,
		SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
	if (!native)
		throw std::runtime_error(SDL_GetError());
}

void Window::Data::Initialise()
{
	Uint32 count = 0;
	const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&count);
	if (!extensions)
		throw std::runtime_error(SDL_GetError());

	renderer_ready = renderer.Initialize({extensions, extensions + count}, [this](VkInstance instance, VkSurfaceKHR* surface) {
		return SDL_Vulkan_CreateSurface(native.get(), instance, nullptr, surface);
	});
	if (!renderer_ready)
		throw std::runtime_error("Could not initialise Vulkan for the Sunfoil window");

	application.system.SetWindow(native.get());
	int width = 0, height = 0;
	SDL_GetWindowSizeInPixels(native.get(), &width, &height);
	context = Rml::CreateContext("Sunfoil", {std::max(width, 1), std::max(height, 1)}, &renderer, &ime);
	if (!context)
		throw std::runtime_error("Could not create the Sunfoil RmlUi context");

	accessibility = application.bridge->GetAccessibilityContext(*context);
	if (!accessibility)
		throw std::runtime_error("Could not create the Sunfoil accessibility context");
	accessibility->SetWindowFocus((SDL_GetWindowFlags(native.get()) & SDL_WINDOW_INPUT_FOCUS) != 0);
	Resize();
}

Window::Data::~Data()
{
	if (context)
	{
		Rml::RemoveContext("Sunfoil");
		Rml::ReleaseRenderManagers();
	}
	if (renderer_ready)
	{
		application.system.SetWindow(nullptr);
		renderer.Shutdown();
	}
}

void Window::Data::Resize()
{
	int width = 0, height = 0;
	SDL_GetWindowSizeInPixels(native.get(), &width, &height);
	pixels = {width, height};

	const float scale = SDL_GetWindowDisplayScale(native.get());
	if (scale > 0)
		context->SetDensityIndependentPixelRatio(scale);
	if (width > 0 && height > 0)
		context->SetDimensions(pixels);
}

void Window::Data::Update()
{
	context->Update();
	if (accessibility->ProcessPendingActions())
		context->Update();
	accessibility->Update();
	update_deadline = UpdateDeadline(context->GetNextUpdateDelay());
	redraw = true;
	needs_update = false;
}

void Window::Data::Render()
{
	if (pixels != configured_pixels)
	{
		renderer.SetViewport(pixels.x, pixels.y);
		configured_pixels = pixels;
	}
	if (!renderer.BeginFrame())
	{
		frame_retry_at = Clock::now() + frame_retry_delay;
		return;
	}

	context->Render();
	renderer.EndFrame();
	redraw = renderer.NeedsSwapchainRecreation();
	frame_retry_at = redraw ? Clock::now() + frame_retry_delay : TimePoint::min();
}

bool Window::Data::CanDraw() const
{
	const auto flags = SDL_GetWindowFlags(native.get());
	return pixels.x > 0 && pixels.y > 0 && !(flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED));
}

Window::Window(Application& application, const Options& options) : data(std::make_unique<Data>(*application.data, options))
{
	data->Initialise();
	application.data->window = this;
}

Window::~Window()
{
	data->application.window = nullptr;
}

Rml::Context& Window::GetContext() const
{
	return *data->context;
}

SDL_Window* Window::GetNativeWindow() const
{
	return data->native.get();
}

} // namespace Sunfoil
