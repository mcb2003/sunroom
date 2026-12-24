// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_CURSOR_H
#define SUNROOM_COMPOSITOR_CURSOR_H

#include <stdint.h>
#include <wayland-server-core.h>
#include <wlr/util/box.h>

struct sr_server;
struct sr_toplevel;

enum sr_cursor_mode {
	SR_CURSOR_PASSTHROUGH,
	SR_CURSOR_MOVE,
	SR_CURSOR_RESIZE,
};

struct sr_cursor {
	struct sr_server *server;
	struct wlr_cursor *wlr_cursor;
	struct wlr_xcursor_manager *manager;
	struct wl_listener motion;
	struct wl_listener motion_absolute;
	struct wl_listener button;
	struct wl_listener axis;
	struct wl_listener frame;
	struct wl_listener request_cursor;
	struct wl_listener pointer_focus_change;

	enum sr_cursor_mode mode;
	struct sr_toplevel *grabbed_toplevel;
	double grab_x, grab_y;
	struct wlr_box grab_geobox;
	uint32_t resize_edges;
};

void sr_cursor_init(struct sr_cursor *cursor, struct sr_server *server);
void sr_cursor_finish(struct sr_cursor *cursor);
void sr_cursor_begin_interactive(struct sr_cursor *cursor, struct sr_toplevel *toplevel,
		enum sr_cursor_mode mode, uint32_t edges);
void sr_cursor_cancel_grab(struct sr_cursor *cursor, struct sr_toplevel *toplevel);

#endif
