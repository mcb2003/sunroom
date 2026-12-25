// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#ifndef SUNWARD_SLIDE_H
#define SUNWARD_SLIDE_H

#include <stdbool.h>

/* Distances are measured in output widths, velocity in widths per second. */
struct sw_slide {
	double position;
	double velocity;
	int target;
	bool moving;
};

void sw_slide_step(struct sw_slide *slide, int active, int count, int direction);
void sw_slide_advance(struct sw_slide *slide, double seconds);

#endif
