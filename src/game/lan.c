#include "game/lan.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "game/character.h"
#include "game/level.h"
#include "game/moves.h"

#define LAN_PI 3.14159265358979323846f
#define LAN_HEADER_SIZE 8u

/* ------------------------------------------------------------------ */
/* Little-endian writer / reader                                      */
/* ------------------------------------------------------------------ */

struct bw {
	uint8_t *buf;
	size_t cap;
	size_t len;
	bool ok;
};

struct br {
	const uint8_t *buf;
	size_t len;
	size_t pos;
	bool ok;
};

static void bw_bytes(struct bw *w, const void *data, size_t n)
{
	if (!w->ok || n > w->cap - w->len) {
		w->ok = false;
		return;
	}
	memcpy(w->buf + w->len, data, n);
	w->len += n;
}

static void bw_u8(struct bw *w, uint8_t v)
{
	bw_bytes(w, &v, 1);
}

static void bw_u16(struct bw *w, uint16_t v)
{
	uint8_t b[2];

	b[0] = (uint8_t)(v & 0xffu);
	b[1] = (uint8_t)((v >> 8) & 0xffu);
	bw_bytes(w, b, 2);
}

static void bw_u32(struct bw *w, uint32_t v)
{
	uint8_t b[4];

	b[0] = (uint8_t)(v & 0xffu);
	b[1] = (uint8_t)((v >> 8) & 0xffu);
	b[2] = (uint8_t)((v >> 16) & 0xffu);
	b[3] = (uint8_t)((v >> 24) & 0xffu);
	bw_bytes(w, b, 4);
}

static void bw_i32(struct bw *w, int32_t v)
{
	bw_u32(w, (uint32_t)v);
}

static void bw_f32(struct bw *w, float v)
{
	uint32_t bits;

	memcpy(&bits, &v, sizeof(bits));
	bw_u32(w, bits);
}

static void bw_bool(struct bw *w, bool v)
{
	bw_u8(w, v ? 1u : 0u);
}

static void bw_vec3(struct bw *w, const float *v)
{
	bw_f32(w, v[0]);
	bw_f32(w, v[1]);
	bw_f32(w, v[2]);
}

static void br_bytes(struct br *r, void *out, size_t n)
{
	if (!r->ok || n > r->len - r->pos) {
		r->ok = false;
		memset(out, 0, n);
		return;
	}
	memcpy(out, r->buf + r->pos, n);
	r->pos += n;
}

static uint8_t br_u8(struct br *r)
{
	uint8_t v = 0;

	br_bytes(r, &v, 1);
	return v;
}

static uint16_t br_u16(struct br *r)
{
	uint8_t b[2] = { 0, 0 };

	br_bytes(r, b, 2);
	return (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
}

static uint32_t br_u32(struct br *r)
{
	uint8_t b[4] = { 0, 0, 0, 0 };

	br_bytes(r, b, 4);
	return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
	       ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static int32_t br_i32(struct br *r)
{
	return (int32_t)br_u32(r);
}

static float br_f32(struct br *r)
{
	uint32_t bits = br_u32(r);
	float v;

	memcpy(&v, &bits, sizeof(v));
	return v;
}

static bool br_bool(struct br *r)
{
	uint8_t v = br_u8(r);

	if (v > 1u)
		r->ok = false;
	return v != 0;
}

static void br_vec3(struct br *r, float *v)
{
	v[0] = br_f32(r);
	v[1] = br_f32(r);
	v[2] = br_f32(r);
}

/* ------------------------------------------------------------------ */
/* Canonical input commands                                           */
/* ------------------------------------------------------------------ */

static float wrap_angle(float a)
{
	float twopi = LAN_PI * 2.0f;

	a = fmodf(a + LAN_PI, twopi);
	if (a < 0.0f)
		a += twopi;
	return a - LAN_PI;
}

static int16_t quant_angle(float a, bool wrap)
{
	float v;

	if (wrap)
		a = wrap_angle(a);
	if (a > LAN_PI)
		a = LAN_PI;
	if (a < -LAN_PI)
		a = -LAN_PI;
	v = a * (32767.0f / LAN_PI);
	if (v > 32767.0f)
		v = 32767.0f;
	if (v < -32767.0f)
		v = -32767.0f;
	return (int16_t)lroundf(v);
}

static float dequant_angle(int16_t q)
{
	return (float)q * (LAN_PI / 32767.0f);
}

float lan_cmd_yaw(const struct lan_input_cmd *cmd)
{
	return dequant_angle(cmd ? cmd->yaw_q : 0);
}

float lan_cmd_pitch(const struct lan_input_cmd *cmd)
{
	return dequant_angle(cmd ? cmd->pitch_q : 0);
}

static void set_key_pair(struct input *out, enum key key, bool held, bool pressed)
{
	out->keys[key] = held || pressed;
	out->prev_keys[key] = held && !pressed;
}

static void set_mouse_pair(struct input *out, enum mouse_button btn,
			   bool held, bool pressed)
{
	out->mouse[btn] = held || pressed;
	out->prev_mouse[btn] = held && !pressed;
}

void lan_input_to_cmd(const struct input *in, float yaw, float pitch,
		      uint32_t seq, bool jump_edge,
		      struct lan_input_cmd *out)
{
	uint8_t held = 0;
	uint16_t pressed = 0;

	if (!out)
		return;
	memset(out, 0, sizeof(*out));
	if (!in) {
		out->seq = seq;
		out->yaw_q = quant_angle(yaw, true);
		out->pitch_q = quant_angle(pitch, false);
		return;
	}
	if (input_down(in, KEY_W)) held |= LAN_HELD_W;
	if (input_down(in, KEY_S)) held |= LAN_HELD_S;
	if (input_down(in, KEY_A)) held |= LAN_HELD_A;
	if (input_down(in, KEY_D)) held |= LAN_HELD_D;
	if (input_down(in, KEY_SPACE) || jump_edge) held |= LAN_HELD_JUMP;
	if (input_down(in, KEY_F)) held |= LAN_HELD_SHIELD;
	if (input_mouse_down(in, MOUSE_LEFT)) held |= LAN_HELD_LMB;
	if (input_mouse_down(in, MOUSE_RIGHT)) held |= LAN_HELD_RMB;

	if (input_pressed(in, KEY_W)) pressed |= LAN_PRESS_W;
	if (input_pressed(in, KEY_S)) pressed |= LAN_PRESS_S;
	if (input_pressed(in, KEY_A)) pressed |= LAN_PRESS_A;
	if (input_pressed(in, KEY_D)) pressed |= LAN_PRESS_D;
	if (input_pressed(in, KEY_SPACE) || jump_edge) pressed |= LAN_PRESS_JUMP;
	if (input_pressed(in, KEY_F)) pressed |= LAN_PRESS_SHIELD;
	if (input_mouse_pressed(in, MOUSE_LEFT)) pressed |= LAN_PRESS_LMB;
	if (input_mouse_pressed(in, MOUSE_RIGHT)) pressed |= LAN_PRESS_RMB;
	if (input_pressed(in, KEY_E)) pressed |= LAN_PRESS_SPECIAL;
	if (input_pressed(in, KEY_Q)) pressed |= LAN_PRESS_RECOVERY;

	out->seq = seq;
	out->yaw_q = quant_angle(yaw, true);
	out->pitch_q = quant_angle(pitch, false);
	out->held = held;
	out->pressed = pressed;
}

void lan_cmd_to_input(const struct lan_input_cmd *cmd, struct input *out)
{
	uint8_t h;
	uint16_t p;

	if (!out)
		return;
	memset(out, 0, sizeof(*out));
	if (!cmd)
		return;
	h = cmd->held;
	p = cmd->pressed;
	set_key_pair(out, KEY_W, (h & LAN_HELD_W) != 0, (p & LAN_PRESS_W) != 0);
	set_key_pair(out, KEY_S, (h & LAN_HELD_S) != 0, (p & LAN_PRESS_S) != 0);
	set_key_pair(out, KEY_A, (h & LAN_HELD_A) != 0, (p & LAN_PRESS_A) != 0);
	set_key_pair(out, KEY_D, (h & LAN_HELD_D) != 0, (p & LAN_PRESS_D) != 0);
	set_key_pair(out, KEY_SPACE, (h & LAN_HELD_JUMP) != 0, (p & LAN_PRESS_JUMP) != 0);
	set_key_pair(out, KEY_F, (h & LAN_HELD_SHIELD) != 0, (p & LAN_PRESS_SHIELD) != 0);
	set_mouse_pair(out, MOUSE_LEFT, (h & LAN_HELD_LMB) != 0, (p & LAN_PRESS_LMB) != 0);
	set_mouse_pair(out, MOUSE_RIGHT, (h & LAN_HELD_RMB) != 0, (p & LAN_PRESS_RMB) != 0);
	set_key_pair(out, KEY_E, false, (p & LAN_PRESS_SPECIAL) != 0);
	set_key_pair(out, KEY_Q, false, (p & LAN_PRESS_RECOVERY) != 0);
	out->captured = true;
}

size_t lan_cmd_encode(uint8_t *buf, size_t cap, const struct lan_input_cmd *cmd)
{
	struct bw w;

	if (!buf || !cmd)
		return 0;
	w.buf = buf;
	w.cap = cap;
	w.len = 0;
	w.ok = true;
	bw_u32(&w, cmd->seq);
	bw_u16(&w, (uint16_t)cmd->yaw_q);
	bw_u16(&w, (uint16_t)cmd->pitch_q);
	bw_u8(&w, cmd->held);
	bw_u16(&w, cmd->pressed);
	bw_u8(&w, 0);
	return w.ok ? w.len : 0;
}

bool lan_cmd_decode(const uint8_t *buf, size_t len, struct lan_input_cmd *out)
{
	struct br r;
	uint8_t pad;

	if (!buf || !out || len < 12)
		return false;
	r.buf = buf;
	r.len = len;
	r.pos = 0;
	r.ok = true;
	out->seq = br_u32(&r);
	out->yaw_q = (int16_t)br_u16(&r);
	out->pitch_q = (int16_t)br_u16(&r);
	out->held = br_u8(&r);
	out->pressed = br_u16(&r);
	pad = br_u8(&r);
	(void)pad;
	return r.ok && r.pos == r.len;
}

size_t lan_input_packet_encode(uint8_t *buf, size_t cap, uint32_t base_seq,
			       const struct lan_input_cmd *cmds, int count)
{
	struct bw w;

	if (!buf || !cmds || count <= 0 || count > 64)
		return 0;
	w.buf = buf;
	w.cap = cap;
	w.len = 0;
	w.ok = true;
	bw_u32(&w, base_seq);
	bw_u8(&w, (uint8_t)count);
	for (int i = 0; i < count; i++) {
		bw_u32(&w, cmds[i].seq);
		bw_u16(&w, (uint16_t)cmds[i].yaw_q);
		bw_u16(&w, (uint16_t)cmds[i].pitch_q);
		bw_u8(&w, cmds[i].held);
		bw_u16(&w, cmds[i].pressed);
		bw_u8(&w, 0);
	}
	return w.ok ? w.len : 0;
}

bool lan_input_packet_decode(const uint8_t *buf, size_t len, uint32_t *base_seq,
			     struct lan_input_cmd *cmds, int *count)
{
	struct br r;
	uint32_t base;
	int n;

	if (!buf || !cmds || !count || len < 5)
		return false;
	r.buf = buf;
	r.len = len;
	r.pos = 0;
	r.ok = true;
	base = br_u32(&r);
	n = (int)br_u8(&r);
	if (n <= 0 || n > 64 || len != 5u + (size_t)n * 12u)
		return false;
	for (int i = 0; i < n; i++) {
		struct lan_input_cmd c;

		if (!lan_cmd_decode(buf + 5u + (size_t)i * 12u, 12, &c))
			return false;
		if (c.seq != base + (uint32_t)i)
			return false;
		cmds[i] = c;
	}
	(void)r;
	if (base_seq)
		*base_seq = base;
	*count = n;
	return true;
}

/* ------------------------------------------------------------------ */
/* Snapshot serialization                                             */
/* ------------------------------------------------------------------ */

static void bw_player(struct bw *w, const struct player *p)
{
	bw_vec3(w, p->pos);
	bw_vec3(w, p->vel);
	bw_f32(w, p->radius);
	bw_f32(w, p->height);
	bw_bool(w, p->grounded);
	bw_f32(w, p->coyote);
	bw_f32(w, p->jump_buffer);
	bw_f32(w, p->jump_sustain);
	bw_bool(w, p->jumping);
	bw_bool(w, p->jump_cut);
	bw_bool(w, p->is_sliding);
	bw_vec3(w, p->slide_normal);
	bw_bool(w, p->ledge_hanging);
	bw_bool(w, p->ledge_climbing);
	bw_f32(w, p->ledge_time);
	bw_f32(w, p->ledge_cooldown);
	bw_vec3(w, p->ledge_normal);
	bw_f32(w, p->ledge_top_y);
	bw_vec3(w, p->ledge_climb_start);
	bw_vec3(w, p->ledge_climb_target);
	bw_f32(w, p->speed_mult);
	bw_f32(w, p->gravity_mult);
	bw_f32(w, p->jump_mult);
	bw_bool(w, p->control_locked);
	bw_bool(w, p->hit_wall_this_frame);
	bw_vec3(w, p->wall_normal);
}

static void br_player(struct br *r, struct player *p)
{
	br_vec3(r, p->pos);
	br_vec3(r, p->vel);
	p->radius = br_f32(r);
	p->height = br_f32(r);
	p->grounded = br_bool(r);
	p->coyote = br_f32(r);
	p->jump_buffer = br_f32(r);
	p->jump_sustain = br_f32(r);
	p->jumping = br_bool(r);
	p->jump_cut = br_bool(r);
	p->is_sliding = br_bool(r);
	br_vec3(r, p->slide_normal);
	p->ledge_hanging = br_bool(r);
	p->ledge_climbing = br_bool(r);
	p->ledge_time = br_f32(r);
	p->ledge_cooldown = br_f32(r);
	br_vec3(r, p->ledge_normal);
	p->ledge_top_y = br_f32(r);
	br_vec3(r, p->ledge_climb_start);
	br_vec3(r, p->ledge_climb_target);
	p->speed_mult = br_f32(r);
	p->gravity_mult = br_f32(r);
	p->jump_mult = br_f32(r);
	p->control_locked = br_bool(r);
	p->hit_wall_this_frame = br_bool(r);
	br_vec3(r, p->wall_normal);
}

static void bw_combat(struct bw *w, const struct combat_state *c)
{
	bw_f32(w, c->hitlag);
	bw_f32(w, c->hitstun);
	bw_f32(w, c->launch_h);
	bw_f32(w, c->launch_v);
	bw_vec3(w, c->launch_dir);
	bw_bool(w, c->launch_pending);
	bw_f32(w, c->di_x);
	bw_f32(w, c->di_z);
	bw_bool(w, c->shielding);
	bw_bool(w, c->shield_broken);
	bw_vec3(w, c->shield_fwd);
	bw_f32(w, c->shield_health);
	bw_f32(w, c->shield_stun);
	bw_f32(w, c->shield_regen_delay);
	bw_f32(w, c->powershield_timer);
	bw_f32(w, c->shield_flash);
	bw_f32(w, c->shield_drop_lag);
	bw_f32(w, c->break_timer);
	bw_u8(w, (uint8_t)c->dodge);
	bw_f32(w, c->dodge_timer);
	bw_f32(w, c->dodge_intangible);
	bw_f32(w, c->dodge_cooldown);
	bw_f32(w, c->wavedash_timer);
	bw_bool(w, c->air_dodge_used);
	bw_vec3(w, c->dodge_dir);
	bw_f32(w, c->tech_buffer);
	bw_f32(w, c->tech_intangible);
	bw_f32(w, c->tech_lockout);
	bw_bool(w, c->tech_grounded);
	bw_bool(w, c->tech_wall);
	bw_f32(w, c->grab_startup);
	bw_f32(w, c->grab_recovery);
	bw_f32(w, c->grab_hold);
	bw_f32(w, c->grab_cooldown);
	bw_f32(w, c->grab_immunity);
	bw_f32(w, c->grab_throw_anim);
	bw_bool(w, c->grabbed);
	bw_bool(w, c->airborne_attack);
	bw_f32(w, c->l_cancel_buffer);
	bw_f32(w, c->landing_lag);
	bw_f32(w, c->l_cancel_flash_timer);
	bw_f32(w, c->ledge_intangible);
	bw_bool(w, c->was_hanging);
	for (int i = 0; i < COMBAT_STALE_SLOTS; i++)
		bw_f32(w, c->stale[i]);
	bw_i32(w, c->stale_idx);
	bw_f32(w, c->respawn_invuln);
	bw_bool(w, c->was_grounded);
	bw_f32(w, c->time);
}

static void br_combat(struct br *r, struct combat_state *c)
{
	uint8_t dodge;

	c->hitlag = br_f32(r);
	c->hitstun = br_f32(r);
	c->launch_h = br_f32(r);
	c->launch_v = br_f32(r);
	br_vec3(r, c->launch_dir);
	c->launch_pending = br_bool(r);
	c->di_x = br_f32(r);
	c->di_z = br_f32(r);
	c->shielding = br_bool(r);
	c->shield_broken = br_bool(r);
	br_vec3(r, c->shield_fwd);
	c->shield_health = br_f32(r);
	c->shield_stun = br_f32(r);
	c->shield_regen_delay = br_f32(r);
	c->powershield_timer = br_f32(r);
	c->shield_flash = br_f32(r);
	c->shield_drop_lag = br_f32(r);
	c->break_timer = br_f32(r);
	dodge = br_u8(r);
	if (dodge > (uint8_t)DODGE_AIR)
		r->ok = false;
	c->dodge = (enum dodge_kind)dodge;
	c->dodge_timer = br_f32(r);
	c->dodge_intangible = br_f32(r);
	c->dodge_cooldown = br_f32(r);
	c->wavedash_timer = br_f32(r);
	c->air_dodge_used = br_bool(r);
	br_vec3(r, c->dodge_dir);
	c->tech_buffer = br_f32(r);
	c->tech_intangible = br_f32(r);
	c->tech_lockout = br_f32(r);
	c->tech_grounded = br_bool(r);
	c->tech_wall = br_bool(r);
	c->grab_startup = br_f32(r);
	c->grab_recovery = br_f32(r);
	c->grab_hold = br_f32(r);
	c->grab_cooldown = br_f32(r);
	c->grab_immunity = br_f32(r);
	c->grab_throw_anim = br_f32(r);
	c->grabbed = br_bool(r);
	c->airborne_attack = br_bool(r);
	c->l_cancel_buffer = br_f32(r);
	c->landing_lag = br_f32(r);
	c->l_cancel_flash_timer = br_f32(r);
	c->ledge_intangible = br_f32(r);
	c->was_hanging = br_bool(r);
	for (int i = 0; i < COMBAT_STALE_SLOTS; i++)
		c->stale[i] = br_f32(r);
	c->stale_idx = br_i32(r);
	c->respawn_invuln = br_f32(r);
	c->was_grounded = br_bool(r);
	c->time = br_f32(r);
}

static void bw_moves(struct bw *w, const struct move_state *st, int32_t move_index)
{
	bw_i32(w, move_index);
	bw_u8(w, (uint8_t)st->slot);
	bw_i32(w, st->chain_index);
	bw_f32(w, st->elapsed);
	for (int i = 0; i < MOVE_SLOT_COUNT; i++)
		bw_f32(w, st->cooldown[i]);
	bw_f32(w, st->chain_timer);
	bw_u32(w, st->hit_mask);
	bw_bool(w, st->fired);
	bw_bool(w, st->counter_triggered);
	bw_bool(w, st->air_recovery_used);
	bw_f32(w, st->armor_timer);
	bw_f32(w, st->dash_timer);
	bw_vec3(w, st->dash_dir);
	bw_f32(w, st->drift_timer);
	bw_vec3(w, st->drift_dir);
	bw_vec3(w, st->aim_dir);
	bw_f32(w, st->anim_timer);
	bw_i32(w, st->anim_step);
}

static void br_moves(struct br *r, struct move_state *st, int32_t *move_index)
{
	uint8_t slot;

	*move_index = br_i32(r);
	if (*move_index < -1 || *move_index >= MOVE_IDX_COUNT)
		r->ok = false;
	slot = br_u8(r);
	if (slot > (uint8_t)MOVE_SLOT_RECOVERY)
		r->ok = false;
	st->slot = (enum move_slot)slot;
	st->chain_index = br_i32(r);
	st->elapsed = br_f32(r);
	for (int i = 0; i < MOVE_SLOT_COUNT; i++)
		st->cooldown[i] = br_f32(r);
	st->chain_timer = br_f32(r);
	st->hit_mask = br_u32(r);
	st->fired = br_bool(r);
	st->counter_triggered = br_bool(r);
	st->air_recovery_used = br_bool(r);
	st->armor_timer = br_f32(r);
	st->dash_timer = br_f32(r);
	br_vec3(r, st->dash_dir);
	st->drift_timer = br_f32(r);
	br_vec3(r, st->drift_dir);
	br_vec3(r, st->aim_dir);
	st->anim_timer = br_f32(r);
	st->anim_step = br_i32(r);
	st->move = (*move_index >= 0) ? move_get((enum move_index)*move_index) : NULL;
}

static int32_t move_index_of(const struct move_def *move)
{
	if (!move)
		return -1;
	for (int i = 0; i < MOVE_IDX_COUNT; i++)
		if (move_get((enum move_index)i) == move)
			return i;
	return -1;
}

static void bw_actor_snap(struct bw *w, const struct lan_actor_snap *a)
{
	bw_u8(w, (uint8_t)a->kind);
	bw_bool(w, a->alive);
	bw_f32(w, a->hit_flash);
	bw_f32(w, a->anim_time);
	bw_f32(w, a->facing);
	bw_f32(w, a->damage_pct);
	bw_f32(w, a->kb_weight);
	bw_vec3(w, a->tint);
	bw_f32(w, a->attack_anim_timer);
	bw_i32(w, a->attack_anim_step);
	bw_u8(w, (uint8_t)a->grab_target);
	bw_vec3(w, a->grab_forward);
	bw_player(w, &a->body);
	bw_combat(w, &a->combat);
	bw_moves(w, &a->moves, a->move_index);
}

static void br_actor_snap(struct br *r, struct lan_actor_snap *a)
{
	uint8_t kind, grab;

	kind = br_u8(r);
	if (kind >= (uint8_t)CHAR_COUNT)
		r->ok = false;
	a->kind = (enum char_kind)kind;
	a->alive = br_bool(r);
	a->hit_flash = br_f32(r);
	a->anim_time = br_f32(r);
	a->facing = br_f32(r);
	a->damage_pct = br_f32(r);
	a->kb_weight = br_f32(r);
	br_vec3(r, a->tint);
	a->attack_anim_timer = br_f32(r);
	a->attack_anim_step = br_i32(r);
	grab = br_u8(r);
	if (grab == 0xffu)
		a->grab_target = -1;
	else if (grab <= 1u)
		a->grab_target = (int8_t)grab;
	else {
		a->grab_target = -1;
		r->ok = false;
	}
	br_vec3(r, a->grab_forward);
	br_player(r, &a->body);
	br_combat(r, &a->combat);
	br_moves(r, &a->moves, &a->move_index);
}

size_t lan_snapshot_encode(uint8_t *buf, size_t cap,
			   const struct lan_snapshot *snap)
{
	struct bw w;

	if (!buf || !snap)
		return 0;
	w.buf = buf;
	w.cap = cap;
	w.len = 0;
	w.ok = true;

	bw_u32(&w, snap->tick);
	bw_u32(&w, snap->ack_input);
	bw_u8(&w, (uint8_t)snap->match.screen);
	bw_i32(&w, snap->match.rounds_to_win);
	bw_i32(&w, snap->match.krisp_rounds);
	bw_i32(&w, snap->match.dummy_rounds);
	bw_i32(&w, snap->match.round_number);
	bw_bool(&w, snap->match.player_won_round);
	bw_bool(&w, snap->match.player_won_match);
	bw_i32(&w, snap->match.stocks_max);
	bw_i32(&w, snap->match.player_stocks);
	bw_i32(&w, snap->match.opponent_stocks);
	bw_u8(&w, 2);
	for (int i = 0; i < 2; i++)
		bw_actor_snap(&w, &snap->actor[i]);
	bw_u8(&w, (uint8_t)snap->projectile_count);
	for (int i = 0; i < snap->projectile_count; i++) {
		const struct lan_projectile_snap *p = &snap->projectiles[i];

		bw_u8(&w, (uint8_t)p->kind);
		bw_vec3(&w, p->pos);
		bw_vec3(&w, p->vel);
		bw_f32(&w, p->life);
		bw_f32(&w, p->radius);
		bw_f32(&w, p->damage);
		bw_f32(&w, p->knockback);
		bw_f32(&w, p->upward);
		bw_f32(&w, p->gravity);
		bw_f32(&w, p->bounce_damp);
		bw_i32(&w, p->bounces_left);
		bw_i32(&w, p->move_id);
		bw_u8(&w, (uint8_t)p->owner);
	}
	bw_u8(&w, (uint8_t)snap->explosion_count);
	for (int i = 0; i < snap->explosion_count; i++) {
		const struct lan_explosion_snap *e = &snap->explosions[i];

		bw_vec3(&w, e->pos);
		bw_f32(&w, e->radius);
		bw_f32(&w, e->timer);
	}
	return w.ok ? w.len : 0;
}

bool lan_snapshot_decode(const uint8_t *buf, size_t len,
			 struct lan_snapshot *out)
{
	struct br r;
	uint8_t screen, acount, pcount, ecount;

	if (!buf || !out || len < 16)
		return false;
	memset(out, 0, sizeof(*out));
	r.buf = buf;
	r.len = len;
	r.pos = 0;
	r.ok = true;

	out->tick = br_u32(&r);
	out->ack_input = br_u32(&r);
	screen = br_u8(&r);
	if (screen > (uint8_t)SCREEN_MATCH_OVER)
		r.ok = false;
	out->match.screen = (enum match_screen)screen;
	out->match.rounds_to_win = br_i32(&r);
	out->match.krisp_rounds = br_i32(&r);
	out->match.dummy_rounds = br_i32(&r);
	out->match.round_number = br_i32(&r);
	out->match.player_won_round = br_bool(&r);
	out->match.player_won_match = br_bool(&r);
	out->match.stocks_max = br_i32(&r);
	out->match.player_stocks = br_i32(&r);
	out->match.opponent_stocks = br_i32(&r);
	if (out->match.rounds_to_win < 1 || out->match.rounds_to_win > 9)
		r.ok = false;
	if (out->match.stocks_max < 1 || out->match.stocks_max > 99)
		r.ok = false;
	if (out->match.player_stocks < 0 || out->match.player_stocks > 99)
		r.ok = false;
	if (out->match.opponent_stocks < 0 || out->match.opponent_stocks > 99)
		r.ok = false;
	acount = br_u8(&r);
	if (acount != 2)
		r.ok = false;
	for (int i = 0; i < 2 && i < (int)acount; i++)
		br_actor_snap(&r, &out->actor[i]);
	if (acount != 2)
		return false;
	pcount = br_u8(&r);
	if (pcount > MAX_PROJECTILES)
		r.ok = false;
	if (pcount > MAX_PROJECTILES)
		return false;
	out->projectile_count = pcount;
	for (int i = 0; i < pcount; i++) {
		struct lan_projectile_snap *p = &out->projectiles[i];
		uint8_t kind, owner;

		kind = br_u8(&r);
		if (kind > (uint8_t)PROJECTILE_BOLT)
			r.ok = false;
		p->kind = (enum projectile_kind)kind;
		br_vec3(&r, p->pos);
		br_vec3(&r, p->vel);
		p->life = br_f32(&r);
		p->radius = br_f32(&r);
		p->damage = br_f32(&r);
		p->knockback = br_f32(&r);
		p->upward = br_f32(&r);
		p->gravity = br_f32(&r);
		p->bounce_damp = br_f32(&r);
		p->bounces_left = br_i32(&r);
		p->move_id = br_i32(&r);
		owner = br_u8(&r);
		if (owner == 0xffu)
			p->owner = -1;
		else if (owner <= 1u)
			p->owner = (int8_t)owner;
		else {
			p->owner = -1;
			r.ok = false;
		}
	}
	ecount = br_u8(&r);
	if (ecount > EXPLOSION_FX_SLOTS)
		r.ok = false;
	if (ecount > EXPLOSION_FX_SLOTS)
		return false;
	out->explosion_count = ecount;
	for (int i = 0; i < ecount; i++) {
		struct lan_explosion_snap *e = &out->explosions[i];

		br_vec3(&r, e->pos);
		e->radius = br_f32(&r);
		e->timer = br_f32(&r);
	}
	return r.ok && r.pos == r.len;
}

static void capture_actor(struct lan_actor_snap *dst, const struct actor *src,
			  const struct actor *other, int other_index)
{
	memset(dst, 0, sizeof(*dst));
	dst->kind = src->kind;
	dst->alive = src->alive;
	dst->hit_flash = src->hit_flash;
	dst->anim_time = src->anim_time;
	dst->facing = src->facing;
	dst->damage_pct = src->damage_pct;
	dst->kb_weight = src->kb_weight;
	glm_vec3_copy((float *)src->tint, dst->tint);
	dst->attack_anim_timer = src->attack_anim_timer;
	dst->attack_anim_step = src->attack_anim_step;
	dst->grab_target = (src->grab_target == other) ? (int8_t)other_index : -1;
	if (src->grab_target)
		glm_vec3_copy((float *)src->grab_forward, dst->grab_forward);
	dst->body = src->body;
	dst->combat = src->combat;
	dst->move_index = move_index_of(src->moves.move);
	dst->moves = src->moves;
	dst->moves.move = NULL;
}

void lan_snapshot_capture(struct lan_snapshot *snap, uint32_t tick,
			  uint32_t ack_input, const struct actor *actor0,
			  const struct actor *actor1,
			  const struct projectile_list *projectiles,
			  const struct match_state *match)
{
	if (!snap)
		return;
	memset(snap, 0, sizeof(*snap));
	snap->tick = tick;
	snap->ack_input = ack_input;
	if (match)
		snap->match = *match;
	if (actor0 && actor1) {
		capture_actor(&snap->actor[0], actor0, actor1, 1);
		capture_actor(&snap->actor[1], actor1, actor0, 0);
	}
	if (projectiles) {
		for (int i = 0; i < MAX_PROJECTILES; i++) {
			const struct projectile *p = &projectiles->items[i];
			struct lan_projectile_snap *dst;

			if (!p->active)
				continue;
			if (snap->projectile_count >= MAX_PROJECTILES)
				break;
			dst = &snap->projectiles[snap->projectile_count++];
			dst->kind = p->kind;
			glm_vec3_copy((float *)p->pos, dst->pos);
			glm_vec3_copy((float *)p->vel, dst->vel);
			dst->life = p->life;
			dst->radius = p->radius;
			dst->damage = p->damage;
			dst->knockback = p->knockback;
			dst->upward = p->upward;
			dst->gravity = p->gravity;
			dst->bounce_damp = p->bounce_damp;
			dst->bounces_left = p->bounces_left;
			dst->move_id = p->move_id;
			dst->owner = (p->owner == actor0) ? 0 :
				     (p->owner == actor1) ? 1 : -1;
		}
	}
}

static void apply_actor_snap(struct actor *dst, const struct lan_actor_snap *src)
{
	const struct character_def *def = character_get(src->kind);
	const char *old_name = dst->name;
	enum char_kind old_kind = dst->kind;

	if (old_kind != src->kind || old_name != def->name) {
		vec3 pos;

		glm_vec3_copy((float *)src->body.pos, pos);
		actor_init(dst, src->kind, pos, src->facing);
	}
	dst->kind = src->kind;
	dst->name = def->name;
	dst->alive = src->alive;
	dst->hit_flash = src->hit_flash;
	dst->anim_time = src->anim_time;
	dst->facing = src->facing;
	dst->damage_pct = src->damage_pct;
	dst->kb_weight = src->kb_weight;
	glm_vec3_copy((float *)src->tint, (float *)dst->tint);
	dst->attack_anim_timer = src->attack_anim_timer;
	dst->attack_anim_step = src->attack_anim_step;
	dst->body = src->body;
	dst->combat = src->combat;
	dst->moves = src->moves;
	dst->moves.move = (src->move_index >= 0) ?
			  move_get((enum move_index)src->move_index) : NULL;
	glm_vec3_copy((float *)src->grab_forward, (float *)dst->grab_forward);
	dst->grab_target = NULL;
	dst->ai_level = 0;
	memset(&dst->brain, 0, sizeof(dst->brain));
}

void lan_snapshot_apply(const struct lan_snapshot *snap,
			struct actor *actor_slot0, struct actor *actor_slot1,
			struct projectile_list *projectiles,
			struct match_state *match, bool swap_perspective)
{
	struct actor *slots[2];

	if (!snap || !actor_slot0 || !actor_slot1)
		return;
	slots[0] = actor_slot0;
	slots[1] = actor_slot1;
	apply_actor_snap(actor_slot0, &snap->actor[0]);
	apply_actor_snap(actor_slot1, &snap->actor[1]);
	for (int i = 0; i < 2; i++) {
		int8_t g = snap->actor[i].grab_target;

		slots[i]->grab_target = (g >= 0 && g < 2) ? slots[g] : NULL;
	}
	if (projectiles) {
		projectiles_reset(projectiles);
		for (int i = 0; i < snap->projectile_count && i < MAX_PROJECTILES; i++) {
			const struct lan_projectile_snap *sp = &snap->projectiles[i];
			struct projectile *p = &projectiles->items[i];

			p->active = true;
			p->kind = sp->kind;
			glm_vec3_copy((float *)sp->pos, (float *)p->pos);
			glm_vec3_copy((float *)sp->vel, (float *)p->vel);
			p->life = sp->life;
			p->radius = sp->radius;
			p->damage = sp->damage;
			p->knockback = sp->knockback;
			p->upward = sp->upward;
			p->gravity = sp->gravity;
			p->bounce_damp = sp->bounce_damp;
			p->bounces_left = sp->bounces_left;
			p->move_id = sp->move_id;
			p->owner = (sp->owner >= 0 && sp->owner < 2) ?
				   slots[sp->owner] : NULL;
		}
	}
	if (match) {
		if (!swap_perspective) {
			*match = snap->match;
		} else {
			match->screen = snap->match.screen;
			match->rounds_to_win = snap->match.rounds_to_win;
			match->krisp_rounds = snap->match.dummy_rounds;
			match->dummy_rounds = snap->match.krisp_rounds;
			match->round_number = snap->match.round_number;
			match->player_won_round = !snap->match.player_won_round;
			match->player_won_match = !snap->match.player_won_match;
			match->stocks_max = snap->match.stocks_max;
			match->player_stocks = snap->match.opponent_stocks;
			match->opponent_stocks = snap->match.player_stocks;
		}
	}
}
