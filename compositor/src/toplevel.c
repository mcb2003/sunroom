// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "toplevel.h"

#include <stdbool.h>
#include <stdlib.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/box.h>

#include "output.h"
#include "server.h"
#include "workspace.h"

static bool toplevel_is_mapped(const struct sr_toplevel *toplevel) {
	return toplevel && toplevel->xdg_toplevel->base->surface->mapped;
}

static bool toplevel_requests_fullscreen_output(const struct sr_toplevel *toplevel) {
	const struct wlr_xdg_toplevel_requested *requested =
		&toplevel->xdg_toplevel->requested;
	return requested->fullscreen && requested->fullscreen_output;
}

static void deactivate_focused(struct wlr_seat *seat) {
	struct wlr_surface *surface = seat->keyboard_state.focused_surface;
	if (surface && surface->mapped) {
		struct wlr_xdg_toplevel *xdg = wlr_xdg_toplevel_try_from_wlr_surface(surface);
		if (xdg) {
			wlr_xdg_toplevel_set_activated(xdg, false);
		}
	}
}

void sr_toplevel_clear_focus(struct sr_server *server) {
	deactivate_focused(server->seat);
	wlr_seat_keyboard_notify_clear_focus(server->seat);
}

void sr_toplevel_focus(struct sr_toplevel *toplevel) {
	if (!sr_toplevel_on_active_workspace(toplevel)) {
		return;
	}
	struct sr_server *server = toplevel->server;
	server->focused_output = sr_toplevel_output(toplevel);
	struct wlr_seat *seat = server->seat;
	struct wlr_surface *surface = toplevel->xdg_toplevel->base->surface;
	if (seat->keyboard_state.focused_surface == surface) {
		return;
	}
	deactivate_focused(seat);
	struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
	/* Raise focused dialogs, but keep the main window beneath them.
	 * In either case, remember which window to focus when we return. */
	if (toplevel->transient) {
		wlr_scene_node_raise_to_top(&toplevel->scene_tree->node);
	}
	wl_list_remove(&toplevel->link);
	wl_list_insert(&toplevel->workspace->toplevels, &toplevel->link);
	wlr_xdg_toplevel_set_activated(toplevel->xdg_toplevel, true);
	/* A held navigation shortcut belongs to the compositor. */
	wlr_seat_keyboard_notify_enter(seat, surface, NULL, 0,
		keyboard ? &keyboard->modifiers : NULL);
}

struct sr_toplevel *sr_toplevel_parent(struct sr_toplevel *toplevel) {
	struct wlr_xdg_toplevel *parent = toplevel->xdg_toplevel->parent;
	if (!parent || !parent->base->surface->mapped) {
		return NULL;
	}
	struct wlr_scene_tree *tree = parent->base->data;
	return tree->node.data;
}

struct sr_toplevel *sr_toplevel_at(struct sr_server *server, double lx, double ly,
		struct wlr_surface **surface, double *sx, double *sy) {
	/* This returns the topmost node in the scene at the given layout coords.
	 * We only care about surface nodes as we are specifically looking for a
	 * surface in the surface tree of an sr_toplevel. */
	struct wlr_scene_node *node = wlr_scene_node_at(
		&server->scene->tree.node, lx, ly, sx, sy);
	if (node == NULL || node->type != WLR_SCENE_NODE_BUFFER) {
		return NULL;
	}
	struct wlr_scene_buffer *scene_buffer = wlr_scene_buffer_from_node(node);
	struct wlr_scene_surface *scene_surface =
		wlr_scene_surface_try_from_buffer(scene_buffer);
	if (!scene_surface) {
		return NULL;
	}

	struct sr_toplevel *toplevel = sr_toplevel_from_tree(node->parent);
	/* During a slide, a neighbouring workspace may be visible. Only the
	 * active workspace on this output can receive pointer input. */
	if (!sr_toplevel_on_active_workspace(toplevel)) {
		return NULL;
	}
	*surface = scene_surface->surface;
	return toplevel;
}

struct sr_toplevel *sr_toplevel_from_tree(struct wlr_scene_tree *tree) {
	while (tree != NULL && tree->node.data == NULL) {
		tree = tree->node.parent;
	}
	return tree ? tree->node.data : NULL;
}

static void xdg_toplevel_map(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, map);

	sr_workspace_map(toplevel);
}

static void xdg_toplevel_unmap(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, unmap);

	sr_workspace_unmap(toplevel);
}

static void clip_surface(struct wlr_xdg_surface *surface, const struct wlr_box *bounds) {
	struct wlr_scene_tree *tree = surface->data;
	int x, y;
	wlr_scene_node_coords(&tree->node, &x, &y);
	struct wlr_box clip = *bounds;
	clip.x += surface->geometry.x - x;
	clip.y += surface->geometry.y - y;
	wlr_scene_subsurface_tree_set_clip(&tree->node, &clip);

	/* Each nested popup has its own surface-local origin. */
	struct wlr_xdg_popup *popup;
	wl_list_for_each(popup, &surface->popups, link) {
		clip_surface(popup->base, bounds);
	}
}

/* Keep windows and their popups within their assigned output, even
 * while their workspace is sliding past the edge of the screen. */
void sr_toplevel_clip(struct sr_toplevel *toplevel) {
	struct sr_output *output = sr_toplevel_output(toplevel);
	if (output) {
		clip_surface(toplevel->xdg_toplevel->base, &output->box);
	}
}

static void position_toplevel(struct sr_toplevel *toplevel) {
	struct sr_output *output = sr_toplevel_output(toplevel);
	if (!output) {
		return;
	}
	/* Centre the window even if the client ignores the configured size.
	 * The scene tree's origin is the XDG window geometry, excluding shadows. */
	const struct wlr_box *geometry = &toplevel->xdg_toplevel->base->geometry;
	wlr_scene_node_set_position(&toplevel->scene_tree->node,
		(output->box.width - geometry->width) / 2,
		(output->box.height - geometry->height) / 2);
	sr_toplevel_clip(toplevel);
}

struct sr_output *sr_toplevel_target_output(struct sr_toplevel *toplevel) {
	struct wlr_output *output = toplevel->xdg_toplevel->requested.fullscreen_output;
	if (toplevel_requests_fullscreen_output(toplevel) && output->data) {
		return output->data;
	}
	return toplevel->server->focused_output;
}

void sr_toplevel_configure(struct sr_toplevel *toplevel) {
	struct wlr_xdg_toplevel *xdg = toplevel->xdg_toplevel;
	if (!xdg->base->initialized) {
		return;
	}

	struct sr_output *output;
	bool transient;
	if (toplevel_is_mapped(toplevel)) {
		output = sr_toplevel_output(toplevel);
		transient = toplevel->transient;
		position_toplevel(toplevel);
	} else {
		/* A pending window must not hold a reference to a disappearing output. */
		struct sr_toplevel *parent = sr_toplevel_parent(toplevel);
		output = parent ? sr_toplevel_output(parent) : sr_toplevel_target_output(toplevel);
		transient = parent != NULL;
	}

	/* Main windows are maximized by default. Transient windows choose
	 * their own size. Either can explicitly request fullscreen. */
	bool fullscreen = output && xdg->requested.fullscreen;
	bool maximized = output && !transient && !fullscreen;
	bool fill = maximized || fullscreen;
	wlr_xdg_toplevel_set_maximized(xdg, maximized);
	wlr_xdg_toplevel_set_fullscreen(xdg, fullscreen);
	wlr_xdg_toplevel_set_size(xdg, fill ? output->box.width : 0,
		fill ? output->box.height : 0);
}

static void xdg_toplevel_commit(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, commit);
	struct wlr_xdg_surface *surface = toplevel->xdg_toplevel->base;
	if (surface->initial_commit) {
		if (!sr_toplevel_parent(toplevel)) {
			toplevel->workspace = sr_workspace_create(toplevel->server);
		}
		sr_toplevel_configure(toplevel);
	} else if (toplevel_is_mapped(toplevel)) {
		position_toplevel(toplevel);
	}
}

static void xdg_toplevel_set_parent(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, set_parent);
	struct sr_toplevel *parent = sr_toplevel_parent(toplevel);
	/* A late parent (e.g. a portal dialog) can join its requesting workspace.
	 * Losing a parent on unmap must leave surviving dialogs where they are. */
	if (parent && toplevel_is_mapped(toplevel) &&
			toplevel->workspace != parent->workspace) {
		sr_workspace_unmap(toplevel);
		sr_workspace_map(toplevel);
	}
}

static void xdg_toplevel_destroy(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, destroy);

	wl_list_remove(&toplevel->map.link);
	wl_list_remove(&toplevel->unmap.link);
	wl_list_remove(&toplevel->commit.link);
	wl_list_remove(&toplevel->destroy.link);
	wl_list_remove(&toplevel->set_parent.link);
	wl_list_remove(&toplevel->request_maximize.link);
	wl_list_remove(&toplevel->request_fullscreen.link);

	/* An initially configured window may never have mapped. */
	if (toplevel->workspace) {
		sr_workspace_destroy(toplevel->workspace);
	}
	toplevel->scene_tree->node.data = NULL;
	free(toplevel);
}

/* XDG requires a configure even when policy leaves the state unchanged. */
static void xdg_toplevel_request_maximize(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, request_maximize);
	sr_toplevel_configure(toplevel);
}

static void xdg_toplevel_request_fullscreen(struct wl_listener *listener, void *data) {
	struct sr_toplevel *toplevel = wl_container_of(listener, toplevel, request_fullscreen);
	/* A main window going fullscreen on another output takes its whole
	 * workspace with it. */
	if (toplevel_is_mapped(toplevel) && !toplevel->transient &&
			toplevel_requests_fullscreen_output(toplevel)) {
		struct sr_output *output = sr_toplevel_target_output(toplevel);
		if (output && output != sr_toplevel_output(toplevel)) {
			sr_workspace_move(toplevel->workspace, output);
			return;
		}
	}
	sr_toplevel_configure(toplevel);
}

void sr_toplevel_create(struct sr_server *server, struct wlr_xdg_toplevel *xdg_toplevel) {
	struct sr_toplevel *toplevel = calloc(1, sizeof(*toplevel));
	toplevel->server = server;
	toplevel->xdg_toplevel = xdg_toplevel;
	toplevel->scene_tree =
		wlr_scene_xdg_surface_create(&toplevel->server->scene->tree, xdg_toplevel->base);
	wlr_scene_node_set_enabled(&toplevel->scene_tree->node, false);
	toplevel->scene_tree->node.data = toplevel;
	xdg_toplevel->base->data = toplevel->scene_tree;

	toplevel->map.notify = xdg_toplevel_map;
	wl_signal_add(&xdg_toplevel->base->surface->events.map, &toplevel->map);
	toplevel->unmap.notify = xdg_toplevel_unmap;
	wl_signal_add(&xdg_toplevel->base->surface->events.unmap, &toplevel->unmap);
	toplevel->commit.notify = xdg_toplevel_commit;
	wl_signal_add(&xdg_toplevel->base->surface->events.commit, &toplevel->commit);

	toplevel->destroy.notify = xdg_toplevel_destroy;
	wl_signal_add(&xdg_toplevel->events.destroy, &toplevel->destroy);

	toplevel->set_parent.notify = xdg_toplevel_set_parent;
	wl_signal_add(&xdg_toplevel->events.set_parent, &toplevel->set_parent);
	toplevel->request_maximize.notify = xdg_toplevel_request_maximize;
	wl_signal_add(&xdg_toplevel->events.request_maximize, &toplevel->request_maximize);
	toplevel->request_fullscreen.notify = xdg_toplevel_request_fullscreen;
	wl_signal_add(&xdg_toplevel->events.request_fullscreen, &toplevel->request_fullscreen);
}
