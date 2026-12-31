// SPDX-License-Identifier: MIT

#include <Sunfoil/GLib/Application.h>
#include "PollBridge.h"
#include <SDL3/SDL.h>
#include <glibmm/exceptionhandler.h>
#include <optional>
#include <stdexcept>
#include <utility>

namespace Sunfoil::GLib {

struct Application::Data {
	struct Runtime final : Sunfoil::Application {
		Runtime(GLib::Application& owner, Options options, std::vector<std::unique_ptr<Rml::FileInterface>> providers) :
			Sunfoil::Application(std::move(options), std::move(providers)), owner(owner) {}

		bool OnEvent(const SDL_Event& event) override { return owner.OnEvent(event); }
		void OnWindowChanged(bool opened) override
		{
			if (owner.data->poll)
				owner.data->poll->SetHasWindows(HasWindows());
			if (!owner.gobj())
				return;
			if (opened)
				owner.hold();
			else
				owner.release();
		}

		GLib::Application& owner;
	};

	struct Source {
		GSource base;
		Data* app;
	};

	static bool EventsPending()
	{
		SDL_Event event;
		return SDL_PeepEvents(&event, 1, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) > 0;
	}

	static gboolean Prepare(GSource* source, int* timeout)
	{
		auto& app = *reinterpret_cast<Source*>(source)->app;
		// libdecor can iterate GLib from inside SDL. Dispatching Sunfoil in
		// that iteration could destroy a window SDL is still using.
		if (app.poll->IsPumpingSdl())
		{
			*timeout = -1;
			return false;
		}
		*timeout = app.runtime->WaitTimeout();
		return *timeout == 0 || EventsPending();
	}

	static gboolean Check(GSource* source)
	{
		const auto& app = *reinterpret_cast<Source*>(source)->app;
		return !app.poll->IsPumpingSdl() && (EventsPending() || app.runtime->WaitTimeout() == 0);
	}

	static gboolean Dispatch(GSource* source, GSourceFunc, gpointer)
	{
		auto& runtime = *reinterpret_cast<Source*>(source)->app->runtime;
		try
		{
			runtime.RunTurn();
		}
		catch (...)
		{
			Glib::exception_handlers_invoke();
			runtime.Quit();
		}
		if (runtime.QuitRequested())
		{
			runtime.owner.quit();
			return G_SOURCE_REMOVE;
		}
		return G_SOURCE_CONTINUE;
	}

	void Attach()
	{
		auto* context = g_main_context_default();
		poll.emplace(context);
		static GSourceFuncs funcs{Prepare, Check, Dispatch, nullptr, nullptr, nullptr};
		source = g_source_new(&funcs, sizeof(Source));
		reinterpret_cast<Source*>(source)->app = this;
		g_source_attach(source, context);
	}

	void Detach()
	{
		if (source)
		{
			g_source_destroy(source);
			g_source_unref(source);
			source = nullptr;
		}
		poll.reset();
	}

	~Data() { Detach(); }

	std::string resource_root;
	std::vector<std::unique_ptr<Rml::FileInterface>> providers;
	std::unique_ptr<Runtime> runtime;
	std::optional<PollBridge> poll;
	GSource* source = nullptr;
};

Application::Application(const Glib::ustring& app_id, Flags flags, std::string resource_root,
	std::vector<std::unique_ptr<Rml::FileInterface>> providers) :
	Glib::ObjectBase(typeid(Application)), Gio::Application(app_id, flags), data(std::make_unique<Data>())
{
	data->resource_root = std::move(resource_root);
	data->providers = std::move(providers);
	signal_shutdown().connect([this] { data->Detach(); }, true);
}

Application::~Application() = default;

Sunfoil::Application& Application::GetSunfoil()
{
	if (!is_registered() || is_remote())
		throw std::logic_error("Only the primary application can initialise Sunfoil");

	if (!data->runtime)
	{
		// The GTK libdecor plugin iterates the default GLib context inside
		// SDL's event pump, while the outer iteration is lending its poll
		// array to the waiter. Let SDL select a non-GTK libdecor plugin.
		if (!SDL_SetHintWithPriority("SDL_ENABLE_GTK", "0", SDL_HINT_OVERRIDE))
			throw std::runtime_error("Could not disable SDL's GTK integration");
		data->runtime = std::make_unique<Data::Runtime>(*this, Sunfoil::Application::Options{get_id(), data->resource_root},
			std::move(data->providers));
		try
		{
			data->Attach();
		}
		catch (...)
		{
			data->runtime.reset();
			throw;
		}
	}
	return *data->runtime;
}

bool Application::OnEvent(const SDL_Event& event)
{
	if (event.type != SDL_EVENT_QUIT)
		return false;

	quit();
	return true;
}

} // namespace Sunfoil::GLib
