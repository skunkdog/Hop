#include "game/actor.h"

#include <math.h>
#include <string.h>

#include "config.h"

const char *actor_kind_name(enum char_kind kind)
{
	return character_get(kind)->name;
}

const char *actor_name(const struct actor *a)
{
	if (!a || !a->name)
		return "?";
	return a->name;
}

static void actor_defaults(struct actor *a, enum char_kind kind)
{
	const struct character_def *def = character_get(kind);

	memset(a, 0, sizeof(*a));
	a->kind = kind;
	a->name = def->name;
	a->alive = true;
	a->facing = 0.0f;
	a->damage_pct = SMASH_PCT_START;
	a->kb_weight = def->weight;
	glm_vec3_copy((float *)def->tint, a->tint);
	a->ai_level = BOT_DEFAULT_AI_LEVEL;
	combat_reset(&a->combat);
	moves_state_reset(&a->moves);
	memset(&a->brain, 0, sizeof(a->brain));
	a->grab_target = NULL;
	glm_vec3_zero(a->grab_forward);
}

void actor_init(struct actor *a, enum char_kind kind, vec3 spawn, float facing)
{
	const struct character_def *def = character_get(kind);

	actor_defaults(a, kind);
	player_init(&a->body, spawn);
	a->body.speed_mult = def->speed;
	a->body.gravity_mult = def->gravity;
	a->body.jump_mult = def->jump;
	a->facing = facing;
}

void actor_reset_round(struct actor *a, vec3 spawn, float facing)
{
	enum char_kind kind = a->kind;
	int ai_level = a->ai_level;
	const struct character_def *def = character_get(kind);

	actor_defaults(a, kind);
	a->ai_level = ai_level;
	player_init(&a->body, spawn);
	a->body.speed_mult = def->speed;
	a->body.gravity_mult = def->gravity;
	a->body.jump_mult = def->jump;
	a->facing = facing;
}

void actor_center(const struct actor *a, vec3 out)
{
	out[0] = a->body.pos[0];
	out[1] = a->body.pos[1] + a->body.height * 0.6f;
	out[2] = a->body.pos[2];
}

void actor_cancel_grab(struct actor *attacker)
{
	struct actor *t;

	if (!attacker)
		return;
	t = attacker->grab_target;
	if (t) {
		if (t->combat.grabbed) {
			t->combat.grabbed = false;
			t->combat.grab_immunity = GRAB_IMMUNITY;
		}
		attacker->grab_target = NULL;
	}
	attacker->combat.grab_startup = 0.0f;
	attacker->combat.grab_recovery = 0.0f;
	attacker->combat.grab_hold = 0.0f;
	if (attacker->combat.grab_cooldown < GRAB_COOLDOWN)
		attacker->combat.grab_cooldown = GRAB_COOLDOWN;
}

bool actor_try_grab(struct actor *attacker, struct actor *target, vec3 forward)
{
	vec3 fwd = { forward[0], 0.0f, forward[2] };

	if (!attacker || !attacker->alive)
		return false;
	if (attacker->combat.grab_startup > 0.0f || attacker->combat.grab_recovery > 0.0f ||
	    attacker->combat.grab_hold > 0.0f || attacker->grab_target)
		return false;
	if (attacker->combat.grab_cooldown > 0.0f)
		return false;
	if (attacker->combat.hitstun > 0.0f || attacker->combat.hitlag > 0.0f ||
	    attacker->combat.grabbed || attacker->combat.dodge != DODGE_NONE)
		return false;
	if (!attacker->body.grounded)
		return false;
	if (target && (!target->alive || target == attacker || target->combat.grabbed || target->combat.grab_immunity > 0.0f))
		target = NULL;
	if (glm_vec3_norm2(fwd) < 1e-6f) {
		fwd[0] = sinf(attacker->facing);
		fwd[2] = cosf(attacker->facing);
	}
	if (glm_vec3_norm2(fwd) < 1e-6f) {
		fwd[0] = 0.0f;
		fwd[2] = -1.0f;
	}
	glm_vec3_normalize(fwd);
	attacker->grab_target = target;
	glm_vec3_copy(fwd, attacker->grab_forward);
	attacker->facing = atan2f(fwd[0], fwd[2]);
	attacker->combat.grab_startup = GRAB_STARTUP;
	attacker->combat.grab_cooldown = GRAB_COOLDOWN;
	attacker->combat.grab_recovery = 0.0f;
	attacker->combat.grab_hold = 0.0f;
	attacker->body.vel[0] = 0.0f;
	attacker->body.vel[2] = 0.0f;
	/* Grab out of shield cancels shield immediately and is exempt from drop lag. */
	attacker->combat.shielding = false;
	attacker->combat.shield_stun = 0.0f;
	attacker->combat.shield_drop_lag = 0.0f;
	return true;
}

void actor_update_grab(struct actor *attacker, float dt)
{
	struct actor *t;

	if (!attacker)
		return;
	if (!attacker->alive) {
		actor_cancel_grab(attacker);
		return;
	}
	if (attacker->combat.grabbed) {
		if (attacker->grab_target || attacker->combat.grab_startup > 0.0f ||
		    attacker->combat.grab_recovery > 0.0f || attacker->combat.grab_hold > 0.0f)
			actor_cancel_grab(attacker);
		return;
	}
	if (attacker->combat.hitstun > 0.0f || attacker->combat.hitlag > 0.0f) {
		if (attacker->grab_target || attacker->combat.grab_startup > 0.0f ||
		    attacker->combat.grab_recovery > 0.0f || attacker->combat.grab_hold > 0.0f)
			actor_cancel_grab(attacker);
		return;
	}

	if (attacker->combat.grab_startup > 0.0f) {
		attacker->combat.grab_startup -= dt;
		if (attacker->combat.grab_startup <= 0.0f) {
			bool connect = false;
			attacker->combat.grab_startup = 0.0f;
			t = attacker->grab_target;
			if (t && t->alive && t != attacker && !t->combat.grabbed &&
			    t->combat.grab_immunity <= 0.0f && !combat_is_intangible(&t->combat)) {
				vec3 center, hit_pos, target_center;
				actor_center(attacker, center);
				glm_vec3_scale(attacker->grab_forward, GRAB_RANGE, hit_pos);
				glm_vec3_add(center, hit_pos, hit_pos);
				actor_center(t, target_center);
				{
					vec3 d;
					float r = GRAB_RADIUS + t->body.radius;
					glm_vec3_sub(target_center, hit_pos, d);
					if (glm_vec3_dot(d, d) <= r * r)
						connect = true;
				}
			}
			if (connect) {
				attacker->grab_target = t;
				attacker->combat.grab_hold = GRAB_HOLD_TIME;
				t->combat.grabbed = true;
				t->combat.shielding = false;
				t->combat.shield_stun = 0.0f;
				t->combat.shield_drop_lag = 0.0f;
				t->combat.hitlag = 0.0f;
				t->combat.hitstun = 0.0f;
				t->combat.launch_pending = false;
				t->combat.dodge = DODGE_NONE;
				t->combat.dodge_timer = 0.0f;
				t->combat.dodge_intangible = 0.0f;
				t->body.vel[0] = 0.0f;
				t->body.vel[1] = 0.0f;
				t->body.vel[2] = 0.0f;
				actor_cancel_grab(t);
			} else {
				attacker->grab_target = NULL;
				attacker->combat.grab_recovery = GRAB_WHIFF_RECOVERY;
				attacker->combat.grab_cooldown = GRAB_COOLDOWN;
			}
		}
		return;
	}

	if (attacker->combat.grab_hold > 0.0f) {
		t = attacker->grab_target;
		if (!t || !t->alive || !t->combat.grabbed) {
			actor_cancel_grab(attacker);
			return;
		}
		attacker->combat.grab_hold -= dt;
		attacker->body.vel[0] = 0.0f;
		attacker->body.vel[2] = 0.0f;
		t->body.vel[0] = 0.0f;
		t->body.vel[1] = 0.0f;
		t->body.vel[2] = 0.0f;
		if (attacker->combat.grab_hold <= 0.0f) {
			attacker->combat.grab_hold = 0.0f;
			actor_throw(attacker, GRAB_THROW_FORWARD);
		}
		return;
	}

	if (attacker->combat.grab_recovery > 0.0f) {
		attacker->combat.grab_recovery -= dt;
		if (attacker->combat.grab_recovery < 0.0f)
			attacker->combat.grab_recovery = 0.0f;
	}
}

void actor_throw(struct actor *attacker, enum grab_throw_dir dir)
{
	struct actor *t;
	vec3 fwd, hdir;
	float upward;
	float kbg;
	enum combat_hit_result res;

	if (!attacker)
		return;
	t = attacker->grab_target;
	attacker->grab_target = NULL;
	attacker->combat.grab_startup = 0.0f;
	attacker->combat.grab_recovery = 0.0f;
	attacker->combat.grab_hold = 0.0f;
	attacker->combat.grab_cooldown = GRAB_COOLDOWN;
	attacker->combat.grab_throw_anim = GRAB_THROW_ANIM_TIME;
	if (!t)
		return;
	{
		bool was_grabbed = t->combat.grabbed;
		t->combat.grabbed = false;
		if (was_grabbed)
			t->combat.grab_immunity = GRAB_IMMUNITY;
		if (!was_grabbed || !t->alive || !attacker->alive)
			return;
	}

	fwd[0] = attacker->grab_forward[0];
	fwd[1] = 0.0f;
	fwd[2] = attacker->grab_forward[2];
	if (glm_vec3_norm2(fwd) < 1e-6f) {
		fwd[0] = sinf(attacker->facing);
		fwd[1] = 0.0f;
		fwd[2] = cosf(attacker->facing);
	}
	if (glm_vec3_norm2(fwd) < 1e-6f) {
		fwd[0] = 0.0f;
		fwd[2] = -1.0f;
	}
	glm_vec3_normalize(fwd);
	upward = GRAB_THROW_UPWARD;
	switch (dir) {
	case GRAB_THROW_BACK:
		hdir[0] = -fwd[0];
		hdir[1] = 0.0f;
		hdir[2] = -fwd[2];
		break;
	case GRAB_THROW_UP:
		glm_vec3_copy(fwd, hdir);
		upward = GRAB_THROW_UP_UPWARD;
		break;
	case GRAB_THROW_DOWN:
		glm_vec3_copy(fwd, hdir);
		upward = GRAB_THROW_DOWN_UPWARD;
		break;
	case GRAB_THROW_FORWARD:
	default:
		glm_vec3_copy(fwd, hdir);
		break;
	}
	kbg = COMBAT_KBG_BASE + GRAB_THROW_DAMAGE * COMBAT_KBG_PER_DAMAGE;
	if (kbg > COMBAT_KBG_MAX)
		kbg = COMBAT_KBG_MAX;
	res = combat_apply_hit(&t->combat, &t->body, &t->damage_pct, t->kb_weight,
			       hdir, upward, GRAB_THROW_DAMAGE, GRAB_THROW_KB, kbg, GRAB_MOVE_ID);
	if (res == COMBAT_HIT_LANDED) {
		t->hit_flash = GRAB_HIT_FLASH_TIME;
		if (t->body.ledge_hanging || t->body.ledge_climbing) {
			t->body.ledge_hanging = false;
			t->body.ledge_climbing = false;
			t->body.ledge_cooldown = LEDGE_GRAB_COOLDOWN;
		}
	}
}
