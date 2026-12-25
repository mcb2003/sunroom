// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_KEYBOARD_H
#define SUNWARD_KEYBOARD_H

struct sw_server;
struct wlr_input_device;

void sw_keyboard_create(struct sw_server *server, struct wlr_input_device *device);

#endif
