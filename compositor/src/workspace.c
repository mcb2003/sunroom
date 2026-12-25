// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "workspace.h"

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xdg_shell.h>

#include "cursor.h"
#include "output.h"
#include "server.h"
#include "slide.h"
#include "toplevel.h"

/* A client may never map its window. We can reserve a workspace during
 * initial configuration, but only add it to the lists when a window maps. */
struct sr_workspace *sr_workspace_create(struct sr_server *server) {
	struct sr_workspace *workspace = calloc(1, sizeof(*workspace));
	wl_list_init(&workspace->link);
	wl_list_init(&workspace->history_link);
	wl_list_init(&workspace->toplevels);
	workspace->tree = wlr_scene_tree_create(&server->scene->tree);
	wlr_scene_node_set_enabled(&workspace->tree->node, false);
	return workspace;
}

void sr_workspace_destroy(struct sr_workspace *workspace) {
	assert(wl_list_empty(&workspace->toplevels));
	wl_list_remove(&workspace->link);
	wl_list_remove(&workspace->history_link);
	wlr_scene_node_destroy(&workspace->tree->node);
	free(workspace);
}

static struct sr_toplevel *focused_toplevel(struct sr_workspace *workspace) {
	struct sr_toplevel *first = wl_container_of(workspace->toplevels.next, first, link);
	return first;
}

static void dismiss_popups(struct sr_workspace *workspace) {
	struct sr_toplevel *toplevel;
	wl_list_for_each(toplevel, &workspace->toplevels, link) {
		struct wlr_xdg_popup *popup, *tmp;
		wl_list_for_each_safe(popup, tmp, &toplevel->xdg_toplevel->base->popups, link) {
			wlr_xdg_popup_destroy(popup);
		}
	}
}

static void remember_workspace(struct sr_workspace *workspace) {
	wl_list_remove(&workspace->history_link);
	wl_list_insert(&workspace->output->history, &workspace->history_link);
}

static void activate(struct sr_workspace *workspace) {
	struct sr_output *output = workspace->output;
	/* Dismiss menus and other popups when leaving a workspace. */
	if (output->active && !sr_workspace_is_active(workspace)) {
		dismiss_popups(output->active);
	}
	output->active = workspace;
	if (sr_output_is_focused(output)) {
		sr_toplevel_focus(focused_toplevel(workspace));
	}
}

static void position_workspace(struct sr_workspace *workspace, int offset) {
	struct sr_output *output = workspace->output;
	wlr_scene_node_set_position(&workspace->tree->node,
		output->box.x + offset, output->box.y);
	struct sr_toplevel *toplevel;
	wl_list_for_each(toplevel, &workspace->toplevels, link) {
		sr_toplevel_clip(toplevel);
	}
}

/* Changing the workspace strip invalidates its indices. Settle on the
 * active workspace before the order changes. */
void sr_workspace_stop_slide(struct sr_output *output) {
	if (!output || !output->slide.moving) {
		return;
	}
	output->slide.moving = false;
	struct sr_workspace *workspace;
	wl_list_for_each(workspace, &output->history, history_link) {
		wlr_scene_node_set_enabled(&workspace->tree->node,
			sr_workspace_is_active(workspace));
	}
	position_workspace(output->active, 0);
	remember_workspace(output->active);
}

static void show_workspace(struct sr_workspace *workspace) {
	struct sr_output *output = workspace->output;
	sr_workspace_stop_slide(output);
	if (output->active && !sr_workspace_is_active(workspace)) {
		wlr_scene_node_set_enabled(&output->active->tree->node, false);
	}
	position_workspace(workspace, 0);
	wlr_scene_node_set_enabled(&workspace->tree->node, true);
	activate(workspace);
	remember_workspace(workspace);
	sr_cursor_refresh(&output->server->cursor);
}

void sr_workspace_step(struct sr_output *output, int direction) {
	if (!sr_output_has_active_workspace(output)) {
		return;
	}
	int active = 0, count = 0;
	struct sr_workspace *workspace;
	wl_list_for_each(workspace, &output->server->workspaces, link) {
		if (workspace->output == output) {
			if (sr_workspace_is_active(workspace)) {
				active = count;
			}
			count++;
		}
	}
	if (!output->slide.moving) {
		clock_gettime(CLOCK_MONOTONIC, &output->last_frame);
	}
	sr_slide_step(&output->slide, active, count, direction);
	if (output->slide.moving) {
		wlr_output_schedule_frame(output->wlr_output);
	}
}

void sr_workspace_frame(struct sr_output *output, const struct timespec *now) {
	struct sr_slide *slide = &output->slide;
	if (!slide->moving) {
		return;
	}
	double elapsed = now->tv_sec - output->last_frame.tv_sec +
		(now->tv_nsec - output->last_frame.tv_nsec) / 1e9;
	output->last_frame = *now;
	sr_slide_advance(slide, elapsed);

	int index = 0;
	struct sr_workspace *workspace;
	wl_list_for_each(workspace, &output->server->workspaces, link) {
		if (workspace->output != output) {
			continue;
		}
		double distance = index++ - slide->position;
		/* Two workspaces can be visible during a slide. Switch the active
		 * workspace once the incoming one covers more than half the output. */
		bool visible = fabs(distance) < 1;
		if (visible) {
			position_workspace(workspace, lround(distance * output->box.width));
		}
		wlr_scene_node_set_enabled(&workspace->tree->node, visible);
		if (fabs(distance) < 0.5 && !sr_workspace_is_active(workspace)) {
			activate(workspace);
		}
	}
	/* Update history only when the slide settles. Workspaces we pass
	 * through on the way keep their previous place in the history. */
	if (!slide->moving) {
		remember_workspace(output->active);
	}
	sr_cursor_refresh(&output->server->cursor);
}

void sr_workspace_previous(struct sr_output *output) {
	if (!output) {
		return;
	}
	struct sr_workspace *workspace;
	wl_list_for_each(workspace, &output->history, history_link) {
		if (!sr_workspace_is_active(workspace)) {
			show_workspace(workspace);
			return;
		}
	}
}

void sr_workspace_close_focused(struct sr_output *output) {
	if (sr_output_has_active_workspace(output)) {
		sr_workspace_stop_slide(output);
		wlr_xdg_toplevel_send_close(focused_toplevel(output->active)->xdg_toplevel);
	}
}

void sr_workspace_close(struct sr_output *output) {
	if (!sr_output_has_active_workspace(output)) {
		return;
	}
	sr_workspace_stop_slide(output);
	/* Close events are asynchronous. This dispatch covers the current members
	 * only, leaving any subsequent save prompts for the user to answer. */
	struct sr_toplevel *toplevel;
	wl_list_for_each(toplevel, &output->active->toplevels, link) {
		wlr_xdg_toplevel_send_close(toplevel->xdg_toplevel);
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

static void assign_output(struct sr_workspace *workspace, struct sr_output *output,
		struct wl_list *history) {
	wlr_scene_node_set_enabled(&workspace->tree->node, false);
	wl_list_remove(&workspace->history_link);
	wl_list_insert(history->prev, &workspace->history_link);
	workspace->output = output;
	sr_workspace_arrange(workspace);
}

/* Keep an active workspace in front on its new output. If the workspace
 * had keyboard focus, transfer focus to the new output too. */
void sr_workspace_move(struct sr_workspace *workspace, struct sr_output *output) {
	struct sr_output *old = workspace->output;
	sr_workspace_stop_slide(old);
	sr_workspace_stop_slide(output);
	bool was_active = sr_workspace_is_active(workspace);
	bool was_focused = sr_workspace_is_focused(workspace);
	assign_output(workspace, output, &output->history);
	if (was_active) {
		old->active = NULL;
		if (was_focused) {
			output->server->focused_output = output;
		}
		sr_workspace_previous(old);
	}
	if (was_active || !output->active) {
		show_workspace(workspace);
	}
}

/* Move a disconnected output's workspaces to a surviving output. If
 * none remain, park them until a display is connected again. */
void sr_workspace_migrate(struct sr_server *server, struct sr_output *from,
		struct sr_output *to) {
	struct wl_list *source = from ? &from->history : &server->parked;
	struct wl_list *destination = to ? &to->history : &server->parked;
	if (wl_list_empty(source)) {
		return;
	}

	sr_workspace_stop_slide(from);
	sr_workspace_stop_slide(to);

	/* Append in MRU order without displacing the destination's current app. */
	if (sr_output_has_active_workspace(from)) {
		dismiss_popups(from->active);
	}
	struct sr_workspace *workspace, *tmp;
	wl_list_for_each_safe(workspace, tmp, source, history_link) {
		assign_output(workspace, to, destination);
	}
	if (!to) {
		sr_toplevel_clear_focus(server);
		wlr_seat_pointer_notify_clear_focus(server->seat);
	} else if (!to->active) {
		sr_workspace_previous(to);
	} else if (sr_output_is_focused(to)) {
		sr_toplevel_focus(focused_toplevel(to->active));
		sr_cursor_refresh(&server->cursor);
	}
}

void sr_workspace_map(struct sr_toplevel *toplevel) {
	struct sr_server *server = toplevel->server;
	/* Toplevels without a mapped parent get their own workspace. Transient
	 * windows join their parent's workspace. Check again here because the
	 * parent can change between the initial configure and the first buffer. */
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
		workspace->output = sr_toplevel_target_output(toplevel);
		wl_list_insert(server->workspaces.prev, &workspace->link);
		if (!workspace->output) {
			wl_list_insert(&server->parked, &workspace->history_link);
		}
	}
	wl_list_insert(&workspace->toplevels, &toplevel->link);
	wlr_scene_node_reparent(&toplevel->scene_tree->node, workspace->tree);
	wlr_scene_node_set_enabled(&toplevel->scene_tree->node, true);
	sr_workspace_arrange(workspace);

	/* A dialog in a background workspace must not steal focus. */
	struct sr_output *output = workspace->output;
	if (output && !parent) {
		server->focused_output = output;
		show_workspace(workspace);
	} else if (sr_workspace_is_focused(workspace)) {
		sr_toplevel_focus(focused_toplevel(workspace));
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

	/* A dialog can keep the workspace alive after the main window closes. */
	if (!wl_list_empty(&workspace->toplevels)) {
		if (sr_workspace_is_focused(workspace)) {
			sr_toplevel_focus(focused_toplevel(workspace));
		}
		return;
	}

	sr_workspace_stop_slide(output);
	bool was_active = sr_workspace_is_active(workspace);
	if (was_active) {
		output->active = NULL;
	}
	sr_workspace_destroy(workspace);
	if (was_active) {
		/* Return to the most recently visited workspace on this output. */
		sr_workspace_previous(output);
		if (!output->active && sr_output_is_focused(output)) {
			sr_toplevel_clear_focus(server);
			sr_cursor_refresh(&server->cursor);
		}
	}
}
