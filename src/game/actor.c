#include "game/actor.h"

#include <string.h>

#include "config.h"

const char *actor_name(const struct actor *a)
{
	if (!a || !a->name)
		return "?";
	return a->name;
}

static void actor_defaults(struct actor *a, enum char_kind kind)
{
	memset(a, 0, sizeof(*a));
	a->kind = kind;
	a->alive = true;
	a->facing = 0.0f;

	if (kind == CHAR_KRISP) {
		a->name = PLAYER_NAME;
		a->has_flash = true;
		a->flash_charges = FLASH_MAX_CHARGES;
		a->flash_recharge_timer = 0.0f;
		a->has_laser = true;
		a->laser_energy = LASER_MAX_ENERGY;
		a->has_punch = true;
		a->has_robot_rescue = true;
		a->has_pulse = true;
		a->pulse_charge = 0.0f;
		a->pulse_cooldown = 0.0f;
		a->pulse_charging = false;
		a->stun_timer = 0.0f;
		a->ai_level = 0;
	} else {
		a->name = DUMMY_NAME;
		a->has_punch = true;
		a->has_flash = true;
		a->flash_charges = FLASH_MAX_CHARGES;
		a->flash_recharge_timer = 0.0f;
		a->has_laser = true;
		a->laser_energy = LASER_MAX_ENERGY;
		a->has_pulse = true;
		a->pulse_charge = 0.0f;
		a->pulse_cooldown = 0.0f;
		a->pulse_charging = false;
		a->has_robot_rescue = true;
		a->stun_timer = 0.0f;
		a->ai_level = BOT_DEFAULT_AI_LEVEL;
	}
}

void actor_init(struct actor *a, enum char_kind kind, vec3 spawn, float facing)
{
	actor_defaults(a, kind);
	player_init(&a->body, spawn);
	a->facing = facing;
	a->alive = true;
	a->hit_flash = 0.0f;
	a->anim_time = 0.0f;
}

void actor_reset_round(struct actor *a, vec3 spawn, float facing)
{
	enum char_kind kind = a->kind;
	actor_defaults(a, kind);
	player_init(&a->body, spawn);
	a->facing = facing;
}
