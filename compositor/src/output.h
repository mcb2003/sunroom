// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_OUTPUT_H
#define SUNROOM_COMPOSITOR_OUTPUT_H

#include <wayland-server-core.h>

struct sr_server;
struct wlr_output;

struct sr_output {
	struct wl_list link;
	struct sr_server *server;
	struct wlr_output *wlr_output;
	struct sr_workspace *active;
	struct wl_listener frame;
	struct wl_listener request_state;
	struct wl_listener destroy;
};

void sr_output_create(struct sr_server *server, struct wlr_output *wlr_output);

#endif
