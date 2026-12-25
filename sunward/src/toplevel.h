// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_TOPLEVEL_H
#define SUNWARD_TOPLEVEL_H

#include <stdbool.h>
#include <stddef.h>
#include <wayland-server-core.h>

#include "workspace.h"

struct sw_server;
struct wlr_surface;
struct wlr_xdg_toplevel;

/* A toplevel can map and unmap repeatedly. While mapped it belongs to
 * exactly one workspace, even when all outputs are disconnected. */
struct sw_toplevel {
	struct wl_list link;
	struct sw_server *server;
	struct sw_workspace *workspace; // May be reserved before mapping.
	bool transient;
	struct wlr_xdg_toplevel *xdg_toplevel;
	struct wlr_scene_tree *scene_tree;
	struct wl_listener map;
	struct wl_listener unmap;
	struct wl_listener commit;
	struct wl_listener destroy;
	struct wl_listener set_parent;
	struct wl_listener request_maximize;
	struct wl_listener request_fullscreen;
};

static inline bool sw_toplevel_on_active_workspace(
		const struct sw_toplevel *toplevel) {
	return toplevel && sw_workspace_is_active(toplevel->workspace);
}

static inline struct sw_output *sw_toplevel_output(
		const struct sw_toplevel *toplevel) {
	return toplevel && toplevel->workspace ? toplevel->workspace->output : NULL;
}

void sw_toplevel_create(struct sw_server *server, struct wlr_xdg_toplevel *xdg_toplevel);
struct sw_toplevel *sw_toplevel_from_tree(struct wlr_scene_tree *tree);
void sw_toplevel_clip(struct sw_toplevel *toplevel);
void sw_toplevel_configure(struct sw_toplevel *toplevel);
void sw_toplevel_clear_focus(struct sw_server *server);
void sw_toplevel_focus(struct sw_toplevel *toplevel);
struct sw_output *sw_toplevel_target_output(struct sw_toplevel *toplevel);
struct sw_toplevel *sw_toplevel_parent(struct sw_toplevel *toplevel);
struct sw_toplevel *sw_toplevel_at(struct sw_server *server, double lx, double ly,
		struct wlr_surface **surface, double *sx, double *sy);

#endif
