#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "core/input.h"
#include "game/level.h"

struct player {
	vec3 pos;    /* feet */
	vec3 vel;
	float radius;
	float height;
	bool grounded;
	float coyote;
	float jump_buffer;
	float jump_sustain;
	bool jumping;
	bool jump_cut; /* jump was started with Space held, so release can shorten it */
	bool sprinting;
	bool sprint_exhausted; /* stamina hit zero, wait for regen before sprinting again */
	bool is_sliding;
	vec3 slide_normal;
	float stamina;
};

void player_init(struct player *p, vec3 pos);
void player_update(struct player *p, const struct level *lvl,
		   const struct input *in, bool jump, float cam_yaw, float dt);

#endif
