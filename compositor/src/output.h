// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_OUTPUT_H
#define SUNROOM_COMPOSITOR_OUTPUT_H

struct sr_server;
struct wlr_output;

void sr_output_create(struct sr_server *server, struct wlr_output *wlr_output);

#endif
