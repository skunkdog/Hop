#ifndef COMBAT_H
#define COMBAT_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "config.h"

struct input;
struct level;
struct player;

enum combat_hit_result {
	COMBAT_HIT_NONE = 0,
	COMBAT_HIT_LANDED,
	COMBAT_HIT_SHIELD,
	COMBAT_HIT_POWERSHIELD,
	COMBAT_HIT_SHIELDBREAK
};

enum dodge_kind {
	DODGE_NONE = 0,
	DODGE_ROLL,
	DODGE_SPOT,
	DODGE_AIR
};

enum grab_throw_dir {
	GRAB_THROW_NONE = 0,
	GRAB_THROW_FORWARD,
	GRAB_THROW_BACK,
	GRAB_THROW_UP,
	GRAB_THROW_DOWN
};

/*
 * Melee-style combat state for one fighter. The struct owns only timing and
 * defensive state; movement still goes through player_update so the player and
 * bots obey identical physics.
 */
struct combat_state {
	/* hitlag / launch */
	float hitlag;
	float hitstun;
	float launch_h;
	float launch_v;
	vec3 launch_dir;
	bool launch_pending;
	float di_x;
	float di_z;

	/* shield */
	bool shielding;
	bool shield_broken;
	vec3 shield_fwd;
	float shield_health;
	float shield_stun;
	float shield_regen_delay;
	float powershield_timer;
	float shield_flash;
	float shield_drop_lag;
	float break_timer;

	/* dodges */
	enum dodge_kind dodge;
	float dodge_timer;
	float dodge_intangible;
	float dodge_cooldown;
	float wavedash_timer;
	bool air_dodge_used;
	vec3 dodge_dir;

	/* tech */
	float tech_buffer;
	float tech_intangible;
	float tech_lockout;
	bool tech_grounded;
	bool tech_wall;

	/* grab / throw */
	float grab_startup;
	float grab_recovery;
	float grab_hold;
	float grab_cooldown;
	float grab_immunity;
	float grab_throw_anim;
	bool grabbed;

	/* landing / L-cancel */
	bool airborne_attack;
	float l_cancel_buffer;
	float landing_lag;
	float l_cancel_flash_timer;

	/* ledge */
	float ledge_intangible;
	bool was_hanging;

	/* damage staling */
	float stale[COMBAT_STALE_SLOTS];
	int stale_idx;

	/* respawn */
	float respawn_invuln;

	/* misc */
	bool was_grounded;
	float time;
};

void combat_reset(struct combat_state *c);

/* Applies damage/knockback through the Melee formula. `dir` is the horizontal
 * launch direction (unit-ish), `upward` biases the launch angle. Percent is
 * stored through `damage_pct`. */
enum combat_hit_result combat_apply_hit(struct combat_state *c, struct player *body,
					float *damage_pct, float weight,
					vec3 dir, float upward, float damage,
					float bkb, float kbg, int move_id);

/* Call before player_update. Returns true when movement should be frozen
 * (hitlag). Shield/dodge/hitstun state is applied to body->control_locked. */
bool combat_pre_update(struct combat_state *c, struct player *body,
		       const struct input *in, float cam_yaw, float dt);

/* Call after player_update. Handles landing techs, wavedash conversion,
 * L-cancel landing lag and ledge invincibility. */
void combat_post_update(struct combat_state *c, struct player *body,
			const struct level *lvl, float dt);

bool combat_can_act(const struct combat_state *c);
bool combat_is_intangible(const struct combat_state *c);
bool combat_in_hitlag(const struct combat_state *c);

void combat_note_air_attack(struct combat_state *c);
float combat_stale_damage_mult(const struct combat_state *c, int move_id);
float combat_shield_ratio(const struct combat_state *c);

#endif
