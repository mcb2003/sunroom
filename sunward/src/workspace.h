// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_WORKSPACE_H
#define SUNWARD_WORKSPACE_H

#include <stdbool.h>
#include <wayland-util.h>

#include "output.h"

struct sw_server;
struct timespec;
struct sw_toplevel;

/* Left and right follow creation order. Each output keeps a separate
 * history so we can return to the last workspace the user visited. */
struct sw_workspace {
	struct wl_list link; // sw_server.workspaces
	struct wl_list history_link; // sw_output.history or sw_server.parked
	struct sw_output *output;
	struct wlr_scene_tree *tree;
	struct wl_list toplevels; // The first toplevel gets focus on return.
};

/* Each output can have an active workspace. Only the active workspace
 * on the focused output has keyboard focus. */
static inline bool sw_workspace_is_active(const struct sw_workspace *workspace) {
	return workspace && workspace->output && workspace->output->active == workspace;
}

static inline bool sw_workspace_is_focused(const struct sw_workspace *workspace) {
	return sw_workspace_is_active(workspace) && sw_output_is_focused(workspace->output);
}

struct sw_workspace *sw_workspace_create(struct sw_server *server);
void sw_workspace_destroy(struct sw_workspace *workspace);
void sw_workspace_arrange(struct sw_workspace *workspace);
void sw_workspace_map(struct sw_toplevel *toplevel);
void sw_workspace_unmap(struct sw_toplevel *toplevel);
void sw_workspace_move(struct sw_workspace *workspace, struct sw_output *output);
void sw_workspace_migrate(struct sw_server *server, struct sw_output *from,
	struct sw_output *to);
void sw_workspace_step(struct sw_output *output, int direction);
void sw_workspace_frame(struct sw_output *output, const struct timespec *now);
void sw_workspace_stop_slide(struct sw_output *output);
void sw_workspace_previous(struct sw_output *output);
void sw_workspace_close(struct sw_output *output);
void sw_workspace_close_focused(struct sw_output *output);

#endif
