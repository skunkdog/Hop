#ifndef ACTOR_H
#define ACTOR_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "game/player.h"

enum char_kind {
	CHAR_KRISP = 0,
	CHAR_DUMMY
};

struct actor {
	enum char_kind kind;
	const char *name;
	struct player body;
	bool alive;
	float hit_flash;
	float anim_time;
	float facing;
	int ai_level; /* 1-5 for bots */

	/* ability: flash */
	bool has_flash;
	int flash_charges;
	float flash_recharge_timer;

	/* ability: laser */
	bool has_laser;
	bool laser_toggle_wants;
	float laser_tick_timer;
	float laser_energy;
	bool laser_locked;
	bool laser_beam_active;
	float laser_beam_timer;
	vec3 laser_beam_start;
	vec3 laser_beam_end;

	/* ability: punch */
	bool has_punch;
	float punch_cooldown;
	float punch_anim_timer;
	float punch_combo_timer;
	int punch_combo_step;
	vec3 punch_hit_pos;

	/* passive */
	bool has_robot_rescue;
	bool robot_rescue_used;
	float robot_rescue_timer;

	/* ability: pulse */
	bool has_pulse;
	float pulse_charge;
	float pulse_cooldown;
	bool pulse_charging;

	/* status */
	float slow_timer;
	float stun_timer;
};

void actor_init(struct actor *a, enum char_kind kind, vec3 spawn, float facing);
void actor_reset_round(struct actor *a, vec3 spawn, float facing);
const char *actor_name(const struct actor *a);

#endif
