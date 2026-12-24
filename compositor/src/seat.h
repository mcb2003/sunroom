// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_SEAT_H
#define SUNROOM_COMPOSITOR_SEAT_H

struct sr_server;

void sr_seat_init(struct sr_server *server);
void sr_seat_finish(struct sr_server *server);

#endif
