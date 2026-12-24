// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michael Connor Buchan <mikey@blindcomputing.org>

#undef NDEBUG
#include <assert.h>
#include <math.h>

#include "slide.h"

static void check_timing(int hz) {
	struct sr_slide slide = {0};
	sr_slide_step(&slide, 0, 2, 1);
	int frames = 0;
	while (slide.moving) {
		double before = slide.position;
		sr_slide_advance(&slide, 1.0 / hz);
		assert(slide.position >= before && slide.position <= 1);
		frames++;
		assert(frames <= ceil(hz * 0.25));
	}
	assert(frames >= hz * 0.20);
	assert(slide.position == 1 && slide.velocity == 0);
}

int main(void) {
	check_timing(30);
	check_timing(60);
	check_timing(144);

	struct sr_slide slide = {0};
	sr_slide_step(&slide, 0, 4, -1);
	assert(!slide.moving);
	for (int i = 0; i < 5; i++) {
		sr_slide_step(&slide, 0, 4, 1);
	}
	assert(slide.target == 3);

	/* Frame subdivision must not change the trajectory. */
	struct sr_slide other = slide;
	sr_slide_advance(&slide, 0.025);
	sr_slide_advance(&other, 0.010);
	sr_slide_advance(&other, 0.015);
	assert(fabs(slide.position - other.position) < 1e-9);
	assert(fabs(slide.velocity - other.velocity) < 1e-9);

	/* Reverse while still between the first two workspaces. */
	assert(slide.position > 0 && slide.position < 1);
	double before = slide.position;
	sr_slide_step(&slide, 1, 4, -1);
	assert(slide.target == 0 && slide.position == before);
	sr_slide_advance(&slide, 0.5);
	assert(!slide.moving && slide.position == 0);
	return 0;
}
