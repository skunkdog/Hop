#include "game/actor.h"

#include <string.h>

#include "config.h"

static const struct actor_profile PROFILES[CHAR_COUNT] = {
	{
		CHAR_ACE, ACE_NAME, ACE_HP, ACE_SPEED,
		ACE_FLASH_MAX, ACE_FLASH_RECHARGE,
		ACE_LASER_ENERGY, ACE_LASER_DRAIN, ACE_LASER_REGEN, ACE_LASER_DPS,
		ACE_PUNCH_DAMAGE, ACE_PUNCH_KB,
		ACE_PULSE_DAMAGE, ACE_PULSE_COOLDOWN, ACE_PULSE_RADIUS,
		{ 1.00f, 0.78f, 0.78f }
	},
	{
		CHAR_TANK, TANK_NAME, TANK_HP, TANK_SPEED,
		TANK_FLASH_MAX, TANK_FLASH_RECHARGE,
		TANK_LASER_ENERGY, TANK_LASER_DRAIN, TANK_LASER_REGEN, TANK_LASER_DPS,
		TANK_PUNCH_DAMAGE, TANK_PUNCH_KB,
		TANK_PULSE_DAMAGE, TANK_PULSE_COOLDOWN, TANK_PULSE_RADIUS,
		{ 0.72f, 0.95f, 0.72f }
	},
	{
		CHAR_VIPER, VIPER_NAME, VIPER_HP, VIPER_SPEED,
		VIPER_FLASH_MAX, VIPER_FLASH_RECHARGE,
		VIPER_LASER_ENERGY, VIPER_LASER_DRAIN, VIPER_LASER_REGEN, VIPER_LASER_DPS,
		VIPER_PUNCH_DAMAGE, VIPER_PUNCH_KB,
		VIPER_PULSE_DAMAGE, VIPER_PULSE_COOLDOWN, VIPER_PULSE_RADIUS,
		{ 0.88f, 0.72f, 1.00f }
	},
};

const struct actor_profile *actor_profile(enum char_kind kind)
{
	if ((int)kind < 0 || kind >= CHAR_COUNT)
		kind = CHAR_ACE;
	return &PROFILES[kind];
}

const char *actor_kind_name(enum char_kind kind)
{
	return actor_profile(kind)->name;
}

const char *actor_name(const struct actor *a)
{
	if (!a || !a->name)
		return "?";
	return a->name;
}

static void actor_defaults(struct actor *a, enum char_kind kind)
{
	const struct actor_profile *p = actor_profile(kind);

	memset(a, 0, sizeof(*a));
	a->kind = kind;
	a->name = p->name;
	a->alive = true;
	a->facing = 0.0f;

	a->has_flash = (kind != CHAR_VIPER);
	a->flash_charges = p->flash_max;
	a->flash_max_charges = p->flash_max;
	a->flash_recharge_timer = 0.0f;
	a->flash_recharge_time = p->flash_recharge;

	a->has_laser = true;
	a->laser_energy = p->laser_energy_max;
	a->laser_energy_max = p->laser_energy_max;
	a->laser_drain_rate = p->laser_drain;
	a->laser_regen_rate = p->laser_regen;
	a->laser_dps = p->laser_dps;

	a->has_punch = true;
	a->punch_damage = p->punch_damage;
	a->punch_knockback = p->punch_knockback;

	a->has_robot_rescue = true;

	a->has_pulse = true;
	a->pulse_charge = 0.0f;
	a->pulse_cooldown = 0.0f;
	a->pulse_cooldown_max = p->pulse_cooldown;
	a->pulse_damage = p->pulse_damage;
	a->pulse_radius = p->pulse_radius;
	a->pulse_charging = false;

	a->rmb_cooldown = 0.0f;
	a->special_cooldown = 0.0f;
	a->speed_boost_timer = 0.0f;
	a->lunge_timer = 0.0f;
	glm_vec3_zero(a->lunge_dir);

	a->rock_charges = VIPER_ROCK_MAX_CHARGES;
	a->rock_max_charges = VIPER_ROCK_MAX_CHARGES;
	a->rock_recharge_timer = 0.0f;
	a->rock_recharge_time = VIPER_ROCK_COOLDOWN;

	a->float_timer = VIPER_FLOAT_MAX_TIME;
	a->float_cooldown = 0.0f;
	a->float_active = false;

	a->stun_timer = 0.0f;
	a->ai_level = BOT_DEFAULT_AI_LEVEL;

	a->ai_mode = 0;
	a->ai_think_timer = 0.0f;
	a->ai_reaction_timer = 0.0f;
	a->ai_strafe_dir = 1.0f;
	a->ai_strafe_timer = 0.0f;
	a->ai_jump_cd = 0.0f;
	a->ai_dodge_cd = 0.0f;
	a->ai_stuck_timer = 0.0f;
	a->ai_commit_timer = 0.0f;
	a->ai_want_jump = 0.0f;
	a->ai_want_flash = 0.0f;
	a->ai_want_primary = 0.0f;
	a->ai_want_secondary = 0.0f;
	a->ai_want_special = 0.0f;
	a->ai_want_utility = 0.0f;
	glm_vec3_zero(a->ai_move_dir);
	glm_vec3_zero(a->ai_aim_point);
	glm_vec3_zero(a->ai_last_pos);
	a->ai_los_timer = 0.0f;
	a->ai_target_dist = 0.0f;
	a->ai_target_dy = 0.0f;
	a->ai_has_los = false;
	a->ai_confidence = 0.0f;
	a->ai_seen_timer = 999.0f;
	glm_vec3_zero(a->ai_last_seen_pos);
	glm_vec3_zero(a->ai_last_seen_vel);
	glm_vec3_zero(a->ai_aim_offset);
	glm_vec3_zero(a->ai_aim_offset_target);
	a->ai_next_aim_shift = 0.0f;
	a->ai_hesitate_timer = 0.0f;
	a->ai_personality = 0.0f;
	a->ai_face_yaw = 0.0f;

	glm_vec3_copy((float *)p->tint, a->tint);
}

void actor_init(struct actor *a, enum char_kind kind, vec3 spawn, float facing)
{
	const struct actor_profile *p = actor_profile(kind);

	actor_defaults(a, kind);
	player_init(&a->body, spawn);
	a->body.max_health = p->max_health;
	a->body.health = p->max_health;
	a->body.speed_mult = p->speed_mult;
	a->body.vertical_mult = (kind == CHAR_VIPER) ? VIPER_VERTICAL_MULT : 1.0f;
	a->facing = facing;
	a->alive = true;
	a->hit_flash = 0.0f;
	a->anim_time = 0.0f;
}

void actor_reset_round(struct actor *a, vec3 spawn, float facing)
{
	enum char_kind kind = a->kind;
	int ai_level = a->ai_level;
	const struct actor_profile *p = actor_profile(kind);

	actor_defaults(a, kind);
	a->ai_level = ai_level;
	player_init(&a->body, spawn);
	a->body.max_health = p->max_health;
	a->body.health = p->max_health;
	a->body.speed_mult = p->speed_mult;
	a->body.vertical_mult = (kind == CHAR_VIPER) ? VIPER_VERTICAL_MULT : 1.0f;
	a->facing = facing;
}
