// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_TOPLEVEL_H
#define SUNROOM_COMPOSITOR_TOPLEVEL_H

#include <stdbool.h>
#include <stddef.h>
#include <wayland-server-core.h>

#include "workspace.h"

struct sr_server;
struct wlr_surface;
struct wlr_xdg_toplevel;

/* A toplevel can map and unmap repeatedly. While mapped it belongs to
 * exactly one workspace, even when all outputs are disconnected. */
struct sr_toplevel {
	struct wl_list link;
	struct sr_server *server;
	struct sr_workspace *workspace; // May be reserved before mapping.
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

static inline bool sr_toplevel_on_active_workspace(
		const struct sr_toplevel *toplevel) {
	return toplevel && sr_workspace_is_active(toplevel->workspace);
}

static inline struct sr_output *sr_toplevel_output(
		const struct sr_toplevel *toplevel) {
	return toplevel && toplevel->workspace ? toplevel->workspace->output : NULL;
}

void sr_toplevel_create(struct sr_server *server, struct wlr_xdg_toplevel *xdg_toplevel);
struct sr_toplevel *sr_toplevel_from_tree(struct wlr_scene_tree *tree);
void sr_toplevel_clip(struct sr_toplevel *toplevel);
void sr_toplevel_configure(struct sr_toplevel *toplevel);
void sr_toplevel_clear_focus(struct sr_server *server);
void sr_toplevel_focus(struct sr_toplevel *toplevel);
struct sr_output *sr_toplevel_target_output(struct sr_toplevel *toplevel);
struct sr_toplevel *sr_toplevel_parent(struct sr_toplevel *toplevel);
struct sr_toplevel *sr_toplevel_at(struct sr_server *server, double lx, double ly,
		struct wlr_surface **surface, double *sx, double *sy);

#endif
