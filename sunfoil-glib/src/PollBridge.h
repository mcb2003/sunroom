// SPDX-License-Identifier: MIT

#pragma once

#include <glib.h>
#include <condition_variable>
#include <mutex>
#include <thread>

union SDL_Event;

namespace Sunfoil::GLib {

// The main thread owns the context. Only the poll request goes to the waiter.
class PollBridge {
public:
	explicit PollBridge(GMainContext* main_context);
	~PollBridge();

	void SetHasWindows(bool value) { has_windows = value; }
	bool IsPumpingSdl() const { return pumping_sdl; }

private:
	static bool WakeContext(void* user_data, SDL_Event* event);
	static int Poll(GPollFD* fds, guint count, int timeout);
	void WaitForRequests();

	// The mutex protects the hand-off. The main thread changes Idle to Waiting
	// when it publishes a poll request. The waiter releases the mutex while
	// polling, then marks Ready when it has finished writing the results.
	// The main thread collects them and returns to Idle. On teardown it sets
	// Stopping to wake the waiter and joins it before destroying the bridge.
	enum class State { Idle, Waiting, Ready, Stopping };
	static thread_local PollBridge* current;
	GMainContext* context;
	GPollFunc original_poll;
	const unsigned int wake_event;
	std::mutex mutex;
	std::condition_variable changed;
	State state = State::Idle;
	GPollFD* fds = nullptr;
	guint count = 0;
	int timeout = 0;
	int result = 0;
	int poll_error = 0;
	std::thread waiter;
	bool has_windows = false;
	bool pumping_sdl = false;
};

} // namespace Sunfoil::GLib
