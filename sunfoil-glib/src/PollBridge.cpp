// SPDX-License-Identifier: MIT

#include "PollBridge.h"
#include <SDL3/SDL.h>
#include <cerrno>
#include <chrono>
#include <stdexcept>

namespace Sunfoil::GLib {

/*
 * GApplication drives GLib's default context. By the time GLib calls Poll(),
 * it has collected the descriptors and the next timeout. SDL needs to pump
 * and wait on the video thread, so the main thread lends that poll request
 * to the waiter and sleeps in SDL. This lets both sides wait for work at the
 * same time without a timer periodically checking for input.
 *
 * When GLib's poll completes, the waiter posts a private SDL event to wake
 * the main thread. When SDL wakes first, the main thread signals GLib's own
 * wakeup descriptor and waits for the waiter to return the poll results.
 * Poll() returns only after the waiter has finished with the descriptor
 * array. GLib then checks and dispatches its sources on the main thread,
 * including Sunfoil's source for processing SDL input and rendering.
 *
 * GTK's libdecor plugin iterates the same GLib context from inside SDL's
 * Wayland event pump. During Poll(), that nested iteration could reuse the
 * descriptor array or consume the wakeup meant for the waiter. Sunfoil GLib
 * therefore disables SDL's GTK integration before initializing video.
 */

thread_local PollBridge* PollBridge::current = nullptr;

PollBridge::PollBridge(GMainContext* main_context) :
	context(main_context), original_poll(g_main_context_get_poll_func(context)), wake_event(SDL_RegisterEvents(1))
{
	if (current)
		throw std::logic_error("Sunfoil already drives a GLib main context on this thread");
	if (!wake_event)
		throw std::runtime_error(SDL_GetError());

	if (!SDL_AddEventWatch(WakeContext, context))
		throw std::runtime_error(SDL_GetError());
	try
	{
		waiter = std::thread([this] { WaitForRequests(); });
	}
	catch (...)
	{
		SDL_RemoveEventWatch(WakeContext, context);
		throw;
	}
	current = this;
	g_main_context_set_poll_func(context, Poll);
}

PollBridge::~PollBridge()
{
	g_main_context_set_poll_func(context, original_poll);
	current = nullptr;
	SDL_RemoveEventWatch(WakeContext, context);
	{
		const std::lock_guard lock(mutex);
		state = State::Stopping;
	}
	changed.notify_one();
	waiter.join();
}

bool PollBridge::WakeContext(void* user_data, SDL_Event*)
{
	// With no windows, GLib can sleep in its normal poll. An SDL event
	// posted from another thread still needs to wake it.
	if (!SDL_IsMainThread())
		g_main_context_wakeup(static_cast<GMainContext*>(user_data));
	return true;
}

int PollBridge::Poll(GPollFD* fds, guint count, int timeout)
{
	if (!current)
		return g_poll(fds, count, timeout);

	auto& bridge = *current;
	// Some SDL input backends can iterate GLib while pumping events.
	if (bridge.pumping_sdl || !bridge.has_windows)
		return bridge.original_poll(fds, count, timeout);
	if (timeout == 0)
	{
		bridge.pumping_sdl = true;
		SDL_PumpEvents();
		bridge.pumping_sdl = false;
		return bridge.original_poll(fds, count, 0);
	}

	std::unique_lock lock(bridge.mutex);
	bridge.fds = fds;
	bridge.count = count;
	bridge.timeout = timeout;
	bridge.state = State::Waiting;
	bridge.changed.notify_one();
	lock.unlock();

	// Leave SDL's event queued for the source to dispatch on the main thread.
	bridge.pumping_sdl = true;
	SDL_WaitEventTimeout(nullptr, timeout);
	bridge.pumping_sdl = false;

	lock.lock();
	if (bridge.state != State::Ready)
	{
		// SDL woke first. GLib includes its wakeup fd in the poll request.
		g_main_context_wakeup(bridge.context);
		bridge.changed.wait(lock, [&] { return bridge.state == State::Ready; });
	}
	const int result = bridge.result;
	const int poll_error = bridge.poll_error;
	bridge.state = State::Idle;
	bridge.changed.notify_one();
	lock.unlock();

	SDL_FlushEvent(bridge.wake_event);
	if (result < 0)
		errno = poll_error;
	return result;
}

void PollBridge::WaitForRequests()
{
	std::unique_lock lock(mutex);
	for (;;)
	{
		changed.wait(lock, [this] { return state == State::Waiting || state == State::Stopping; });
		if (state == State::Stopping)
			return;

		lock.unlock();
		const int ready = original_poll(fds, count, timeout);
		const int error = errno;
		lock.lock();
		result = ready;
		poll_error = error;
		state = State::Ready;
		changed.notify_one();

		// SDL Wayland can miss a wake posted between checking the queue and
		// arming the native wait. Retry until the main thread acknowledges
		// the completed poll. An idle application can still sleep indefinitely.
		SDL_Event event{};
		event.type = wake_event;
		do
		{
			// Bypass event watches so the bridge does not wake its own poll.
			SDL_PeepEvents(&event, 1, SDL_ADDEVENT, 0, 0);
		} while (!changed.wait_for(lock, std::chrono::milliseconds(5), [this] { return state != State::Ready; }));
	}
}

} // namespace Sunfoil::GLib
