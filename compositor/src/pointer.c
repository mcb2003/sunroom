// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "pointer.h"

#include <stdlib.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_input_device.h>

#include "seat.h"
#include "server.h"

struct sr_pointer {
	struct wl_list link;
	struct sr_server *server;
	struct wl_listener destroy;
};

static void pointer_handle_destroy(struct wl_listener *listener, void *data) {
	struct sr_pointer *pointer = wl_container_of(listener, pointer, destroy);
	/* wlr_cursor detaches the device automatically. */
	wl_list_remove(&pointer->destroy.link);
	wl_list_remove(&pointer->link);
	sr_seat_update_capabilities(pointer->server);
	free(pointer);
}

void sr_pointer_create(struct sr_server *server, struct wlr_input_device *device) {
	struct sr_pointer *pointer = calloc(1, sizeof(*pointer));
	if (!pointer) {
		return;
	}
	pointer->server = server;
	pointer->destroy.notify = pointer_handle_destroy;
	wl_signal_add(&device->events.destroy, &pointer->destroy);
	wl_list_insert(&server->pointers, &pointer->link);
	wlr_cursor_attach_input_device(server->cursor.wlr_cursor, device);
}
