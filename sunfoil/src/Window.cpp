// SPDX-License-Identifier: MIT

#include "WindowData.h"
#include "ApplicationData.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <SDL3/SDL_vulkan.h>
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

Window::Data::Data(Application& application, const Options& options) :
	application(application),
	native(SDL_CreateWindow(options.title.c_str(), options.width, options.height,
		SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY), SDL_DestroyWindow),
	ime(native.get()), id(native ? SDL_GetWindowID(native.get()) : 0)
{
	if (!id)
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

	int width = 0, height = 0;
	if (!SDL_GetWindowSizeInPixels(native.get(), &width, &height))
		throw std::runtime_error(SDL_GetError());
	context = Rml::CreateContext("sunfoil-" + std::to_string(id), {width, height}, &renderer, &ime);
	if (!context)
		throw std::runtime_error("Could not create the Sunfoil RmlUi context");

	accessibility = application.data->bridge->GetAccessibilityContext(*context);
	if (!accessibility)
		throw std::runtime_error("Could not create the Sunfoil accessibility context");
	accessibility->SetWindowFocus((SDL_GetWindowFlags(native.get()) & SDL_WINDOW_INPUT_FOCUS) != 0);
	Resize();
}

Window::Data::~Data()
{
	if (context)
	{
		const auto name = context->GetName();
		Rml::RemoveContext(name);
		Rml::ReleaseRenderManagers();
	}
	if (renderer_ready)
		renderer.Shutdown();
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
	ime.UpdateArea();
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

Window::Window(Application& application, const Options& options) : data(std::make_unique<Data>(application, options))
{
	data->Initialise();
	application.data->windows.emplace(data->id, this);
	application.OnWindowChanged(true);
	application.Wake();
}

Window::~Window()
{
	FinishClose();
}

void Window::Close()
{
	if (data && !data->close_requested)
	{
		data->close_requested = true;
		data->application.Wake();
	}
}

void Window::FinishClose()
{
	if (data)
	{
		auto& application = data->application;
		application.data->windows.erase(data->id);
		data.reset();
		application.OnWindowChanged(false);
	}
}

void Window::DispatchEvent(const SDL_Event& event)
{
	switch (event.type)
	{
	case SDL_EVENT_WINDOW_FOCUS_GAINED:
	case SDL_EVENT_WINDOW_FOCUS_LOST:
	{
		const bool focused = event.type == SDL_EVENT_WINDOW_FOCUS_GAINED;
		data->accessibility->SetWindowFocus(focused);
		if (!focused)
			data->context->ProcessMouseLeave();
		data->needs_update = true;
		break;
	}
	case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
	case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
		data->Resize();
		data->needs_update = true;
		data->frame_retry_at = TimePoint::min();
		break;
	case SDL_EVENT_WINDOW_EXPOSED:
	case SDL_EVENT_WINDOW_RESTORED:
	case SDL_EVENT_WINDOW_SHOWN:
		data->redraw = true;
		data->frame_retry_at = TimePoint::min();
		break;
	default: break;
	}

	OnEvent(event);
}

bool Window::OnEvent(const SDL_Event& event)
{
	switch (event.type)
	{
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		Close();
		return true;
	case SDL_EVENT_TEXT_EDITING:
		data->needs_update = true;
		return data->ime.HandleEdit(event.edit);
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
	case SDL_EVENT_TEXT_INPUT:
	case SDL_EVENT_MOUSE_MOTION:
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
	case SDL_EVENT_MOUSE_WHEEL:
	case SDL_EVENT_WINDOW_MOUSE_LEAVE:
	case SDL_EVENT_FINGER_DOWN:
	case SDL_EVENT_FINGER_MOTION:
	case SDL_EVENT_FINGER_UP:
		data->needs_update = true;
		return !RmlSDL::InputEventHandler(data->context, data->native.get(), event);
	default: return false;
	}
}

Rml::Context& Window::GetContext() const
{
	return *data->context;
}

SDL_Window* Window::GetNativeWindow() const
{
	return data ? data->native.get() : nullptr;
}

} // namespace Sunfoil
