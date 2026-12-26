// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_SERVER_H
#define SUNWARD_SERVER_H

#include <stdbool.h>
#include <wayland-server-core.h>

#include "cursor.h"

struct sw_server {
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
	struct sw_output *focused_output;
	struct wl_listener new_output;

	struct wlr_seat *seat;
	struct wl_listener new_input;
	struct wl_listener request_set_selection;
	struct wl_list keyboards;
	struct wl_list pointers;
	struct sw_cursor cursor;
};

static inline bool sw_server_has_pointers(const struct sw_server *server) {
	return !wl_list_empty(&server->pointers);
}

static inline bool sw_server_has_keyboards(const struct sw_server *server) {
	return !wl_list_empty(&server->keyboards);
}

bool sw_server_init(struct sw_server *server);
void sw_server_finish(struct sw_server *server);
int sw_server_run(const char *startup_cmd);

#endif
