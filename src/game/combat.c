#include "game/combat.h"

#include <math.h>
#include <string.h>

#include "core/input.h"
#include "game/level.h"
#include "game/player.h"

static void wish_dir(vec3 out, const struct input *in, float cam_yaw)
{
	float fwd = (float)input_down(in, KEY_W) - (float)input_down(in, KEY_S);
	float side = (float)input_down(in, KEY_D) - (float)input_down(in, KEY_A);
	float sf = sinf(cam_yaw);
	float cf = cosf(cam_yaw);

	out[0] = -sf * fwd + cf * side;
	out[1] = 0.0f;
	out[2] = -cf * fwd - sf * side;
	if (glm_vec3_norm2(out) > 1e-6f)
		glm_vec3_normalize(out);
}

static int stale_count(const struct combat_state *c, int move_id)
{
	int i, n = 0;
	if (move_id < 0)
		return 0;
	for (i = 0; i < COMBAT_STALE_SLOTS; i++) {
		if ((int)c->stale[i] == move_id)
			n++;
	}
	return n;
}

float combat_stale_damage_mult(const struct combat_state *c, int move_id)
{
	float m = 1.0f - (float)stale_count(c, move_id) * COMBAT_STALE_DMG_STEP;
	if (m < COMBAT_STALE_DMG_MIN)
		m = COMBAT_STALE_DMG_MIN;
	return m;
}

static float stale_kb_mult(const struct combat_state *c, int move_id)
{
	float m = 1.0f - (float)stale_count(c, move_id) * COMBAT_STALE_KB_STEP;
	if (m < COMBAT_STALE_KB_MIN)
		m = COMBAT_STALE_KB_MIN;
	return m;
}

static void record_stale(struct combat_state *c, int move_id)
{
	if (move_id <= 0)
		return;
	c->stale[c->stale_idx] = (float)move_id;
	c->stale_idx = (c->stale_idx + 1) % COMBAT_STALE_SLOTS;
}

void combat_reset(struct combat_state *c)
{
	memset(c, 0, sizeof(*c));
	c->shield_health = SHIELD_MAX_HEALTH;
}

float combat_shield_ratio(const struct combat_state *c)
{
	float r = c->shield_health / SHIELD_MAX_HEALTH;
	if (r < 0.0f) r = 0.0f;
	if (r > 1.0f) r = 1.0f;
	return r;
}

bool combat_in_hitlag(const struct combat_state *c)
{
	return c->hitlag > 0.0f;
}

bool combat_is_intangible(const struct combat_state *c)
{
	if (c->respawn_invuln > 0.0f)
		return true;
	if (c->tech_intangible > 0.0f || c->ledge_intangible > 0.0f)
		return true;
	return c->dodge_intangible > 0.0f;
}

bool combat_can_act(const struct combat_state *c)
{
	if (c->hitlag > 0.0f || c->hitstun > 0.0f)
		return false;
	if (c->shield_broken || c->break_timer > 0.0f)
		return false;
	if (c->shielding || c->shield_stun > 0.0f || c->shield_drop_lag > 0.0f)
		return false;
	if (c->dodge != DODGE_NONE)
		return false;
	if (c->landing_lag > 0.0f || c->wavedash_timer > 0.0f)
		return false;
	if (c->grabbed || c->grab_startup > 0.0f || c->grab_recovery > 0.0f || c->grab_hold > 0.0f)
		return false;
	return true;
}

void combat_note_air_attack(struct combat_state *c)
{
	c->airborne_attack = true;
}

static void do_shield_break(struct combat_state *c, struct player *body)
{
	c->shielding = false;
	c->shield_broken = true;
	c->shield_health = 0.0f;
	c->shield_stun = 0.0f;
	c->break_timer = SHIELD_BREAK_STUN;
	if (body) {
		body->vel[1] = SHIELD_BREAK_POP;
		body->grounded = false;
	}
}

static void apply_launch(struct combat_state *c, struct player *body)
{
	vec3 h = { c->launch_dir[0], 0.0f, c->launch_dir[2] };
	float hl = sqrtf(h[0] * h[0] + h[2] * h[2]);

	if (hl > 1e-4f) {
		h[0] /= hl;
		h[2] /= hl;
	} else {
		h[0] = 0.0f;
		h[2] = 1.0f;
	}
	if (fabsf(c->di_x) + fabsf(c->di_z) > 0.05f) {
		h[0] += c->di_x * COMBAT_DI_STRENGTH;
		h[2] += c->di_z * COMBAT_DI_STRENGTH;
		hl = sqrtf(h[0] * h[0] + h[2] * h[2]);
		if (hl > 1e-4f) {
			h[0] /= hl;
			h[2] /= hl;
		}
	}
	body->vel[0] = h[0] * c->launch_h;
	body->vel[1] = c->launch_v;
	body->vel[2] = h[2] * c->launch_h;
	body->grounded = false;
	c->launch_pending = false;
}

enum combat_hit_result combat_apply_hit(struct combat_state *c, struct player *body,
					float *damage_pct, float weight,
					vec3 dir, float upward, float damage,
					float bkb, float kbg, int move_id)
{
	vec3 hdir = { dir[0], 0.0f, dir[2] };
	float dmg, pct, w, kb, speed, angle, hs, lag;
	float dmg_mult, kb_mult;

	if (!c || !body || !damage_pct || damage <= 0.0f)
		return COMBAT_HIT_NONE;
	if (c->respawn_invuln > 0.0f || c->grabbed)
		return COMBAT_HIT_NONE;
	if (glm_vec3_norm2(hdir) < 1e-6f) {
		hdir[0] = 0.0f;
		hdir[2] = 1.0f;
	} else {
		glm_vec3_normalize(hdir);
	}

	/* Shield blocks damage in a frontal arc and uses its own health/stun/pushback. */
	{
		float fl = sqrtf(c->shield_fwd[0] * c->shield_fwd[0] + c->shield_fwd[2] * c->shield_fwd[2]);
		bool in_arc = true;
		if (fl > 1e-5f) {
			float facing_dot = (hdir[0] * c->shield_fwd[0] + hdir[2] * c->shield_fwd[2]) / fl;
			in_arc = facing_dot <= -cosf(glm_rad(SHIELD_ARC_DEG));
		}
	if (c->shielding && !c->shield_broken && in_arc) {
		bool power = c->powershield_timer > 0.0f;
		float push;
		float stun;

		record_stale(c, move_id);
		lag = COMBAT_HITLAG_BASE + damage * COMBAT_HITLAG_PER_DMG;
		if (lag > COMBAT_HITLAG_MAX)
			lag = COMBAT_HITLAG_MAX;
		if (c->hitlag < lag)
			c->hitlag = lag;

		if (power) {
			c->powershield_timer = 0.0f;
			c->shield_flash = 0.20f;
			c->shield_stun = SHIELD_POWERSHIELD_STUN;
			c->shield_regen_delay = SHIELD_REGEN_DELAY;
			push = SHIELD_PUSHBACK_BASE + damage * SHIELD_PUSHBACK_PER_DMG * 0.5f;
			if (push > 8.0f)
				push = 8.0f;
			body->vel[0] += hdir[0] * push;
			body->vel[2] += hdir[2] * push;
			return COMBAT_HIT_POWERSHIELD;
		}

		c->shield_health -= damage * SHIELD_DAMAGE_MULT;
		c->shield_regen_delay = SHIELD_REGEN_DELAY;
		stun = SHIELD_STUN_BASE + damage * SHIELD_STUN_PER_DMG;
		if (stun > SHIELD_STUN_MAX)
			stun = SHIELD_STUN_MAX;
		if (stun > c->shield_stun)
			c->shield_stun = stun;
		push = SHIELD_PUSHBACK_BASE + damage * SHIELD_PUSHBACK_PER_DMG;
		if (push > 8.0f)
			push = 8.0f;
		body->vel[0] += hdir[0] * push;
		body->vel[2] += hdir[2] * push;
		if (c->shield_health <= 0.0f) {
			do_shield_break(c, body);
			return COMBAT_HIT_SHIELDBREAK;
		}
		return COMBAT_HIT_SHIELD;
	}
	}

	dmg_mult = combat_stale_damage_mult(c, move_id);
	kb_mult = stale_kb_mult(c, move_id);
	record_stale(c, move_id);

	dmg = damage * dmg_mult;
	pct = *damage_pct + dmg;
	if (pct > SMASH_PCT_MAX) pct = SMASH_PCT_MAX;
	if (pct < 0.0f) pct = 0.0f;
	*damage_pct = pct;

	w = (weight > 0.1f) ? weight : 1.0f;
	/* Melee knockback formula. */
	kb = ((((pct / 10.0f) + (pct * dmg / 20.0f)) * (200.0f / (w + 100.0f)) * 1.4f) + 18.0f)
	     * (kbg / 100.0f) + bkb;
	kb *= kb_mult;
	if (kb < 0.0f)
		kb = 0.0f;

	speed = kb * COMBAT_KB_TO_SPEED;
	if (speed > KB_MAX_SPEED)
		speed = KB_MAX_SPEED;
	angle = atan2f(fmaxf(upward, 0.0f), COMBAT_LAUNCH_HORIZ_REF);

	c->airborne_attack = false;
	if (speed > 0.05f) {
		c->launch_dir[0] = hdir[0];
		c->launch_dir[1] = 0.0f;
		c->launch_dir[2] = hdir[2];
		c->launch_h = speed * cosf(angle);
		c->launch_v = speed * sinf(angle);
		c->launch_pending = true;
	}

	hs = kb * COMBAT_HITSTUN_SCALE / 60.0f;
	if (hs > COMBAT_HITSTUN_MAX)
		hs = COMBAT_HITSTUN_MAX;
	if (hs > c->hitstun)
		c->hitstun = hs;

	lag = COMBAT_HITLAG_BASE + dmg * COMBAT_HITLAG_PER_DMG;
	if (lag > COMBAT_HITLAG_MAX)
		lag = COMBAT_HITLAG_MAX;
	if (dmg >= 1.0f && (bkb > 0.0f || kbg > 0.0f)) {
		if (lag > c->hitlag)
			c->hitlag = lag;
	} else if (c->launch_pending && c->hitlag <= 0.0f) {
		apply_launch(c, body);
	}

	if (c->launch_pending && c->hitlag <= 0.0f)
		apply_launch(c, body);

	return COMBAT_HIT_LANDED;
}

static void start_dodge(struct combat_state *c, struct player *body,
			enum dodge_kind kind, vec3 wish)
{
	vec3 d = { 0.0f, 0.0f, 0.0f };
	float wl = sqrtf(wish[0] * wish[0] + wish[2] * wish[2]);

	if (wl > 1e-4f) {
		d[0] = wish[0] / wl;
		d[2] = wish[2] / wl;
	}
	c->dodge = kind;
	c->shielding = false;
	c->shield_stun = 0.0f;
	glm_vec3_copy(d, c->dodge_dir);

	switch (kind) {
	case DODGE_ROLL:
		c->dodge_timer = DODGE_ROLL_TIME;
		c->dodge_intangible = DODGE_ROLL_INTANGIBLE;
		body->vel[0] = d[0] * DODGE_ROLL_SPEED;
		body->vel[2] = d[2] * DODGE_ROLL_SPEED;
		break;
	case DODGE_SPOT:
		c->dodge_timer = DODGE_SPOT_TIME;
		c->dodge_intangible = DODGE_SPOT_INTANGIBLE;
		body->vel[0] = 0.0f;
		body->vel[2] = 0.0f;
		break;
	case DODGE_AIR:
	default:
		c->dodge = DODGE_AIR;
		c->dodge_timer = DODGE_AIR_TIME;
		c->dodge_intangible = DODGE_AIR_INTANGIBLE;
		c->air_dodge_used = true;
		body->vel[0] = d[0] * DODGE_AIR_SPEED;
		body->vel[1] = 0.0f;
		body->vel[2] = d[2] * DODGE_AIR_SPEED;
		break;
	}
}

bool combat_pre_update(struct combat_state *c, struct player *body,
		       const struct input *in, float cam_yaw, float dt)
{
	vec3 wish;
	vec3 shield_dir;
	bool shield_down, shield_pressed, grab_mod;

	if (!c || !body || !in)
		return false;

	c->time += dt;
	c->was_grounded = body->grounded;
	body->hit_wall_this_frame = false;
	c->di_x = 0.0f;
	c->di_z = 0.0f;
	wish_dir(wish, in, cam_yaw);
	shield_down = input_down(in, KEY_F);
	shield_pressed = input_pressed(in, KEY_F);
	grab_mod = input_mouse_pressed(in, MOUSE_LEFT);
	shield_dir[0] = -sinf(cam_yaw);
	shield_dir[1] = 0.0f;
	shield_dir[2] = -cosf(cam_yaw);
	if (c->shielding)
		glm_vec3_copy(shield_dir, c->shield_fwd);

	if (c->tech_intangible > 0.0f) {
		c->tech_intangible -= dt;
		if (c->tech_intangible < 0.0f) c->tech_intangible = 0.0f;
	}
	if (c->ledge_intangible > 0.0f) {
		c->ledge_intangible -= dt;
		if (c->ledge_intangible < 0.0f) c->ledge_intangible = 0.0f;
	}
	if (c->respawn_invuln > 0.0f) {
		c->respawn_invuln -= dt;
		if (c->respawn_invuln < 0.0f) c->respawn_invuln = 0.0f;
	}
	if (c->dodge_cooldown > 0.0f) {
		c->dodge_cooldown -= dt;
		if (c->dodge_cooldown < 0.0f) c->dodge_cooldown = 0.0f;
	}
	if (c->grab_cooldown > 0.0f) {
		c->grab_cooldown -= dt;
		if (c->grab_cooldown < 0.0f) c->grab_cooldown = 0.0f;
	}
	if (c->grab_immunity > 0.0f) {
		c->grab_immunity -= dt;
		if (c->grab_immunity < 0.0f) c->grab_immunity = 0.0f;
	}
	if (c->grab_throw_anim > 0.0f) {
		c->grab_throw_anim -= dt;
		if (c->grab_throw_anim < 0.0f) c->grab_throw_anim = 0.0f;
	}
	if (c->tech_lockout > 0.0f) {
		c->tech_lockout -= dt;
		if (c->tech_lockout < 0.0f) c->tech_lockout = 0.0f;
	}
	if (c->shield_drop_lag > 0.0f) {
		c->shield_drop_lag -= dt;
		if (c->shield_drop_lag < 0.0f) c->shield_drop_lag = 0.0f;
	}
	if (c->l_cancel_flash_timer > 0.0f) {
		c->l_cancel_flash_timer -= dt;
		if (c->l_cancel_flash_timer < 0.0f) c->l_cancel_flash_timer = 0.0f;
	}
	if (c->shield_flash > 0.0f) {
		c->shield_flash -= dt;
		if (c->shield_flash < 0.0f) c->shield_flash = 0.0f;
	}
	if (c->powershield_timer > 0.0f) {
		c->powershield_timer -= dt;
		if (c->powershield_timer < 0.0f) c->powershield_timer = 0.0f;
	}
	if (c->l_cancel_buffer > 0.0f) {
		c->l_cancel_buffer -= dt;
		if (c->l_cancel_buffer < 0.0f) c->l_cancel_buffer = 0.0f;
	}
	if (c->tech_buffer > 0.0f) {
		c->tech_buffer -= dt;
		if (c->tech_buffer <= 0.0f) {
			c->tech_buffer = 0.0f;
			c->tech_lockout = TECH_LOCKOUT;
		}
	}
	if (c->shield_regen_delay > 0.0f) {
		c->shield_regen_delay -= dt;
		if (c->shield_regen_delay < 0.0f) c->shield_regen_delay = 0.0f;
	}
	if (!c->shielding && !c->shield_broken && c->shield_regen_delay <= 0.0f) {
		c->shield_health += SHIELD_REGEN_RATE * dt;
		if (c->shield_health > SHIELD_MAX_HEALTH)
			c->shield_health = SHIELD_MAX_HEALTH;
	}
	if (c->shield_stun > 0.0f) {
		c->shield_stun -= dt;
		if (c->shield_stun < 0.0f) c->shield_stun = 0.0f;
	}

	/* Hitlag freezes movement completely. Capture DI while frozen. */
	if (c->hitlag > 0.0f) {
		c->di_x = wish[0];
		c->di_z = wish[2];
		c->hitlag -= dt;
		body->control_locked = true;
		if (c->hitlag <= 0.0f) {
			c->hitlag = 0.0f;
			if (c->launch_pending)
				apply_launch(c, body);
		}
		return true;
	}

	if (c->grabbed) {
		body->control_locked = true;
		body->vel[0] = 0.0f;
		body->vel[1] = 0.0f;
		body->vel[2] = 0.0f;
		return true;
	}

	if (c->grab_startup > 0.0f || c->grab_recovery > 0.0f || c->grab_hold > 0.0f) {
		body->control_locked = true;
		return false;
	}

	if (c->shield_broken) {
		c->break_timer -= dt;
		body->control_locked = true;
		if (c->break_timer <= 0.0f) {
			c->break_timer = 0.0f;
			c->shield_broken = false;
			c->shield_health = SHIELD_MAX_HEALTH;
		}
		return false;
	}

	if (c->dodge != DODGE_NONE) {
		c->dodge_timer -= dt;
		if (c->dodge_intangible > 0.0f) {
			c->dodge_intangible -= dt;
			if (c->dodge_intangible < 0.0f) c->dodge_intangible = 0.0f;
		}
		body->control_locked = true;
		if (c->dodge_timer <= 0.0f) {
			enum dodge_kind ended = c->dodge;
			c->dodge = DODGE_NONE;
			c->dodge_timer = 0.0f;
			c->dodge_intangible = 0.0f;
			if (ended == DODGE_ROLL)
				c->dodge_cooldown = DODGE_ROLL_COOLDOWN;
			else if (ended == DODGE_SPOT)
				c->dodge_cooldown = DODGE_SPOT_COOLDOWN;
			else
				c->dodge_cooldown = DODGE_AIR_COOLDOWN;
			body->vel[0] *= 0.35f;
			body->vel[2] *= 0.35f;
		}
		return false;
	}

	if (c->landing_lag > 0.0f) {
		c->landing_lag -= dt;
		body->control_locked = true;
		if (c->landing_lag < 0.0f) c->landing_lag = 0.0f;
		return false;
	}

	if (c->wavedash_timer > 0.0f) {
		c->wavedash_timer -= dt;
		body->control_locked = true;
		if (c->wavedash_timer < 0.0f) c->wavedash_timer = 0.0f;
		return false;
	}

	/* Hitstun locks control but physics/gravity still run. */
	if (c->hitstun > 0.0f) {
		body->control_locked = true;
		c->hitstun -= dt;
		if (c->hitstun < 0.0f) c->hitstun = 0.0f;
		if (shield_pressed && !body->grounded && c->tech_lockout <= 0.0f)
			c->tech_buffer = TECH_WINDOW;
		return false;
	}

	/* Drop shield if released or airborne. */
	if (c->shielding && (!shield_down || !body->grounded || c->shield_broken)) {
		if (!shield_down && !c->shield_broken)
			c->shield_drop_lag = SHIELD_DROP_LAG;
		c->shielding = false;
	}

	/* Spot dodge: press down while already shielding. */
	if (c->shielding && !grab_mod && input_pressed(in, KEY_S) && body->grounded &&
	    c->dodge_cooldown <= 0.0f) {
		start_dodge(c, body, DODGE_SPOT, wish);
		body->control_locked = true;
		return false;
	}

	if (shield_pressed && c->shield_drop_lag <= 0.0f) {
		if (body->grounded) {
			float wl2 = wish[0] * wish[0] + wish[2] * wish[2];
			if (!grab_mod && c->dodge_cooldown <= 0.0f && wl2 > 0.09f) {
				start_dodge(c, body, DODGE_ROLL, wish);
				body->control_locked = true;
				return false;
			}
			if (!c->shielding && c->shield_health > 0.0f) {
				c->shielding = true;
				c->powershield_timer = SHIELD_POWERSHIELD_WINDOW;
				glm_vec3_copy(shield_dir, c->shield_fwd);
			}
		} else if (c->airborne_attack) {
			c->l_cancel_buffer = L_CANCEL_WINDOW;
		} else if (c->dodge_cooldown <= 0.0f && !c->air_dodge_used) {
			start_dodge(c, body, DODGE_AIR, wish);
			body->control_locked = true;
			return false;
		}
	}

	if (c->shielding) {
		body->control_locked = true;
		c->shield_health -= SHIELD_DRAIN_RATE * dt;
		c->shield_regen_delay = SHIELD_REGEN_DELAY;
		if (c->shield_health <= 0.0f)
			do_shield_break(c, body);
	} else if (c->shield_stun > 0.0f || c->shield_drop_lag > 0.0f) {
		body->control_locked = true;
	} else {
		body->control_locked = false;
	}
	return false;
}

void combat_post_update(struct combat_state *c, struct player *body,
			const struct level *lvl, float dt)
{
	bool landed;
	(void)lvl;

	if (!c || !body)
		return;
	landed = (!c->was_grounded && body->grounded);
	if (landed)
		c->air_dodge_used = false;

	/* Ledge invincibility on fresh grab. */
	if (body->ledge_hanging && !c->was_hanging)
		c->ledge_intangible = LEDGE_INVINCIBLE_TIME;
	c->was_hanging = body->ledge_hanging;

	/* Air dodge landing converts momentum into a wavedash slide. */
	if (landed && c->dodge == DODGE_AIR) {
		float hx = c->dodge_dir[0];
		float hz = c->dodge_dir[2];
		float hs = sqrtf(hx * hx + hz * hz);

		c->dodge = DODGE_NONE;
		c->dodge_timer = 0.0f;
		c->dodge_intangible = 0.0f;
		c->dodge_cooldown = DODGE_AIR_COOLDOWN;
		if (hs > 0.2f) {
			body->vel[0] = (hx / hs) * WAVEDASH_SPEED;
			body->vel[1] = 0.0f;
			body->vel[2] = (hz / hs) * WAVEDASH_SPEED;
			c->wavedash_timer = WAVEDASH_TIME;
		} else {
			body->vel[0] = 0.0f;
			body->vel[2] = 0.0f;
			c->landing_lag = DODGE_LANDING_LAG;
		}
	}

	/* Tech: shield press shortly before impact cancels hitstun. */
	if (body->hit_wall_this_frame && !body->grounded && c->hitstun > 0.0f &&
	    c->tech_buffer > 0.0f) {
		c->hitstun = 0.0f;
		c->hitlag = 0.0f;
		c->launch_pending = false;
		c->tech_intangible = TECH_INTANGIBLE_TIME;
		c->tech_wall = true;
		c->tech_buffer = 0.0f;
		c->tech_lockout = 0.0f;
		body->vel[0] = body->wall_normal[0] * TECH_WALL_PUSH;
		body->vel[2] = body->wall_normal[2] * TECH_WALL_PUSH;
		if (body->vel[1] < 3.0f)
			body->vel[1] = 3.0f;
		body->grounded = false;
	}
	if (landed && c->hitstun > 0.0f && c->tech_buffer > 0.0f) {
		c->hitstun = 0.0f;
		c->hitlag = 0.0f;
		c->launch_pending = false;
		c->tech_intangible = TECH_INTANGIBLE_TIME;
		c->tech_grounded = true;
		c->tech_buffer = 0.0f;
		c->tech_lockout = 0.0f;
		body->vel[0] *= 0.25f;
		body->vel[2] *= 0.25f;
		body->vel[1] = 0.0f;
	}

	/* L-cancel: a shield press just before landing removes aerial lag. */
	if (landed && c->airborne_attack) {
		if (c->l_cancel_buffer > 0.0f) {
			c->landing_lag = L_CANCEL_LANDING_LAG;
			c->l_cancel_flash_timer = 0.25f;
		} else {
			c->landing_lag = AIR_ATTACK_LANDING_LAG;
		}
		c->airborne_attack = false;
		c->l_cancel_buffer = 0.0f;
	}

	/* Shield pushback and grounded hitstun slide friction. */
	if (c->shielding && body->grounded) {
		float f = expf(-COMBAT_SHIELD_FRICTION * dt);
		body->vel[0] *= f;
		body->vel[2] *= f;
	} else if (body->grounded && c->hitstun > 0.0f) {
		float f = expf(-COMBAT_GROUND_FRICTION * dt);
		body->vel[0] *= f;
		body->vel[2] *= f;
	}
}
