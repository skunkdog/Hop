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
	bool is_sliding;
	vec3 slide_normal;

	/* Ledge hang/climb */
	bool ledge_hanging;
	bool ledge_climbing;
	float ledge_time;
	float ledge_cooldown;
	vec3 ledge_normal; /* points away from wall, toward open space */
	float ledge_top_y;
	vec3 ledge_climb_start;
	vec3 ledge_climb_target;

	float speed_mult;
	float gravity_mult;
	float jump_mult;

	/* Combat control lock (hitstun/hitlag/shield/dodge/landing lag). */
	bool control_locked;
	bool hit_wall_this_frame;
	vec3 wall_normal;
};

void player_init(struct player *p, vec3 pos);
void player_update(struct player *p, const struct level *lvl,
		   const struct input *in, bool jump, float cam_yaw, float dt);
bool player_blocked_at(const struct player *p, const struct level *lvl, vec3 pos);

#endif
