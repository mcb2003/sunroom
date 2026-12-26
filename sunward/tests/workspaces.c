// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#define _GNU_SOURCE
#undef NDEBUG
#include <assert.h>
#include <linux/input-event-codes.h>
#include <poll.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wlr/backend.h>
#include <wlr/interfaces/wlr_keyboard.h>

#include "output.h"
#include "seat.h"
#include "server.h"
#include "workspace.h"
#include "xdg-shell-client.h"

struct fixture {
	struct sw_server server;
	struct wlr_keyboard keyboard;
	struct wl_display *client;
	struct wl_compositor *compositor;
	struct wl_shm *shm;
	struct xdg_wm_base *shell;
};

struct window {
	struct wl_surface *surface;
	struct xdg_surface *xdg;
	struct xdg_toplevel *toplevel;
	struct wl_buffer *buffer;
	int width, height;
	bool configured, maximized, active;
	unsigned close_requests;
};

static void sync_done(void *data, struct wl_callback *callback, uint32_t serial) {
	bool *done = data;
	*done = true;
	wl_callback_destroy(callback);
}

static void roundtrip(struct fixture *fixture) {
	static const struct wl_callback_listener listener = { .done = sync_done };
	bool done = false;
	struct wl_callback *callback = wl_display_sync(fixture->client);
	wl_callback_add_listener(callback, &listener, &done);
	struct wl_event_loop *loop = wl_display_get_event_loop(fixture->server.wl_display);
	/* Drive both ends of the real Wayland connection on one thread. */
	for (unsigned attempt = 0; !done && attempt < 100; ++attempt) {
		assert(wl_display_flush(fixture->client) >= 0);
		assert(wl_event_loop_dispatch(loop, 0) == 0);
		wl_display_flush_clients(fixture->server.wl_display);
		struct pollfd fd = { .fd = wl_display_get_fd(fixture->client), .events = POLLIN };
		if (poll(&fd, 1, 0) > 0) {
			assert(wl_display_dispatch(fixture->client) >= 0);
		}
	}
	assert(done);
}

static void registry_global(void *data, struct wl_registry *registry, uint32_t name,
		const char *interface, uint32_t version) {
	struct fixture *fixture = data;
	if (strcmp(interface, wl_compositor_interface.name) == 0) {
		fixture->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 1);
	} else if (strcmp(interface, wl_shm_interface.name) == 0) {
		fixture->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
	} else if (strcmp(interface, xdg_wm_base_interface.name) == 0) {
		fixture->shell = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
	}
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name) {}

static void shell_ping(void *data, struct xdg_wm_base *shell, uint32_t serial) {
	xdg_wm_base_pong(shell, serial);
}

static struct wl_registry *connect_client(struct fixture *fixture) {
	static const struct wl_registry_listener registry_listener = {
		.global = registry_global, .global_remove = registry_global_remove,
	};
	static const struct xdg_wm_base_listener shell_listener = { .ping = shell_ping };
	int sockets[2];
	assert(socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) == 0);
	assert(wl_client_create(fixture->server.wl_display, sockets[0]));
	fixture->client = wl_display_connect_to_fd(sockets[1]);
	assert(fixture->client);
	struct wl_registry *registry = wl_display_get_registry(fixture->client);
	wl_registry_add_listener(registry, &registry_listener, fixture);
	roundtrip(fixture);
	assert(fixture->compositor && fixture->shm && fixture->shell);
	xdg_wm_base_add_listener(fixture->shell, &shell_listener, NULL);
	return registry;
}

static void surface_configure(void *data, struct xdg_surface *xdg, uint32_t serial) {
	struct window *window = data;
	window->configured = true;
	xdg_surface_ack_configure(xdg, serial);
}

static void toplevel_configure(void *data, struct xdg_toplevel *toplevel,
		int32_t width, int32_t height, struct wl_array *states) {
	struct window *window = data;
	window->width = width;
	window->height = height;
	window->maximized = false;
	window->active = false;
	uint32_t *state;
	wl_array_for_each(state, states) {
		window->maximized |= *state == XDG_TOPLEVEL_STATE_MAXIMIZED;
		window->active |= *state == XDG_TOPLEVEL_STATE_ACTIVATED;
	}
}

static void toplevel_close(void *data, struct xdg_toplevel *toplevel) {
	struct window *window = data;
	window->close_requests++;
}

static void create_window(struct fixture *fixture, struct window *window,
		const struct window *parent) {
	static const struct xdg_surface_listener surface_listener = { .configure = surface_configure };
	static const struct xdg_toplevel_listener toplevel_listener = {
		.configure = toplevel_configure, .close = toplevel_close,
	};
	window->surface = wl_compositor_create_surface(fixture->compositor);
	window->xdg = xdg_wm_base_get_xdg_surface(fixture->shell, window->surface);
	xdg_surface_add_listener(window->xdg, &surface_listener, window);
	window->toplevel = xdg_surface_get_toplevel(window->xdg);
	xdg_toplevel_add_listener(window->toplevel, &toplevel_listener, window);
	if (parent) {
		xdg_toplevel_set_parent(window->toplevel, parent->toplevel);
	}
	wl_surface_commit(window->surface);
	roundtrip(fixture);
	assert(window->configured);
}

static void map_window(struct fixture *fixture, struct window *window) {
	int width = window->width ? window->width : 160;
	int height = window->height ? window->height : 100;
	int stride = width * 4;
	int size = stride * height;
	int fd = memfd_create("sunward-test-buffer", MFD_CLOEXEC);
	assert(fd >= 0 && ftruncate(fd, size) == 0);
	struct wl_shm_pool *pool = wl_shm_create_pool(fixture->shm, fd, size);
	window->buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_XRGB8888);
	wl_shm_pool_destroy(pool);
	close(fd);
	wl_surface_attach(window->surface, window->buffer, 0, 0);
	wl_surface_damage(window->surface, 0, 0, width, height);
	wl_surface_commit(window->surface);
	roundtrip(fixture);
}

static void destroy_window(struct fixture *fixture, struct window *window) {
	xdg_toplevel_destroy(window->toplevel);
	xdg_surface_destroy(window->xdg);
	wl_surface_destroy(window->surface);
	if (window->buffer) {
		wl_buffer_destroy(window->buffer);
	}
	roundtrip(fixture);
}

static void send_key(struct fixture *fixture, uint32_t key, bool pressed) {
	struct wlr_keyboard_key_event event = {
		.keycode = key,
		.update_state = true,
		.state = pressed ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED,
	};
	wlr_keyboard_notify_key(&fixture->keyboard, &event);
}

static void shortcut(struct fixture *fixture, uint32_t modifier, uint32_t key) {
	send_key(fixture, modifier, true);
	send_key(fixture, key, true);
	send_key(fixture, key, false);
	send_key(fixture, modifier, false);
}

static void settle_slide(struct fixture *fixture) {
	struct sw_output *output = fixture->server.focused_output;
	/* Advance the compositor's frame handler with a controlled clock. */
	for (unsigned frame = 0; output->slide.moving && frame < 120; ++frame) {
		struct timespec now = output->last_frame;
		now.tv_nsec += 16000000;
		if (now.tv_nsec >= 1000000000) {
			now.tv_sec++;
			now.tv_nsec -= 1000000000;
		}
		sw_workspace_frame(output, &now);
	}
	assert(!output->slide.moving);
	roundtrip(fixture);
}

static void check_lifecycle(struct fixture *fixture) {
	struct window first = {0}, second = {0}, pending = {0};
	create_window(fixture, &first, NULL);
	const struct wlr_box *output = &fixture->server.focused_output->box;
	assert(first.maximized && first.width == output->width && first.height == output->height);
	map_window(fixture, &first);
	assert(first.active);
	create_window(fixture, &pending, NULL);
	assert(pending.maximized && !pending.active && first.active);
	assert(wl_list_length(&fixture->server.workspaces) == 1);
	destroy_window(fixture, &pending);

	create_window(fixture, &second, NULL);
	map_window(fixture, &second);
	assert(second.active && !first.active);
	shortcut(fixture, KEY_LEFTALT, KEY_F4);
	roundtrip(fixture);
	assert(second.close_requests == 1 && first.close_requests == 0);
	destroy_window(fixture, &second);
	assert(first.active);
	destroy_window(fixture, &first);
	assert(wl_list_empty(&fixture->server.workspaces));
}

static void check_dialogs(struct fixture *fixture) {
	struct window parent = {0}, other = {0}, dialog = {0}, second_dialog = {0};
	create_window(fixture, &parent, NULL);
	map_window(fixture, &parent);
	create_window(fixture, &other, NULL);
	map_window(fixture, &other);
	create_window(fixture, &dialog, &parent);
	assert(!dialog.maximized && dialog.width == 0 && dialog.height == 0);
	map_window(fixture, &dialog);
	assert(other.active && !dialog.active && !parent.active);

	shortcut(fixture, KEY_LEFTMETA, KEY_LEFT);
	settle_slide(fixture);
	assert(dialog.active && !other.active && !parent.active);
	shortcut(fixture, KEY_LEFTALT, KEY_F4);
	roundtrip(fixture);
	assert(dialog.close_requests == 1 && parent.close_requests == 0 && other.close_requests == 0);
	destroy_window(fixture, &dialog);
	assert(parent.active);

	create_window(fixture, &second_dialog, &parent);
	map_window(fixture, &second_dialog);
	assert(second_dialog.active);
	shortcut(fixture, KEY_LEFTMETA, KEY_Q);
	roundtrip(fixture);
	assert(parent.close_requests == 1 && second_dialog.close_requests == 1 && other.close_requests == 0);
	destroy_window(fixture, &parent);
	assert(second_dialog.active && !other.active);
	destroy_window(fixture, &second_dialog);
	assert(other.active);
	destroy_window(fixture, &other);
}

static void check_history(struct fixture *fixture) {
	struct window first = {0}, second = {0}, third = {0};
	create_window(fixture, &first, NULL);
	map_window(fixture, &first);
	create_window(fixture, &second, NULL);
	map_window(fixture, &second);
	create_window(fixture, &third, NULL);
	map_window(fixture, &third);
	assert(third.active);

	shortcut(fixture, KEY_LEFTMETA, KEY_LEFT);
	settle_slide(fixture);
	assert(second.active && !third.active);
	shortcut(fixture, KEY_LEFTMETA, KEY_RIGHT);
	settle_slide(fixture);
	assert(third.active && !second.active);

	/* Pass through the middle without settling there. */
	shortcut(fixture, KEY_LEFTMETA, KEY_LEFT);
	shortcut(fixture, KEY_LEFTMETA, KEY_LEFT);
	settle_slide(fixture);
	assert(first.active && !second.active && !third.active);
	destroy_window(fixture, &first);
	assert(third.active && !second.active);
	destroy_window(fixture, &third);
	assert(second.active);
	destroy_window(fixture, &second);
}

int main(int argc, char **argv) {
	assert(argc == 2);
	struct fixture fixture = {0};
	assert(sw_server_init(&fixture.server));
	assert(wlr_backend_start(fixture.server.backend));
	assert(fixture.server.focused_output);
	static const struct wlr_keyboard_impl keyboard_impl = { .name = "test" };
	wlr_keyboard_init(&fixture.keyboard, &keyboard_impl, "test");
	sw_seat_add_input(&fixture.server, &fixture.keyboard.base);
	struct wl_registry *registry = connect_client(&fixture);

	if (strcmp(argv[1], "lifecycle") == 0) {
		check_lifecycle(&fixture);
	} else if (strcmp(argv[1], "dialogs") == 0) {
		check_dialogs(&fixture);
	} else {
		assert(strcmp(argv[1], "history") == 0);
		check_history(&fixture);
	}

	xdg_wm_base_destroy(fixture.shell);
	wl_shm_destroy(fixture.shm);
	wl_compositor_destroy(fixture.compositor);
	wl_registry_destroy(registry);
	wl_display_disconnect(fixture.client);
	wlr_keyboard_finish(&fixture.keyboard);
	sw_server_finish(&fixture.server);
	return 0;
}
