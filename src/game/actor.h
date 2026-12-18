#ifndef ACTOR_H
#define ACTOR_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "game/player.h"

enum char_kind {
	CHAR_ACE = 0,
	CHAR_TANK,
	CHAR_VIPER,
	CHAR_COUNT
};

struct actor_profile {
	enum char_kind kind;
	const char *name;
	float kb_weight;
	float speed_mult;
	int flash_max;
	float flash_recharge;
	float laser_energy_max;
	float laser_drain;
	float laser_regen;
	float laser_dps;
	float punch_damage;
	float punch_knockback;
	float pulse_damage;
	float pulse_cooldown;
	float pulse_radius;
	vec3 tint; /* model tint */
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
	float damage_pct;
	float kb_weight;

	/* ability: flash */
	bool has_flash;
	int flash_charges;
	int flash_max_charges;
	float flash_recharge_timer;
	float flash_recharge_time;

	/* ability: laser */
	bool has_laser;
	bool laser_toggle_wants;
	float laser_tick_timer;
	float laser_energy;
	float laser_energy_max;
	float laser_drain_rate;
	float laser_regen_rate;
	float laser_dps;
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
	float punch_damage;
	float punch_knockback;

	/* ability: pulse / special */
	bool has_pulse;
	float pulse_charge;
	float pulse_cooldown;
	float pulse_cooldown_max;
	float pulse_damage;
	float pulse_radius;
	bool pulse_charging;

	/* generic attack state */
	float rmb_cooldown;
	float special_cooldown;
	float speed_boost_timer;
	float lunge_timer;
	vec3 lunge_dir;

	/* ace shockwave */
	float shockwave_cd;
	float shockwave_active;

	/* viper rock charges */
	int rock_charges;
	int rock_max_charges;
	float rock_recharge_timer;
	float rock_recharge_time;

	/* viper float */
	float float_timer;
	float float_cooldown;
	bool float_active;

	/* status */
	float slow_timer;
	float stun_timer;

	/* bot ai state */
	int ai_mode;
	float ai_think_timer;
	float ai_reaction_timer;
	float ai_strafe_dir;
	float ai_strafe_timer;
	float ai_jump_cd;
	float ai_dodge_cd;
	float ai_stuck_timer;
	float ai_commit_timer;
	float ai_want_jump;
	float ai_want_flash;
	float ai_want_primary;
	float ai_want_secondary;
	float ai_want_special;
	float ai_want_utility;
	vec3 ai_move_dir;
	vec3 ai_aim_point;
	vec3 ai_last_pos;
	float ai_los_timer;
	float ai_target_dist;
	float ai_target_dy;
	bool ai_has_los;
	/* humanization */
	float ai_confidence;
	float ai_seen_timer;
	vec3 ai_last_seen_pos;
	vec3 ai_last_seen_vel;
	vec3 ai_aim_offset;
	vec3 ai_aim_offset_target;
	float ai_next_aim_shift;
	float ai_hesitate_timer;
	float ai_personality; /* -1 cautious .. +1 aggressive */
	float ai_face_yaw;

	vec3 tint;
};

void actor_init(struct actor *a, enum char_kind kind, vec3 spawn, float facing);
void actor_reset_round(struct actor *a, vec3 spawn, float facing);
const char *actor_name(const struct actor *a);
const char *actor_kind_name(enum char_kind kind);
const struct actor_profile *actor_profile(enum char_kind kind);

#endif
