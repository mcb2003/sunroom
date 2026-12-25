// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "keyboard.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <wayland-server-core.h>
#include <wayland-server-protocol.h>
#include <wlr/backend/session.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/log.h>
#include <xkbcommon/xkbcommon.h>

#include "seat.h"
#include "server.h"
#include "workspace.h"

struct sr_keyboard {
	struct wl_list link;
	struct sr_server *server;
	struct wlr_keyboard *wlr_keyboard;
	uint32_t handled[WLR_KEYBOARD_KEYS_CAP];
	size_t num_handled;

	struct wl_listener modifiers;
	struct wl_listener key;
	struct wl_listener destroy;
};

static void keyboard_handle_modifiers(
		struct wl_listener *listener, void *data) {
	struct sr_keyboard *keyboard =
		wl_container_of(listener, keyboard, modifiers);
	/* Wayland clients see one logical keyboard per seat. We put all
	 * keyboards on the same seat and tell wlroots which one generated
	 * each event so it can use the right keymap and modifier state. */
	wlr_seat_set_keyboard(keyboard->server->seat, keyboard->wlr_keyboard);
	wlr_seat_keyboard_notify_modifiers(keyboard->server->seat,
		&keyboard->wlr_keyboard->modifiers);
}

static bool handle_keybinding(struct sr_server *server, uint32_t modifiers,
		xkb_keysym_t sym) {
	/* XKB maps Ctrl+Alt+F1 through F12 to VT switches. Nested and
	 * headless backends have no session, so pass these keys through. */
	if (server->session && sym >= XKB_KEY_XF86Switch_VT_1 &&
			sym <= XKB_KEY_XF86Switch_VT_12) {
		unsigned vt = sym - XKB_KEY_XF86Switch_VT_1 + 1;
		if (!wlr_session_change_vt(server->session, vt)) {
			wlr_log(WLR_ERROR, "Failed to switch to VT %u", vt);
		}
		return true;
	}
	if (modifiers & WLR_MODIFIER_LOGO) {
		switch (sym) {
		case XKB_KEY_q:
		case XKB_KEY_Q:
			sr_workspace_close(server->focused_output);
			return true;
		case XKB_KEY_Left:
			sr_workspace_step(server->focused_output, -1);
			return true;
		case XKB_KEY_Right:
			sr_workspace_step(server->focused_output, 1);
			return true;
		}
	}
	if (modifiers & WLR_MODIFIER_ALT) {
		switch (sym) {
		case XKB_KEY_Escape:
			wl_display_terminate(server->wl_display);
			return true;
		case XKB_KEY_F4:
			sr_workspace_close_focused(server->focused_output);
			return true;
		case XKB_KEY_Tab:
			sr_workspace_previous(server->focused_output);
			return true;
		}
	}
	return false;
}

static void keyboard_handle_key(
		struct wl_listener *listener, void *data) {
	struct sr_keyboard *keyboard =
		wl_container_of(listener, keyboard, key);
	struct sr_server *server = keyboard->server;
	struct wlr_keyboard_key_event *event = data;
	struct wlr_seat *seat = server->seat;

	/* Consume the matching release even if the modifier is released first. */
	uint32_t keycode = event->keycode + 8;
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		for (size_t i = 0; i < keyboard->num_handled; i++) {
			if (keyboard->handled[i] == keycode) {
				keyboard->handled[i] = keyboard->handled[--keyboard->num_handled];
				return;
			}
		}
	} else {
		const xkb_keysym_t *syms;
		int nsyms = xkb_state_key_get_syms(keyboard->wlr_keyboard->xkb_state,
			keycode, &syms);
		uint32_t modifiers = wlr_keyboard_get_modifiers(keyboard->wlr_keyboard);
		for (int i = 0; i < nsyms; i++) {
			if (handle_keybinding(server, modifiers, syms[i])) {
				if (keyboard->num_handled < WLR_KEYBOARD_KEYS_CAP) {
					keyboard->handled[keyboard->num_handled++] = keycode;
				}
				return;
			}
		}
	}

	wlr_seat_set_keyboard(seat, keyboard->wlr_keyboard);
	wlr_seat_keyboard_notify_key(seat, event->time_msec, event->keycode, event->state);
}

static void keyboard_handle_destroy(struct wl_listener *listener, void *data) {
	struct sr_keyboard *keyboard =
		wl_container_of(listener, keyboard, destroy);
	struct sr_server *server = keyboard->server;
	wl_list_remove(&keyboard->modifiers.link);
	wl_list_remove(&keyboard->key.link);
	wl_list_remove(&keyboard->destroy.link);
	wl_list_remove(&keyboard->link);
	if (wlr_seat_get_keyboard(server->seat) == keyboard->wlr_keyboard &&
			sr_server_has_keyboards(server)) {
		struct sr_keyboard *next = wl_container_of(server->keyboards.next, next, link);
		wlr_seat_set_keyboard(server->seat, next->wlr_keyboard);
	}
	sr_seat_update_capabilities(server);
	free(keyboard);
}

void sr_keyboard_create(struct sr_server *server,
		struct wlr_input_device *device) {
	struct wlr_keyboard *wlr_keyboard = wlr_keyboard_from_input_device(device);

	struct sr_keyboard *keyboard = calloc(1, sizeof(*keyboard));
	keyboard->server = server;
	keyboard->wlr_keyboard = wlr_keyboard;

	/* We need to prepare an XKB keymap and assign it to the keyboard. This
	 * assumes the defaults (e.g. layout = "us"). */
	struct xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	struct xkb_keymap *keymap = xkb_keymap_new_from_names(context, NULL,
		XKB_KEYMAP_COMPILE_NO_FLAGS);

	wlr_keyboard_set_keymap(wlr_keyboard, keymap);
	xkb_keymap_unref(keymap);
	xkb_context_unref(context);
	wlr_keyboard_set_repeat_info(wlr_keyboard, 25, 600);

	keyboard->modifiers.notify = keyboard_handle_modifiers;
	wl_signal_add(&wlr_keyboard->events.modifiers, &keyboard->modifiers);
	keyboard->key.notify = keyboard_handle_key;
	wl_signal_add(&wlr_keyboard->events.key, &keyboard->key);
	keyboard->destroy.notify = keyboard_handle_destroy;
	wl_signal_add(&device->events.destroy, &keyboard->destroy);

	wlr_seat_set_keyboard(server->seat, keyboard->wlr_keyboard);
	wl_list_insert(&server->keyboards, &keyboard->link);
}
