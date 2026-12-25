// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_OUTPUT_H
#define SUNWARD_OUTPUT_H

#include <stdbool.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wlr/util/box.h>

#include "slide.h"

struct sw_server;
struct wlr_output;

struct sw_output {
	struct wl_list link;
	struct sw_server *server;
	struct wlr_output *wlr_output;
	struct sw_workspace *active; // NULL on an empty output.
	struct wl_list history; // Most recently visited workspace first.
	struct wlr_box box; // Output bounds in layout coordinates.
	struct sw_slide slide;
	struct timespec last_frame;
	struct wl_listener layout_change;
	struct wl_listener frame;
	struct wl_listener request_state;
	struct wl_listener destroy;
};

static inline bool sw_output_has_active_workspace(const struct sw_output *output) {
	return output && output->active;
}

bool sw_output_is_focused(const struct sw_output *output);
void sw_output_create(struct sw_server *server, struct wlr_output *wlr_output);

#endif
