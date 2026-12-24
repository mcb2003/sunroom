// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "popup.h"

#include <stdlib.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/box.h>

#include "output.h"
#include "toplevel.h"
#include "workspace.h"

struct sr_popup {
	struct wlr_xdg_popup *xdg_popup;
	struct wl_listener commit;
	struct wl_listener reposition;
	struct wl_listener destroy;
};

static void constrain_popup(struct wlr_xdg_popup *popup) {
	struct sr_toplevel *root = sr_toplevel_from_tree(popup->base->data);
	if (!root || !root->workspace || !root->workspace->output) {
		wlr_xdg_surface_schedule_configure(popup->base);
		return;
	}

	/* wlroots expects the output box in root surface coordinates. The scene
	 * node is relative to the workspace and starts at the window geometry. */
	const struct wlr_box *geometry = &root->xdg_toplevel->base->geometry;
	struct wlr_box box = root->workspace->output->box;
	box.x = geometry->x - root->scene_tree->node.x;
	box.y = geometry->y - root->scene_tree->node.y;
	wlr_xdg_popup_unconstrain_from_box(popup, &box);
}

static void xdg_popup_commit(struct wl_listener *listener, void *data) {
	struct sr_popup *popup = wl_container_of(listener, popup, commit);
	struct wlr_xdg_surface *base = popup->xdg_popup->base;
	if (base->initial_commit) {
		constrain_popup(popup->xdg_popup);
	} else if (base->surface->mapped) {
		/* Positioners can disallow adjustments or request oversized popups. */
		struct sr_toplevel *root = sr_toplevel_from_tree(base->data);
		if (root) {
			sr_toplevel_clip(root);
		}
	}
}

static void xdg_popup_reposition(struct wl_listener *listener, void *data) {
	struct sr_popup *popup = wl_container_of(listener, popup, reposition);
	constrain_popup(popup->xdg_popup);
}

static void xdg_popup_destroy(struct wl_listener *listener, void *data) {
	/* Called when the xdg_popup is destroyed. */
	struct sr_popup *popup = wl_container_of(listener, popup, destroy);

	wl_list_remove(&popup->commit.link);
	wl_list_remove(&popup->reposition.link);
	wl_list_remove(&popup->destroy.link);

	free(popup);
}

void sr_popup_create(struct wlr_xdg_popup *xdg_popup) {
	if (!xdg_popup->parent) {
		return;
	}
	struct wlr_xdg_surface *parent = wlr_xdg_surface_try_from_wlr_surface(xdg_popup->parent);
	if (!parent || !parent->data) {
		return;
	}

	struct sr_popup *popup = calloc(1, sizeof(*popup));
	popup->xdg_popup = xdg_popup;

	/* We must add xdg popups to the scene graph so they get rendered. The
	 * wlroots scene graph provides a helper for this, but to use it we must
	 * provide the proper parent scene node of the xdg popup. To enable this,
	 * we always set the user data field of xdg_surfaces to the corresponding
	 * scene node. */
	struct wlr_scene_tree *parent_tree = parent->data;
	xdg_popup->base->data = wlr_scene_xdg_surface_create(parent_tree, xdg_popup->base);

	popup->commit.notify = xdg_popup_commit;
	wl_signal_add(&xdg_popup->base->surface->events.commit, &popup->commit);

	popup->reposition.notify = xdg_popup_reposition;
	wl_signal_add(&xdg_popup->events.reposition, &popup->reposition);

	popup->destroy.notify = xdg_popup_destroy;
	wl_signal_add(&xdg_popup->events.destroy, &popup->destroy);
}
