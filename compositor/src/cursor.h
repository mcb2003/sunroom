// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_CURSOR_H
#define SUNROOM_COMPOSITOR_CURSOR_H

#include <stdbool.h>
#include <wayland-server-core.h>

struct sr_server;

struct sr_cursor_gesture {
	struct sr_cursor *cursor;
	struct wl_listener activity;
};

struct sr_cursor {
	struct sr_server *server;
	struct wlr_cursor *wlr_cursor;
	struct wlr_xcursor_manager *manager;
	bool active; // A client can hide an active pointer's image.
	struct wl_event_source *idle_timer;
	struct wl_listener motion;
	struct wl_listener motion_absolute;
	struct wl_listener button;
	struct wl_listener axis;
	struct wl_listener frame;
	struct sr_cursor_gesture gestures[8];
	struct wl_listener request_cursor;
	struct wl_listener pointer_focus_change;
};

void sr_cursor_init(struct sr_cursor *cursor, struct sr_server *server);
void sr_cursor_deactivate(struct sr_cursor *cursor);
void sr_cursor_refresh(struct sr_cursor *cursor);
void sr_cursor_finish(struct sr_cursor *cursor);

#endif
