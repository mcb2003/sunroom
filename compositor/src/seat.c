// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "seat.h"

#include <stdint.h>
#include <wayland-server-core.h>
#include <wayland-server-protocol.h>
#include <wlr/backend.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_seat.h>

#include "cursor.h"
#include "keyboard.h"
#include "pointer.h"
#include "server.h"

void sr_seat_add_input(struct sr_server *server, struct wlr_input_device *device) {
	switch (device->type) {
	case WLR_INPUT_DEVICE_KEYBOARD:
		sr_keyboard_create(server, device);
		break;
	case WLR_INPUT_DEVICE_POINTER:
		sr_pointer_create(server, device);
		break;
	default:
		return;
	}
	sr_seat_update_capabilities(server);
}

/* Seat capabilities reflect the devices currently available, whether
 * physical or virtual. An idle pointer still counts. */
void sr_seat_update_capabilities(struct sr_server *server) {
	uint32_t caps = 0;
	if (sr_server_has_pointers(server)) {
		caps |= WL_SEAT_CAPABILITY_POINTER;
	}
	if (sr_server_has_keyboards(server)) {
		caps |= WL_SEAT_CAPABILITY_KEYBOARD;
	}
	wlr_seat_set_capabilities(server->seat, caps);
}

static void server_new_input(struct wl_listener *listener, void *data) {
	struct sr_server *server = wl_container_of(listener, server, new_input);
	sr_seat_add_input(server, data);
}

static void seat_request_set_selection(struct wl_listener *listener, void *data) {
	/* This event is raised by the seat when a client wants to set the selection,
	 * usually when the user copies something. wlroots allows compositors to
	 * ignore such requests, but Sunroom always honors them. */
	struct sr_server *server = wl_container_of(
			listener, server, request_set_selection);
	struct wlr_seat_request_set_selection_event *event = data;
	wlr_seat_set_selection(server->seat, event->source, event->serial);
}

void sr_seat_init(struct sr_server *server) {
	wl_list_init(&server->keyboards);
	wl_list_init(&server->pointers);
	server->new_input.notify = server_new_input;
	wl_signal_add(&server->backend->events.new_input, &server->new_input);
	server->seat = wlr_seat_create(server->wl_display, "seat0");
	sr_cursor_init(&server->cursor, server);
	server->request_set_selection.notify = seat_request_set_selection;
	wl_signal_add(&server->seat->events.request_set_selection,
			&server->request_set_selection);
}

void sr_seat_finish(struct sr_server *server) {
	wl_list_remove(&server->new_input.link);
	wl_list_remove(&server->request_set_selection.link);
	sr_cursor_finish(&server->cursor);
}
