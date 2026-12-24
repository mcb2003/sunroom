// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNROOM_COMPOSITOR_SLIDE_H
#define SUNROOM_COMPOSITOR_SLIDE_H

#include <stdbool.h>

/* Distances are measured in output widths, velocity in widths per second. */
struct sr_slide {
	double position;
	double velocity;
	int target;
	bool moving;
};

void sr_slide_step(struct sr_slide *slide, int active, int count, int direction);
void sr_slide_advance(struct sr_slide *slide, double seconds);

#endif
