// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "cursor.h"

#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wayland-server-protocol.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/util/log.h>

#include "output.h"
#include "pointer.h"
#include "server.h"
#include "toplevel.h"

enum { CURSOR_IDLE_MS = 5000 };

void sr_cursor_deactivate(struct sr_cursor *cursor) {
	if (!cursor->active) {
		return;
	}
	cursor->active = false;
	if (cursor->idle_timer) {
		wl_event_source_timer_update(cursor->idle_timer, 0);
	}
	wlr_seat_pointer_clear_focus(cursor->server->seat);
	wlr_cursor_unset_image(cursor->wlr_cursor);
}

static int cursor_idle(void *data) {
	struct sr_cursor *cursor = data;
	/* A button release will start a fresh timeout. */
	if (!sr_pointer_buttons_held(cursor->server)) {
		sr_cursor_deactivate(cursor);
	}
	return 0;
}

static void seat_request_cursor(struct wl_listener *listener, void *data) {
	struct sr_cursor *cursor = wl_container_of(listener, cursor, request_cursor);
	/* This event is raised by the seat when a client provides a cursor image */
	struct wlr_seat_pointer_request_set_cursor_event *event = data;
	struct wlr_seat_client *focused_client =
		cursor->server->seat->pointer_state.focused_client;
	/* This can be sent by any client, so we check to make sure the requesting client
	 * actually has pointer focus first. */
	if (cursor->active && focused_client == event->seat_client) {
		/* Once we've vetted the client, we can tell the cursor to use the
		 * provided surface as the cursor image. It will set the hardware cursor
		 * on the output that it's currently on and continue to do so as the
		 * cursor moves between outputs. */
		wlr_cursor_set_surface(cursor->wlr_cursor, event->surface,
				event->hotspot_x, event->hotspot_y);
	}
}

static void seat_pointer_focus_change(struct wl_listener *listener, void *data) {
	struct sr_cursor *cursor = wl_container_of(listener, cursor, pointer_focus_change);
	/* This event is raised when the pointer focus is changed, including when the
	 * client is closed. We set the cursor image to its default if target surface
	 * is NULL */
	struct wlr_seat_pointer_focus_change_event *event = data;
	if (cursor->active && event->new_surface == NULL) {
		wlr_cursor_set_xcursor(cursor->wlr_cursor, cursor->manager, "default");
	}
}

static void process_cursor_motion(struct sr_cursor *cursor, uint32_t time) {
	double sx, sy;
	struct wlr_seat *seat = cursor->server->seat;
	struct wlr_surface *surface = NULL;
	sr_toplevel_at(cursor->server,
			cursor->wlr_cursor->x, cursor->wlr_cursor->y, &surface, &sx, &sy);
	if (surface) {
		/*
		 * Send pointer enter and motion events.
		 *
		 * The enter event gives the surface "pointer focus", which is distinct
		 * from keyboard focus. You get pointer focus by moving the pointer over
		 * a window.
		 *
		 * Note that wlroots will avoid sending duplicate enter/motion events if
		 * the surface has already has pointer focus or if the client is already
		 * aware of the coordinates passed.
		 */
		wlr_seat_pointer_notify_enter(seat, surface, sx, sy);
		wlr_seat_pointer_notify_motion(seat, time, sx, sy);
	} else {
		/* Clear pointer focus so future button events and such are not sent to
		 * the last client to have the cursor over it. */
		wlr_seat_pointer_clear_focus(seat);
	}
}

static uint32_t now_msec(void) {
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

void sr_cursor_refresh(struct sr_cursor *cursor) {
	/* A workspace switch changes what is under a stationary pointer. */
	if (!cursor->active) {
		return;
	}
	process_cursor_motion(cursor, now_msec());
	wlr_seat_pointer_notify_frame(cursor->server->seat);
}

static void cursor_activity(struct sr_cursor *cursor, uint32_t time, bool moved) {
	bool wake = !cursor->active;
	if (wake) {
		cursor->active = true;
		/* Supply a fallback on wake. The client can replace or hide it on enter. */
		wlr_cursor_set_xcursor(cursor->wlr_cursor, cursor->manager, "default");
	}
	/* A click or scroll can be the first input since we cleared focus. */
	if (moved || wake) {
		process_cursor_motion(cursor, time);
	}
	if (cursor->idle_timer) {
		wl_event_source_timer_update(cursor->idle_timer, CURSOR_IDLE_MS);
	}
}

static void cursor_motion(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a _relative_
	 * pointer motion event (i.e. a delta) */
	struct sr_cursor *cursor = wl_container_of(listener, cursor, motion);
	struct wlr_pointer_motion_event *event = data;
	/* The cursor doesn't move unless we tell it to. The cursor automatically
	 * handles constraining the motion to the output layout, as well as any
	 * special configuration applied for the specific input device which
	 * generated the event. You can pass NULL for the device if you want to move
	 * the cursor around without any input. */
	wlr_cursor_move(cursor->wlr_cursor, &event->pointer->base,
			event->delta_x, event->delta_y);
	cursor_activity(cursor, event->time_msec, true);
}

static void cursor_motion_absolute(
		struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an _absolute_
	 * motion event, from 0..1 on each axis. This happens, for example, when
	 * wlroots is running under a Wayland window rather than KMS+DRM, and you
	 * move the mouse over the window. You could enter the window from any edge,
	 * so we have to warp the mouse there. There is also some hardware which
	 * emits these events. */
	struct sr_cursor *cursor = wl_container_of(listener, cursor, motion_absolute);
	struct wlr_pointer_motion_absolute_event *event = data;
	wlr_cursor_warp_absolute(cursor->wlr_cursor, &event->pointer->base, event->x,
		event->y);
	cursor_activity(cursor, event->time_msec, true);
}

static void cursor_button(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a button
	 * event. */
	struct sr_cursor *cursor = wl_container_of(listener, cursor, button);
	struct wlr_pointer_button_event *event = data;
	cursor_activity(cursor, event->time_msec, false);
	/* Notify the client with pointer focus that a button press has occurred */
	wlr_seat_pointer_notify_button(cursor->server->seat,
			event->time_msec, event->button, event->state);
	if (event->state == WL_POINTER_BUTTON_STATE_PRESSED) {
		double sx, sy;
		struct wlr_surface *surface = NULL;
		struct sr_toplevel *toplevel = sr_toplevel_at(cursor->server,
				cursor->wlr_cursor->x, cursor->wlr_cursor->y, &surface, &sx, &sy);
		if (toplevel) {
			sr_toplevel_focus(toplevel);
		} else {
			/* A click on an empty display selects it for the next launch. */
			struct sr_server *server = cursor->server;
			struct wlr_output *wlr_output = wlr_output_layout_output_at(
				server->output_layout, cursor->wlr_cursor->x, cursor->wlr_cursor->y);
			struct sr_output *output = wlr_output ? wlr_output->data : NULL;
			if (output && !output->active) {
				server->focused_output = output;
				sr_toplevel_clear_focus(server);
			}
		}
	}
}

static void cursor_axis(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits an axis event,
	 * for example when you move the scroll wheel. */
	struct sr_cursor *cursor = wl_container_of(listener, cursor, axis);
	struct wlr_pointer_axis_event *event = data;
	cursor_activity(cursor, event->time_msec, false);
	/* Notify the client with pointer focus of the axis event. */
	wlr_seat_pointer_notify_axis(cursor->server->seat,
			event->time_msec, event->orientation, event->delta,
			event->delta_discrete, event->source, event->relative_direction);
}

static void cursor_gesture(struct wl_listener *listener, void *data) {
	struct sr_cursor_gesture *gesture = wl_container_of(listener, gesture, activity);
	cursor_activity(gesture->cursor, now_msec(), false);
}

static void cursor_frame(struct wl_listener *listener, void *data) {
	/* This event is forwarded by the cursor when a pointer emits a frame
	 * event. Frame events are sent after regular pointer events to group
	 * multiple events together. For instance, two axis events may happen at the
	 * same time, in which case a frame event won't be sent in between. */
	struct sr_cursor *cursor = wl_container_of(listener, cursor, frame);
	if (cursor->active) {
		wlr_seat_pointer_notify_frame(cursor->server->seat);
	}
}

void sr_cursor_init(struct sr_cursor *cursor, struct sr_server *server) {
	cursor->server = server;
	cursor->wlr_cursor = wlr_cursor_create();
	wlr_cursor_attach_output_layout(cursor->wlr_cursor, server->output_layout);
	cursor->manager = wlr_xcursor_manager_create(NULL, 24);
	cursor->idle_timer = wl_event_loop_add_timer(
		wl_display_get_event_loop(server->wl_display), cursor_idle, cursor);
	if (!cursor->idle_timer) {
		wlr_log_errno(WLR_ERROR, "Failed to create cursor idle timer");
	}

	/*
	 * wlr_cursor *only* displays an image on screen. It does not move around
	 * when the pointer moves. However, we can attach input devices to it, and
	 * it will generate aggregate events for all of them. In these events, we
	 * can choose how we want to process them, forwarding them to clients and
	 * moving the cursor around. More detail on this process is described in
	 * https://drewdevault.com/2018/07/17/Input-handling-in-wlroots.html.
	 */
	cursor->motion.notify = cursor_motion;
	wl_signal_add(&cursor->wlr_cursor->events.motion, &cursor->motion);
	cursor->motion_absolute.notify = cursor_motion_absolute;
	wl_signal_add(&cursor->wlr_cursor->events.motion_absolute,
			&cursor->motion_absolute);
	cursor->button.notify = cursor_button;
	wl_signal_add(&cursor->wlr_cursor->events.button, &cursor->button);
	cursor->axis.notify = cursor_axis;
	wl_signal_add(&cursor->wlr_cursor->events.axis, &cursor->axis);
	cursor->frame.notify = cursor_frame;
	wl_signal_add(&cursor->wlr_cursor->events.frame, &cursor->frame);

	/* Touchpad gestures are pointer activity even without motion or a frame. */
	struct wlr_cursor *wlr = cursor->wlr_cursor;
	struct wl_signal *gestures[] = {
		&wlr->events.swipe_begin, &wlr->events.swipe_update, &wlr->events.swipe_end,
		&wlr->events.pinch_begin, &wlr->events.pinch_update, &wlr->events.pinch_end,
		&wlr->events.hold_begin, &wlr->events.hold_end,
	};
	_Static_assert(sizeof(gestures) / sizeof(*gestures) ==
		sizeof(cursor->gestures) / sizeof(*cursor->gestures), "gesture count mismatch");
	for (size_t i = 0; i < sizeof(gestures) / sizeof(*gestures); i++) {
		cursor->gestures[i].cursor = cursor;
		cursor->gestures[i].activity.notify = cursor_gesture;
		wl_signal_add(gestures[i], &cursor->gestures[i].activity);
	}

	cursor->request_cursor.notify = seat_request_cursor;
	wl_signal_add(&server->seat->events.request_set_cursor,
			&cursor->request_cursor);
	cursor->pointer_focus_change.notify = seat_pointer_focus_change;
	wl_signal_add(&server->seat->pointer_state.events.focus_change,
			&cursor->pointer_focus_change);
}

void sr_cursor_finish(struct sr_cursor *cursor) {
	sr_cursor_deactivate(cursor);
	if (cursor->idle_timer) {
		wl_event_source_remove(cursor->idle_timer);
	}
	wl_list_remove(&cursor->motion.link);
	wl_list_remove(&cursor->motion_absolute.link);
	wl_list_remove(&cursor->button.link);
	wl_list_remove(&cursor->axis.link);
	wl_list_remove(&cursor->frame.link);
	for (size_t i = 0; i < sizeof(cursor->gestures) / sizeof(*cursor->gestures); i++) {
		wl_list_remove(&cursor->gestures[i].activity.link);
	}
	wl_list_remove(&cursor->request_cursor.link);
	wl_list_remove(&cursor->pointer_focus_change.link);

	wlr_xcursor_manager_destroy(cursor->manager);
	wlr_cursor_destroy(cursor->wlr_cursor);
}
