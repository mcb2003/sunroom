// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "output.h"

#include <stdbool.h>
#include <stdlib.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/box.h>

#include "server.h"
#include "workspace.h"

bool sw_output_is_focused(const struct sw_output *output) {
	return output && output->server->focused_output == output;
}

static void output_frame(struct wl_listener *listener, void *data) {
	/* This function is called every time an output is ready to display a frame,
	 * generally at the output's refresh rate (e.g. 60 Hz). */
	struct sw_output *output = wl_container_of(listener, output, frame);
	struct wlr_scene *scene = output->server->scene;

	struct wlr_scene_output *scene_output = wlr_scene_get_scene_output(
		scene, output->wlr_output);

	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	sw_workspace_frame(output, &now);
	wlr_scene_output_commit(scene_output, NULL);
	wlr_scene_output_send_frame_done(scene_output, &now);
	/* A slide must keep advancing even when all the clients are idle. */
	if (output->slide.moving) {
		wlr_output_schedule_frame(output->wlr_output);
	}
}

static void output_request_state(struct wl_listener *listener, void *data) {
	/* This function is called when the backend requests a new state for
	 * the output. For example, Wayland and X11 backends request a new mode
	 * when the output window is resized. */
	struct sw_output *output = wl_container_of(listener, output, request_state);
	const struct wlr_output_event_request_state *event = data;
	wlr_output_commit_state(output->wlr_output, event->state);
}

static void output_layout_change(struct wl_listener *listener, void *data) {
	struct sw_output *output = wl_container_of(listener, output, layout_change);
	struct wlr_box box;
	wlr_output_layout_get_box(output->server->output_layout, output->wlr_output, &box);
	if (wlr_box_equal(&box, &output->box)) {
		return;
	}
	sw_workspace_stop_slide(output);
	output->box = box;
	struct sw_workspace *workspace;
	wl_list_for_each(workspace, &output->server->workspaces, link) {
		if (workspace->output == output) {
			sw_workspace_arrange(workspace);
		}
	}
}

static void output_destroy(struct wl_listener *listener, void *data) {
	struct sw_output *output = wl_container_of(listener, output, destroy);

	wl_list_remove(&output->layout_change.link);
	wl_list_remove(&output->frame.link);
	wl_list_remove(&output->request_state.link);
	wl_list_remove(&output->destroy.link);
	wl_list_remove(&output->link);
	output->wlr_output->data = NULL;

	struct sw_server *server = output->server;
	if (sw_output_is_focused(output)) {
		server->focused_output = wl_list_empty(&server->outputs) ? NULL :
			wl_container_of(server->outputs.next, output, link);
	}
	sw_workspace_migrate(server, output, server->focused_output);
	free(output);
}

void sw_output_create(struct sw_server *server, struct wlr_output *wlr_output) {
	/* The backend creates the output. We need to give it our allocator
	 * and renderer before the first commit. */
	wlr_output_init_render(wlr_output, server->allocator, server->renderer);

	/* Sunward enables each output as it connects. */
	struct wlr_output_state state;
	wlr_output_state_init(&state);
	wlr_output_state_set_enabled(&state, true);

	/* Some backends don't have modes. With DRM/KMS we need to set a mode
	 * before we can use the output. We use the monitor's preferred
	 * combination of width, height and refresh rate. */
	struct wlr_output_mode *mode = wlr_output_preferred_mode(wlr_output);
	if (mode != NULL) {
		wlr_output_state_set_mode(&state, mode);
	}

	/* Commit the mode and enabled state atomically. */
	wlr_output_commit_state(wlr_output, &state);
	wlr_output_state_finish(&state);

	struct sw_output *output = calloc(1, sizeof(*output));
	output->wlr_output = wlr_output;
	wlr_output->data = output;
	output->server = server;
	wl_list_init(&output->history);

	output->frame.notify = output_frame;
	wl_signal_add(&wlr_output->events.frame, &output->frame);

	output->request_state.notify = output_request_state;
	wl_signal_add(&wlr_output->events.request_state, &output->request_state);

	output->destroy.notify = output_destroy;
	wl_signal_add(&wlr_output->events.destroy, &output->destroy);

	wl_list_insert(server->outputs.prev, &output->link);
	if (!server->focused_output) {
		server->focused_output = output;
	}

	/* We let wlroots arrange outputs from left to right in the order
	 * they appear.
	 *
	 * Adding an output to the layout also exposes a wl_output global.
	 * Clients can use it to learn the output's physical size, scale
	 * factor and manufacturer.
	 */
	output->layout_change.notify = output_layout_change;
	wl_signal_add(&server->output_layout->events.change, &output->layout_change);
	struct wlr_output_layout_output *l_output = wlr_output_layout_add_auto(server->output_layout,
		wlr_output);
	struct wlr_scene_output *scene_output = wlr_scene_output_create(server->scene, wlr_output);
	wlr_scene_output_layout_add_output(server->scene_layout, l_output, scene_output);
	if (!wl_list_empty(&server->parked)) {
		sw_workspace_migrate(server, NULL, output);
	}
}
