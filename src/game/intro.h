#ifndef INTRO_H
#define INTRO_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "gfx/camera.h"

struct level;

enum intro_phase {
	INTRO_LETTER = 0,
	INTRO_TOUR,
	INTRO_TITLE
};

struct intro {
	enum intro_phase phase;
	float time;       /* seconds spent in the current phase */
	float total_time; /* seconds since intro started */
};

void intro_init(struct intro *in);
void intro_tick(struct intro *in, float dt);
/* Advance the intro one stage (letter -> tour -> title). Returns true when the
 * intro should finish and hand control to the main menu. */
bool intro_skip(struct intro *in);

void intro_scene_bounds(const struct level *lvl, vec3 center, float *radius);
void intro_camera(const struct intro *in, vec3 center, float radius, float aspect,
		  struct camera *cam);
void intro_logo_motion(float t, float *scale, float *offset_y);

#endif
