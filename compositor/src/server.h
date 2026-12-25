// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_SERVER_H
#define SUNROOM_COMPOSITOR_SERVER_H

#include <stdbool.h>
#include <wayland-server-core.h>

#include "cursor.h"

struct sr_server {
	struct wl_display *wl_display;
	struct wlr_backend *backend;
	struct wlr_session *session;
	struct wlr_renderer *renderer;
	struct wlr_allocator *allocator;
	struct wlr_scene *scene;
	struct wlr_scene_output_layout *scene_layout;

	struct wlr_xdg_shell *xdg_shell;
	struct wl_listener new_xdg_toplevel;
	struct wl_listener new_xdg_popup;
	struct wl_list workspaces;
	struct wl_list parked; // Retain history while no output is connected.

	struct wlr_output_layout *output_layout;
	struct wl_list outputs;
	struct sr_output *focused_output;
	struct wl_listener new_output;

	struct wlr_seat *seat;
	struct wl_listener new_input;
	struct wl_listener request_set_selection;
	struct wl_list keyboards;
	struct wl_list pointers;
	struct sr_cursor cursor;
};

static inline bool sr_server_has_pointers(const struct sr_server *server) {
	return !wl_list_empty(&server->pointers);
}

static inline bool sr_server_has_keyboards(const struct sr_server *server) {
	return !wl_list_empty(&server->keyboards);
}

int sr_server_run(const char *startup_cmd);

#endif
