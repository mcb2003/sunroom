// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_POINTER_H
#define SUNWARD_POINTER_H

#include <stdbool.h>

struct sw_server;
struct wlr_input_device;

void sw_pointer_create(struct sw_server *server, struct wlr_input_device *device);
bool sw_pointer_buttons_held(struct sw_server *server);

#endif
