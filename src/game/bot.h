#ifndef BOT_H
#define BOT_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "core/input.h"
#include "core/rng.h"
#include "game/combat.h"
#include "game/moves.h"

struct level;
struct actor;

enum bot_archetype {
	BOT_ARCH_RUSHDOWN = 0,
	BOT_ARCH_ZONER,
	BOT_ARCH_DEFENSIVE,
	BOT_ARCH_UNPREDICTABLE,
	BOT_ARCH_COUNT
};

enum bot_plan {
	BOT_PLAN_APPROACH = 0,
	BOT_PLAN_SPACE,
	BOT_PLAN_PRESSURE,
	BOT_PLAN_FINISH,
	BOT_PLAN_RETREAT,
	BOT_PLAN_PUNISH,
	BOT_PLAN_EVADE,
	BOT_PLAN_SEARCH,
	BOT_PLAN_LEDGE_RECOVER
};

struct bot_traits {
	enum bot_archetype archetype;
	float preferred_range;
	float aggression;
	float patience;
	float jumpiness;
	float ledge_affinity;
	float edge_risk;
	float reaction_speed;
	float mechanical_consistency;
};

struct bot_cmd {
	float move_fwd;
	float move_side;
	bool jump_pressed;
	bool jump_held;
	bool normal_pressed;
	bool strong_pressed;
	bool special_pressed;
	bool recovery_pressed;
	bool shield_pressed;
	bool shield_held;
	bool grab_pressed;
	enum grab_throw_dir throw_dir;
	bool drop_ledge;
	float look_yaw;
	float look_pitch;
};

struct bot_brain {
	bool initialized;
	struct rng rng;
	struct bot_traits traits;

	/* perception / memory */
	bool sees_target;
	float seen_timer;
	float confidence;
	vec3 last_seen_pos;
	vec3 last_seen_vel;
	vec3 obs_pos;
	vec3 obs_vel;
	float obs_dist;
	float obs_target_pct;
	float obs_self_pct;
	bool target_near_edge;
	bool self_near_edge;
	float self_edge_dist;
	float target_edge_dist;

	/* reaction */
	float react_timer;
	bool reacted_jump;
	bool reacted_attack;
	bool reacted_edge_danger;
	float last_target_y;
	float last_target_dy;

	/* aim */
	float aim_yaw;
	float aim_pitch;
	vec3 aim_noise;
	float aim_noise_timer;

	/* plan */
	enum bot_plan plan;
	float think_timer;
	float plan_timer;
	float commit_timer;
	float strafe_dir;
	float strafe_timer;
	float hesitate_timer;

	/* composure */
	float composure;
	float stress;
	float last_damage_pct;

	/* movement memory */
	vec3 last_pos;
	float stuck_timer;

	/* action latches */
	float decision_hold_timer;
	float shield_timer;
	float shield_cooldown;
	float tech_delay_timer;
	float grab_cooldown;
	float throw_timer;
	float recovery_cooldown;
	bool tech_planned;
	bool tech_latch;
	bool lcancel_latch;
	bool holding_latch;
	bool prev_hitstun;
};

void bot_brain_reset(struct bot_brain *b, unsigned int seed, int ai_level);
void bot_brain_update(struct bot_brain *b, const struct actor *self, const struct actor *target,
		      const struct level *level, float dt, int ai_level, int bot_index);
void bot_brain_build_cmd(struct bot_brain *b, const struct actor *self, const struct actor *target,
			 const struct level *level, float dt, int ai_level, struct bot_cmd *out);
void bot_cmd_to_input(const struct bot_cmd *cmd, struct input *in);
void bot_cmd_to_intent(const struct bot_cmd *cmd, struct action_intent *intent);
bool bot_ground_ahead_check(const struct level *level, const struct actor *bot, vec3 dir, float dist);
float bot_skill01(int ai_level);
const char *bot_archetype_name(enum bot_archetype a);

#endif
