// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_POINTER_H
#define SUNROOM_COMPOSITOR_POINTER_H

#include <stdbool.h>

struct sr_server;
struct wlr_input_device;

void sr_pointer_create(struct sr_server *server, struct wlr_input_device *device);
bool sr_pointer_buttons_held(struct sr_server *server);

#endif
