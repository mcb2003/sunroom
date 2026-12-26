// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "server.h"

#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_alpha_modifier_v1.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_fixes.h>
#include <wlr/types/wlr_fractional_scale_v1.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_presentation_time.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_single_pixel_buffer_v1.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_viewporter.h>
#include <wlr/types/wlr_xdg_foreign_registry.h>
#include <wlr/types/wlr_xdg_foreign_v1.h>
#include <wlr/types/wlr_xdg_foreign_v2.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/util/log.h>

#include "output.h"
#include "popup.h"
#include "seat.h"
#include "toplevel.h"

extern char **environ;

static void run_startup_command(const char *command) {
	/* The startup command is our only child and its exit status doesn't
	 * control the session. Let Linux reap it automatically. */
	struct sigaction action = { .sa_handler = SIG_DFL, .sa_flags = SA_NOCLDWAIT };
	sigemptyset(&action.sa_mask);
	if (sigaction(SIGCHLD, &action, NULL) < 0) {
		wlr_log_errno(WLR_ERROR, "Failed to set up startup command reaping");
		return;
	}

	char *argv[] = { "/bin/sh", "-c", (char *)command, NULL };
	pid_t pid;
	int error = posix_spawn(&pid, argv[0], NULL, NULL, argv, environ);
	if (error != 0) {
		wlr_log(WLR_ERROR, "Failed to start /bin/sh: %s", strerror(error));
	}
}

static void server_new_output(struct wl_listener *listener, void *data) {
	struct sw_server *server = wl_container_of(listener, server, new_output);
	sw_output_create(server, data);
}

static void server_new_xdg_toplevel(struct wl_listener *listener, void *data) {
	struct sw_server *server = wl_container_of(listener, server, new_xdg_toplevel);
	sw_toplevel_create(server, data);
}

static void server_new_xdg_popup(struct wl_listener *listener, void *data) {
	sw_popup_create(data);
}

bool sw_server_init(struct sw_server *server) {
	/* The Wayland display is managed by libwayland. It handles accepting
	 * clients from the Unix socket, managing Wayland globals, and so on. */
	server->wl_display = wl_display_create();
	if (!server->wl_display) {
		return false;
	}
	/* The backend is a wlroots feature which abstracts the underlying input and
	 * output hardware. The autocreate option will choose the most suitable
	 * backend based on the current environment, such as opening an X11 window
	 * if an X11 server is running. */
	server->backend = wlr_backend_autocreate(wl_display_get_event_loop(server->wl_display),
		&server->session);
	if (server->backend == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_backend");
		goto fail;
	}

	/* wlroots can choose a renderer for us. The user can also select
	 * Pixman, GLES2 or Vulkan with the WLR_RENDERER environment variable. */
	server->renderer = wlr_renderer_autocreate(server->backend);
	if (server->renderer == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_renderer");
		goto fail;
	}

	/* Advertise the shared memory pixel formats the renderer supports. */
	wlr_renderer_init_wl_display(server->renderer, server->wl_display);

	/* The allocator bridges the renderer and the backend. It creates
	 * buffers the renderer can draw into and the backend can display. */
	server->allocator = wlr_allocator_autocreate(server->backend,
		server->renderer);
	if (server->allocator == NULL) {
		wlr_log(WLR_ERROR, "failed to create wlr_allocator");
		goto fail;
	}

	/* Clients create surfaces and subsurfaces through these globals.
	 * The seat handles clipboard selection requests. */
	wlr_compositor_create(server->wl_display, 6, server->renderer);
	wlr_subcompositor_create(server->wl_display);
	wlr_data_device_manager_create(server->wl_display);
	wlr_fixes_create(server->wl_display, 1);

	/* The scene graph applies surface state and sends scale and
	 * presentation feedback. */
	wlr_viewporter_create(server->wl_display);
	wlr_single_pixel_buffer_manager_v1_create(server->wl_display);
	wlr_alpha_modifier_v1_create(server->wl_display);
	wlr_fractional_scale_manager_v1_create(server->wl_display, 1);
	wlr_presentation_create(server->wl_display, server->backend, 2);

	/* Creates an output layout, a wlroots utility for working with an
	 * arrangement of screens in a physical layout. */
	server->output_layout = wlr_output_layout_create(server->wl_display);
	wlr_xdg_output_manager_v1_create(server->wl_display, server->output_layout);

	wl_list_init(&server->outputs);
	server->new_output.notify = server_new_output;
	wl_signal_add(&server->backend->events.new_output, &server->new_output);

	/* Create a scene graph. This is a wlroots abstraction that handles all
	 * rendering and damage tracking. All the compositor author needs to do
	 * is add things that should be rendered to the scene graph at the proper
	 * positions and then call wlr_scene_output_commit() to render a frame if
	 * necessary.
	 */
	server->scene = wlr_scene_create();
	server->scene_layout = wlr_scene_attach_output_layout(server->scene, server->output_layout);

	/* Set up xdg-shell version 3. The xdg-shell is a Wayland protocol which is
	 * used for application windows. For more detail on shells, refer to
	 * https://drewdevault.com/2018/07/29/Wayland-shells.html.
	 */
	wl_list_init(&server->workspaces);
	wl_list_init(&server->parked);
	server->xdg_shell = wlr_xdg_shell_create(server->wl_display, 3);
	server->new_xdg_toplevel.notify = server_new_xdg_toplevel;
	wl_signal_add(&server->xdg_shell->events.new_toplevel, &server->new_xdg_toplevel);
	server->new_xdg_popup.notify = server_new_xdg_popup;
	wl_signal_add(&server->xdg_shell->events.new_popup, &server->new_xdg_popup);

	/* Share parent handles across both versions of xdg-foreign. */
	struct wlr_xdg_foreign_registry *registry =
		wlr_xdg_foreign_registry_create(server->wl_display);
	if (registry) {
		wlr_xdg_foreign_v1_create(server->wl_display, registry);
		wlr_xdg_foreign_v2_create(server->wl_display, registry);
	}

	sw_seat_init(server);

	return true;

fail:
	if (server->renderer) {
		wlr_renderer_destroy(server->renderer);
	}
	if (server->backend) {
		wlr_backend_destroy(server->backend);
	}
	wl_display_destroy(server->wl_display);
	return false;
}

void sw_server_finish(struct sw_server *server) {
	/* Disconnect clients while their unmap and destroy callbacks can
	 * still use the scene and seat. */
	wl_display_destroy_clients(server->wl_display);

	wl_list_remove(&server->new_xdg_toplevel.link);
	wl_list_remove(&server->new_xdg_popup.link);
	wl_list_remove(&server->new_output.link);
	sw_seat_finish(server);

	wlr_scene_node_destroy(&server->scene->tree.node);
	wlr_allocator_destroy(server->allocator);
	wlr_renderer_destroy(server->renderer);
	wlr_backend_destroy(server->backend);
	wl_display_destroy(server->wl_display);
}

int sw_server_run(const char *startup_cmd) {
	struct sw_server server = {0};
	if (!sw_server_init(&server)) {
		return 1;
	}
	const char *socket = wl_display_add_socket_auto(server.wl_display);
	if (!socket) {
		sw_server_finish(&server);
		return 1;
	}

	/* Starting the backend enumerates outputs and input devices, so our
	 * listeners must already be in place. On DRM this also involves
	 * acquiring DRM master. */
	if (!wlr_backend_start(server.backend)) {
		sw_server_finish(&server);
		return 1;
	}

	/* The startup command inherits WAYLAND_DISPLAY so its clients connect
	 * to our socket even when Sunward is nested inside another compositor. */
	setenv("WAYLAND_DISPLAY", socket, true);
	if (startup_cmd) {
		run_startup_command(startup_cmd);
	}
	/* Run the Wayland event loop. This does not return until you exit the
	 * compositor. Starting the backend rigged up all of the necessary event
	 * loop configuration to listen to libinput events, DRM events, generate
	 * frame events at the refresh rate, and so on. */
	wlr_log(WLR_INFO, "Running Wayland compositor on WAYLAND_DISPLAY=%s",
			socket);
	wl_display_run(server.wl_display);

	sw_server_finish(&server);
	return 0;
}
