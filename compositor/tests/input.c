// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#undef NDEBUG
#include <assert.h>
#include <wayland-server-core.h>
#include <wayland-server-protocol.h>
#include <wlr/backend.h>
#include <wlr/backend/headless.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/interfaces/wlr_pointer.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_seat.h>

#include "seat.h"
#include "server.h"

static const struct wlr_pointer_impl pointer_impl = { .name = "test" };
static const struct wlr_keyboard_impl keyboard_impl = { .name = "test" };

int main(void) {
	struct sr_server server = {0};
	server.wl_display = wl_display_create();
	server.backend = wlr_headless_backend_create(wl_display_get_event_loop(server.wl_display));
	server.output_layout = wlr_output_layout_create(server.wl_display);
	sr_seat_init(&server);
	struct wlr_seat *seat = server.seat;
	assert(seat->capabilities == 0);

	struct wlr_keyboard first, second;
	wlr_keyboard_init(&first, &keyboard_impl, "first");
	wl_signal_emit_mutable(&server.backend->events.new_input, &first.base);
	assert(seat->capabilities == WL_SEAT_CAPABILITY_KEYBOARD);
	wlr_keyboard_init(&second, &keyboard_impl, "second");
	sr_seat_add_input(&server, &second.base);
	assert(wlr_seat_get_keyboard(seat) == &second);
	wlr_keyboard_finish(&second);
	assert(wlr_seat_get_keyboard(seat) == &first);

	struct wlr_pointer mouse, trackpad;
	wlr_pointer_init(&mouse, &pointer_impl, "mouse");
	wl_signal_emit_mutable(&server.backend->events.new_input, &mouse.base);
	wlr_pointer_init(&trackpad, &pointer_impl, "trackpad");
	sr_seat_add_input(&server, &trackpad.base);
	wlr_pointer_finish(&mouse);
	assert(seat->capabilities == (WL_SEAT_CAPABILITY_KEYBOARD | WL_SEAT_CAPABILITY_POINTER));
	wlr_keyboard_finish(&first);
	assert(!wlr_seat_get_keyboard(seat));
	assert(seat->capabilities == WL_SEAT_CAPABILITY_POINTER);
	wlr_pointer_finish(&trackpad);
	assert(seat->capabilities == 0);

	sr_seat_finish(&server);
	wlr_backend_destroy(server.backend);
	wl_display_destroy(server.wl_display);
	return 0;
}
