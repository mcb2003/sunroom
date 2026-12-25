// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_WORKSPACE_H
#define SUNROOM_COMPOSITOR_WORKSPACE_H

#include <stdbool.h>
#include <wayland-util.h>

#include "output.h"

struct sr_server;
struct timespec;
struct sr_toplevel;

/* Left and right follow creation order. Each output keeps a separate
 * history so we can return to the last workspace the user visited. */
struct sr_workspace {
	struct wl_list link; // sr_server.workspaces
	struct wl_list history_link; // sr_output.history or sr_server.parked
	struct sr_output *output;
	struct wlr_scene_tree *tree;
	struct wl_list toplevels; // The first toplevel gets focus on return.
};

/* Each output can have an active workspace. Only the active workspace
 * on the focused output has keyboard focus. */
static inline bool sr_workspace_is_active(const struct sr_workspace *workspace) {
	return workspace && workspace->output && workspace->output->active == workspace;
}

static inline bool sr_workspace_is_focused(const struct sr_workspace *workspace) {
	return sr_workspace_is_active(workspace) && sr_output_is_focused(workspace->output);
}

struct sr_workspace *sr_workspace_create(struct sr_server *server);
void sr_workspace_destroy(struct sr_workspace *workspace);
void sr_workspace_arrange(struct sr_workspace *workspace);
void sr_workspace_map(struct sr_toplevel *toplevel);
void sr_workspace_unmap(struct sr_toplevel *toplevel);
void sr_workspace_move(struct sr_workspace *workspace, struct sr_output *output);
void sr_workspace_migrate(struct sr_server *server, struct sr_output *from,
	struct sr_output *to);
void sr_workspace_step(struct sr_output *output, int direction);
void sr_workspace_frame(struct sr_output *output, const struct timespec *now);
void sr_workspace_stop_slide(struct sr_output *output);
void sr_workspace_previous(struct sr_output *output);
void sr_workspace_close(struct sr_output *output);
void sr_workspace_close_focused(struct sr_output *output);

#endif
