// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_SEAT_H
#define SUNWARD_SEAT_H

struct sw_server;
struct wlr_input_device;

void sw_seat_init(struct sw_server *server);
void sw_seat_add_input(struct sw_server *server, struct wlr_input_device *device);
void sw_seat_update_capabilities(struct sw_server *server);
void sw_seat_finish(struct sw_server *server);

#endif
