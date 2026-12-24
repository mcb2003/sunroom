// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "workspace.h"

#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>

#include "output.h"
#include "server.h"
#include "toplevel.h"

struct sr_workspace *sr_workspace_create(struct sr_server *server) {
	struct sr_workspace *workspace = calloc(1, sizeof(*workspace));
	wl_list_init(&workspace->link);
	wl_list_init(&workspace->toplevels);
	workspace->tree = wlr_scene_tree_create(&server->scene->tree);
	wlr_scene_node_set_enabled(&workspace->tree->node, false);
	return workspace;
}

void sr_workspace_destroy(struct sr_workspace *workspace) {
	assert(wl_list_empty(&workspace->toplevels));
	wl_list_remove(&workspace->link);
	wlr_scene_node_destroy(&workspace->tree->node);
	free(workspace);
}

static void focus_workspace(struct sr_workspace *workspace) {
	struct sr_toplevel *first = wl_container_of(workspace->toplevels.next, first, link);
	sr_toplevel_focus(first);
}

static void show_workspace(struct sr_workspace *workspace) {
	struct sr_output *output = workspace->output;
	if (output->active) {
		wlr_scene_node_set_enabled(&output->active->tree->node, false);
	}
	output->active = workspace;
	wlr_scene_node_set_enabled(&workspace->tree->node, true);
	if (output == output->server->focused_output) {
		focus_workspace(workspace);
	}
}

void sr_workspace_next(struct sr_output *output) {
	if (!output) {
		return;
	}
	struct wl_list *list = &output->server->workspaces;
	struct wl_list *start = output->active ? &output->active->link : list;
	for (struct wl_list *link = start->next; link != start; link = link->next) {
		if (link == list) {
			continue;
		}
		struct sr_workspace *workspace = wl_container_of(link, workspace, link);
		if (workspace->output == output) {
			show_workspace(workspace);
			return;
		}
	}
}

void sr_workspace_arrange(struct sr_workspace *workspace) {
	struct sr_output *output = workspace->output;
	if (!output) {
		return;
	}
	wlr_scene_node_set_position(&workspace->tree->node, output->box.x, output->box.y);
	struct sr_toplevel *toplevel;
	wl_list_for_each(toplevel, &workspace->toplevels, link) {
		sr_toplevel_configure(toplevel);
	}
}

void sr_workspace_map(struct sr_toplevel *toplevel) {
	struct sr_server *server = toplevel->server;
	/* Parentage can change between the initial configure and the first buffer. */
	struct sr_toplevel *parent = sr_toplevel_parent(toplevel);
	toplevel->transient = parent != NULL;
	if (parent) {
		if (toplevel->workspace) {
			sr_workspace_destroy(toplevel->workspace);
		}
		toplevel->workspace = parent->workspace;
	} else if (!toplevel->workspace) {
		toplevel->workspace = sr_workspace_create(server);
	}

	struct sr_workspace *workspace = toplevel->workspace;
	if (!parent) {
		workspace->output = server->focused_output;
		wl_list_insert(server->workspaces.prev, &workspace->link);
	}
	wl_list_insert(&workspace->toplevels, &toplevel->link);
	wlr_scene_node_reparent(&toplevel->scene_tree->node, workspace->tree);
	wlr_scene_node_set_enabled(&toplevel->scene_tree->node, true);
	sr_workspace_arrange(workspace);

	/* A dialog in a background workspace must not steal focus. */
	struct sr_output *output = workspace->output;
	if (output && !parent) {
		show_workspace(workspace);
	} else if (output && output->active == workspace && output == server->focused_output) {
		focus_workspace(workspace);
	}
}

void sr_workspace_unmap(struct sr_toplevel *toplevel) {
	struct sr_workspace *workspace = toplevel->workspace;
	struct sr_output *output = workspace->output;
	struct sr_server *server = toplevel->server;

	/* The XDG surface can survive its workspace and map again. */
	wlr_scene_node_set_enabled(&toplevel->scene_tree->node, false);
	wlr_scene_node_reparent(&toplevel->scene_tree->node, &server->scene->tree);
	wl_list_remove(&toplevel->link);
	toplevel->workspace = NULL;

	if (!wl_list_empty(&workspace->toplevels)) {
		if (output && output->active == workspace && output == server->focused_output) {
			focus_workspace(workspace);
		}
		return;
	}

	if (output && output->active == workspace) {
		output->active = NULL;
		workspace->output = NULL;
		sr_workspace_next(output);
		if (!output->active && output == server->focused_output) {
			wlr_seat_keyboard_notify_clear_focus(server->seat);
		}
	}
	sr_workspace_destroy(workspace);
}
