// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#undef NDEBUG
#include <assert.h>
#include <linux/input-event-codes.h>
#include <wayland-server-core.h>
#include <wayland-server-protocol.h>
#include <wlr/backend.h>
#include <wlr/backend/headless.h>
#include <wlr/interfaces/wlr_keyboard.h>
#include <wlr/interfaces/wlr_pointer.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>

#include "cursor.h"
#include "seat.h"
#include "server.h"

static const struct wlr_pointer_impl pointer_impl = { .name = "test" };
static const struct wlr_keyboard_impl keyboard_impl = { .name = "test" };

static void expire_timer(struct sw_server *server) {
	/* Exercise the real callback without waiting five seconds in each test. */
	assert(wl_event_source_timer_update(server->cursor.idle_timer, 1) == 0);
	/* Refreshing after a workspace change must not extend the deadline. */
	sw_cursor_refresh(&server->cursor);
	assert(wl_event_loop_dispatch(wl_display_get_event_loop(server->wl_display), 100) == 0);
}

static void check_cursor(struct sw_server *server, struct wlr_pointer *mouse,
		struct wlr_pointer *trackpad) {
	struct sw_cursor *cursor = &server->cursor;
	sw_cursor_refresh(cursor);
	wl_signal_emit_mutable(&mouse->events.frame, mouse);
	assert(!cursor->active);

	struct wlr_pointer_button_event button = {
		.pointer = mouse, .button = BTN_LEFT, .state = WL_POINTER_BUTTON_STATE_PRESSED,
	};
	wlr_pointer_notify_button(mouse, &button);
	assert(cursor->active);
	struct wlr_pointer_motion_event motion = { .pointer = trackpad, .delta_x = 10 };
	wl_signal_emit_mutable(&trackpad->events.motion, &motion);
	expire_timer(server);
	assert(cursor->active);
	button.state = WL_POINTER_BUTTON_STATE_RELEASED;
	wlr_pointer_notify_button(mouse, &button);
	double x = cursor->wlr_cursor->x;
	expire_timer(server);
	assert(!cursor->active && cursor->wlr_cursor->x == x);
	assert(server->seat->capabilities & WL_SEAT_CAPABILITY_POINTER);

	struct wlr_pointer_axis_event axis = { .pointer = mouse, .delta = 1 };
	wl_signal_emit_mutable(&mouse->events.axis, &axis);
	assert(cursor->active);
	sw_cursor_deactivate(cursor);
	struct wlr_pointer_swipe_begin_event swipe = { .pointer = trackpad, .fingers = 3 };
	wl_signal_emit_mutable(&trackpad->events.swipe_begin, &swipe);
	assert(cursor->active);
}

int main(void) {
	struct sw_server server = {0};
	server.wl_display = wl_display_create();
	server.backend = wlr_headless_backend_create(wl_display_get_event_loop(server.wl_display));
	server.output_layout = wlr_output_layout_create(server.wl_display);
	server.scene = wlr_scene_create();
	sw_seat_init(&server);
	struct wlr_seat *seat = server.seat;
	assert(seat->capabilities == 0);

	struct wlr_keyboard first, second;
	wlr_keyboard_init(&first, &keyboard_impl, "first");
	wl_signal_emit_mutable(&server.backend->events.new_input, &first.base);
	assert(seat->capabilities == WL_SEAT_CAPABILITY_KEYBOARD);
	wlr_keyboard_init(&second, &keyboard_impl, "second");
	sw_seat_add_input(&server, &second.base);
	assert(wlr_seat_get_keyboard(seat) == &second);
	wlr_keyboard_finish(&second);
	assert(wlr_seat_get_keyboard(seat) == &first);

	struct wlr_pointer mouse, trackpad;
	wlr_pointer_init(&mouse, &pointer_impl, "mouse");
	wl_signal_emit_mutable(&server.backend->events.new_input, &mouse.base);
	wlr_pointer_init(&trackpad, &pointer_impl, "trackpad");
	sw_seat_add_input(&server, &trackpad.base);
	check_cursor(&server, &mouse, &trackpad);
	wlr_pointer_finish(&mouse);
	assert(server.cursor.active);
	assert(seat->capabilities == (WL_SEAT_CAPABILITY_KEYBOARD | WL_SEAT_CAPABILITY_POINTER));
	wlr_keyboard_finish(&first);
	assert(!wlr_seat_get_keyboard(seat));
	assert(seat->capabilities == WL_SEAT_CAPABILITY_POINTER);
	wlr_pointer_finish(&trackpad);
	assert(!server.cursor.active);
	assert(seat->capabilities == 0);

	/* In a live session the backend can outlast the cursor. */
	wlr_pointer_init(&mouse, &pointer_impl, "mouse");
	sw_seat_add_input(&server, &mouse.base);
	assert(!server.cursor.active);
	struct wlr_pointer_motion_absolute_event absolute = {
		.pointer = &mouse, .x = 0.5, .y = 0.5,
	};
	wl_signal_emit_mutable(&mouse.events.motion_absolute, &absolute);
	assert(server.cursor.active);
	sw_seat_finish(&server);
	wlr_pointer_finish(&mouse);
	wlr_scene_node_destroy(&server.scene->tree.node);
	wlr_backend_destroy(server.backend);
	wl_display_destroy(server.wl_display);
	return 0;
}
