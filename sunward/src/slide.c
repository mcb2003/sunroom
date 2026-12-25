// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#include "slide.h"

#include <math.h>

void sw_slide_step(struct sw_slide *slide, int active, int count, int direction) {
	if (!slide->moving) {
		slide->position = active;
		slide->target = active;
		slide->velocity = 0;
	}
	int next = slide->target + direction;
	if ((slide->target - slide->position) * direction < 0) {
		/* Reverse from what is on screen, discarding any further travel. */
		next = direction < 0 ? floor(slide->position) : ceil(slide->position);
	}
	if (next >= 0 && next < count) {
		slide->target = next;
		slide->moving = true;
	}
}

void sw_slide_advance(struct sw_slide *slide, double seconds) {
	/* Exact critically damped spring solution for this frame interval.
	 * One screen settles to within 0.2% in about 230 ms. */
	const double omega = 36;
	double offset = slide->position - slide->target;
	double rate = slide->velocity + omega * offset;
	double decay = exp(-omega * seconds);
	slide->position = slide->target + (offset + rate * seconds) * decay;
	slide->velocity = (slide->velocity - omega * rate * seconds) * decay;
	if (fabs(slide->position - slide->target) < 0.002 && fabs(slide->velocity) < 0.07) {
		slide->position = slide->target;
		slide->velocity = 0;
		slide->moving = false;
	}
}
