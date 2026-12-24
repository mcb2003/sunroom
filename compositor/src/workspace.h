// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_WORKSPACE_H
#define SUNROOM_COMPOSITOR_WORKSPACE_H

#include <wayland-util.h>

struct sr_output;
struct sr_server;
struct sr_toplevel;

struct sr_workspace {
	struct wl_list link;
	struct sr_output *output;
	struct wlr_scene_tree *tree;
	struct wl_list toplevels;
};

struct sr_workspace *sr_workspace_create(struct sr_server *server);
void sr_workspace_destroy(struct sr_workspace *workspace);
void sr_workspace_arrange(struct sr_workspace *workspace);
void sr_workspace_map(struct sr_toplevel *toplevel);
void sr_workspace_unmap(struct sr_toplevel *toplevel);
void sr_workspace_next(struct sr_output *output);

#endif
