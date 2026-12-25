// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_CURSOR_H
#define SUNWARD_CURSOR_H

#include <stdbool.h>
#include <wayland-server-core.h>

struct sw_server;

struct sw_cursor_gesture {
	struct sw_cursor *cursor;
	struct wl_listener activity;
};

struct sw_cursor {
	struct sw_server *server;
	struct wlr_cursor *wlr_cursor;
	struct wlr_xcursor_manager *manager;
	bool active; // A client can hide an active pointer's image.
	struct wl_event_source *idle_timer;
	struct wl_listener motion;
	struct wl_listener motion_absolute;
	struct wl_listener button;
	struct wl_listener axis;
	struct wl_listener frame;
	struct sw_cursor_gesture gestures[8];
	struct wl_listener request_cursor;
	struct wl_listener pointer_focus_change;
};

void sw_cursor_init(struct sw_cursor *cursor, struct sw_server *server);
void sw_cursor_deactivate(struct sw_cursor *cursor);
void sw_cursor_refresh(struct sw_cursor *cursor);
void sw_cursor_finish(struct sw_cursor *cursor);

#endif
