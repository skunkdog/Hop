#include "game/moves.h"

#include <math.h>
#include <string.h>

#include "core/input.h"
#include "game/actor.h"
#include "game/level.h"
#include "game/projectile.h"

static const struct move_def MOVE_DEFS[MOVE_IDX_COUNT] = {
	/* Rook */
	[MOVE_IDX_ROOK_JAB1] = {
		.id = ROOK_JAB1_ID, .name = "Rook Jab 1", .kind = MOVE_KIND_MELEE,
		.startup = ROOK_JAB1_STARTUP, .active = ROOK_JAB1_ACTIVE, .recovery = ROOK_JAB1_RECOVERY,
		.cooldown = ROOK_NORMAL_COOLDOWN, .damage = ROOK_JAB1_DAMAGE, .kb = ROOK_JAB1_KB,
		.upward = ROOK_JAB1_UPWARD, .range = ROOK_JAB1_RANGE, .radius = ROOK_JAB1_RADIUS
	},
	[MOVE_IDX_ROOK_JAB2] = {
		.id = ROOK_JAB2_ID, .name = "Rook Jab 2", .kind = MOVE_KIND_MELEE,
		.startup = ROOK_JAB2_STARTUP, .active = ROOK_JAB2_ACTIVE, .recovery = ROOK_JAB2_RECOVERY,
		.cooldown = ROOK_NORMAL_COOLDOWN, .damage = ROOK_JAB2_DAMAGE, .kb = ROOK_JAB2_KB,
		.upward = ROOK_JAB2_UPWARD, .range = ROOK_JAB2_RANGE, .radius = ROOK_JAB2_RADIUS
	},
	[MOVE_IDX_ROOK_JAB3] = {
		.id = ROOK_JAB3_ID, .name = "Rook Jab 3", .kind = MOVE_KIND_MELEE,
		.startup = ROOK_JAB3_STARTUP, .active = ROOK_JAB3_ACTIVE, .recovery = ROOK_JAB3_RECOVERY,
		.cooldown = ROOK_NORMAL_COOLDOWN, .damage = ROOK_JAB3_DAMAGE, .kb = ROOK_JAB3_KB,
		.upward = ROOK_JAB3_UPWARD, .range = ROOK_JAB3_RANGE, .radius = ROOK_JAB3_RADIUS
	},
	[MOVE_IDX_ROOK_STRONG] = {
		.id = ROOK_STRONG_ID, .name = "Rook Palm", .kind = MOVE_KIND_MELEE,
		.startup = ROOK_STRONG_STARTUP, .active = ROOK_STRONG_ACTIVE, .recovery = ROOK_STRONG_RECOVERY,
		.cooldown = ROOK_STRONG_COOLDOWN, .damage = ROOK_STRONG_DAMAGE, .kb = ROOK_STRONG_KB,
		.upward = ROOK_STRONG_UPWARD, .range = ROOK_STRONG_RANGE, .radius = ROOK_STRONG_RADIUS
	},
	[MOVE_IDX_ROOK_ORB] = {
		.id = ROOK_SPECIAL_ID, .name = "Rook Orb", .kind = MOVE_KIND_PROJECTILE,
		.startup = ROOK_SPECIAL_STARTUP, .active = ROOK_SPECIAL_ACTIVE, .recovery = ROOK_SPECIAL_RECOVERY,
		.cooldown = ROOK_SPECIAL_COOLDOWN, .damage = ROOK_SPECIAL_DAMAGE, .kb = ROOK_SPECIAL_KB,
		.upward = ROOK_SPECIAL_UPWARD,
		.proj_speed = ROOK_ORB_SPEED, .proj_radius = ROOK_ORB_RADIUS, .proj_life = ROOK_ORB_LIFE,
		.proj_gravity = ROOK_ORB_GRAVITY, .proj_bounces = ROOK_ORB_BOUNCES, .proj_bounce_damp = ROOK_ORB_BOUNCE_DAMP
	},
	[MOVE_IDX_ROOK_RECOVERY] = {
		.id = ROOK_RECOVERY_ID, .name = "Rook Spin", .kind = MOVE_KIND_RECOVERY,
		.startup = ROOK_RECOVERY_STARTUP, .active = ROOK_RECOVERY_ACTIVE, .recovery = ROOK_RECOVERY_RECOVERY,
		.cooldown = ROOK_RECOVERY_COOLDOWN, .damage = ROOK_RECOVERY_DAMAGE, .kb = ROOK_RECOVERY_KB,
		.upward = ROOK_RECOVERY_UPWARD, .radius = ROOK_RECOVERY_RADIUS,
		.rise_vel = ROOK_RECOVERY_RISE, .lift = ROOK_RECOVERY_LIFT,
		.drift_speed = ROOK_RECOVERY_DRIFT, .drift_time = ROOK_RECOVERY_DRIFT_TIME, .steerable = true
	},

	/* Vesper */
	[MOVE_IDX_VESPER_STRIKE] = {
		.id = VESPER_JAB1_ID, .name = "Vesper Strike", .kind = MOVE_KIND_MELEE,
		.startup = VESPER_JAB1_STARTUP, .active = VESPER_JAB1_ACTIVE, .recovery = VESPER_JAB1_RECOVERY,
		.cooldown = VESPER_NORMAL_COOLDOWN, .damage = VESPER_JAB1_DAMAGE, .kb = VESPER_JAB1_KB,
		.upward = VESPER_JAB1_UPWARD, .range = VESPER_JAB1_RANGE, .radius = VESPER_JAB1_RADIUS
	},
	[MOVE_IDX_VESPER_DASH] = {
		.id = VESPER_STRONG_ID, .name = "Vesper Dash Kick", .kind = MOVE_KIND_DASH,
		.startup = VESPER_STRONG_STARTUP, .active = VESPER_STRONG_ACTIVE, .recovery = VESPER_STRONG_RECOVERY,
		.cooldown = VESPER_STRONG_COOLDOWN, .damage = VESPER_STRONG_DAMAGE, .kb = VESPER_STRONG_KB,
		.upward = VESPER_STRONG_UPWARD, .range = VESPER_STRONG_RANGE, .radius = VESPER_STRONG_RADIUS,
		.dash_speed = VESPER_STRONG_DASH_SPEED, .dash_time = VESPER_STRONG_DASH_TIME
	},
	[MOVE_IDX_VESPER_BOLT] = {
		.id = VESPER_SPECIAL_ID, .name = "Vesper Bolt", .kind = MOVE_KIND_PROJECTILE,
		.startup = VESPER_SPECIAL_STARTUP, .active = VESPER_SPECIAL_ACTIVE, .recovery = VESPER_SPECIAL_RECOVERY,
		.cooldown = VESPER_SPECIAL_COOLDOWN, .damage = VESPER_SPECIAL_DAMAGE, .kb = VESPER_SPECIAL_KB,
		.upward = VESPER_SPECIAL_UPWARD,
		.proj_speed = VESPER_BOLT_SPEED, .proj_radius = VESPER_BOLT_RADIUS, .proj_life = VESPER_BOLT_LIFE,
		.proj_gravity = 0.0f, .proj_bounces = 0, .proj_bounce_damp = 0.0f
	},
	[MOVE_IDX_VESPER_RECOVERY] = {
		.id = VESPER_RECOVERY_ID, .name = "Vesper Updash", .kind = MOVE_KIND_RECOVERY,
		.startup = VESPER_RECOVERY_STARTUP, .active = VESPER_RECOVERY_ACTIVE, .recovery = VESPER_RECOVERY_RECOVERY,
		.cooldown = VESPER_RECOVERY_COOLDOWN, .damage = VESPER_RECOVERY_DAMAGE, .kb = VESPER_RECOVERY_KB,
		.upward = VESPER_RECOVERY_UPWARD, .radius = VESPER_RECOVERY_RADIUS,
		.rise_vel = VESPER_RECOVERY_RISE, .lift = VESPER_RECOVERY_LIFT,
		.drift_speed = VESPER_RECOVERY_DRIFT, .drift_time = VESPER_RECOVERY_DRIFT_TIME, .steerable = true
	},

	/* Kestrel */
	[MOVE_IDX_KESTREL_ARC1] = {
		.id = KESTREL_ARC1_ID, .name = "Kestrel Arc 1", .kind = MOVE_KIND_MELEE,
		.startup = KESTREL_ARC1_STARTUP, .active = KESTREL_ARC1_ACTIVE, .recovery = KESTREL_ARC1_RECOVERY,
		.cooldown = KESTREL_NORMAL_COOLDOWN, .damage = KESTREL_ARC1_DAMAGE, .kb = KESTREL_ARC1_KB,
		.upward = KESTREL_ARC1_UPWARD, .range = KESTREL_ARC1_RANGE, .radius = KESTREL_ARC1_RADIUS,
		.has_sweetspot = true, .sweet_range = KESTREL_ARC1_SWEET_RANGE, .sweet_damage = KESTREL_ARC1_SWEET_DAMAGE,
		.sweet_kb = KESTREL_ARC1_SWEET_KB, .sweet_upward = KESTREL_ARC1_SWEET_UPWARD
	},
	[MOVE_IDX_KESTREL_ARC2] = {
		.id = KESTREL_ARC2_ID, .name = "Kestrel Arc 2", .kind = MOVE_KIND_MELEE,
		.startup = KESTREL_ARC2_STARTUP, .active = KESTREL_ARC2_ACTIVE, .recovery = KESTREL_ARC2_RECOVERY,
		.cooldown = KESTREL_NORMAL_COOLDOWN, .damage = KESTREL_ARC2_DAMAGE, .kb = KESTREL_ARC2_KB,
		.upward = KESTREL_ARC2_UPWARD, .range = KESTREL_ARC2_RANGE, .radius = KESTREL_ARC2_RADIUS,
		.has_sweetspot = true, .sweet_range = KESTREL_ARC2_SWEET_RANGE, .sweet_damage = KESTREL_ARC2_SWEET_DAMAGE,
		.sweet_kb = KESTREL_ARC2_SWEET_KB, .sweet_upward = KESTREL_ARC2_SWEET_UPWARD
	},
	[MOVE_IDX_KESTREL_ARC3] = {
		.id = KESTREL_ARC3_ID, .name = "Kestrel Arc 3", .kind = MOVE_KIND_MELEE,
		.startup = KESTREL_ARC3_STARTUP, .active = KESTREL_ARC3_ACTIVE, .recovery = KESTREL_ARC3_RECOVERY,
		.cooldown = KESTREL_NORMAL_COOLDOWN, .damage = KESTREL_ARC3_DAMAGE, .kb = KESTREL_ARC3_KB,
		.upward = KESTREL_ARC3_UPWARD, .range = KESTREL_ARC3_RANGE, .radius = KESTREL_ARC3_RADIUS,
		.has_sweetspot = true, .sweet_range = KESTREL_ARC3_SWEET_RANGE, .sweet_damage = KESTREL_ARC3_SWEET_DAMAGE,
		.sweet_kb = KESTREL_ARC3_SWEET_KB, .sweet_upward = KESTREL_ARC3_SWEET_UPWARD
	},
	[MOVE_IDX_KESTREL_LUNGE] = {
		.id = KESTREL_STRONG_ID, .name = "Kestrel Lunge", .kind = MOVE_KIND_DASH,
		.startup = KESTREL_STRONG_STARTUP, .active = KESTREL_STRONG_ACTIVE, .recovery = KESTREL_STRONG_RECOVERY,
		.cooldown = KESTREL_STRONG_COOLDOWN, .damage = KESTREL_STRONG_DAMAGE, .kb = KESTREL_STRONG_KB,
		.upward = KESTREL_STRONG_UPWARD, .range = KESTREL_STRONG_RANGE, .radius = KESTREL_STRONG_RADIUS,
		.has_sweetspot = true, .sweet_range = KESTREL_STRONG_SWEET_RANGE, .sweet_damage = KESTREL_STRONG_SWEET_DAMAGE,
		.sweet_kb = KESTREL_STRONG_SWEET_KB, .sweet_upward = KESTREL_STRONG_SWEET_UPWARD,
		.dash_speed = KESTREL_STRONG_DASH_SPEED, .dash_time = KESTREL_STRONG_DASH_TIME
	},
	[MOVE_IDX_KESTREL_COUNTER] = {
		.id = KESTREL_COUNTER_ID, .name = "Kestrel Counter", .kind = MOVE_KIND_COUNTER,
		.startup = KESTREL_COUNTER_STARTUP, .active = KESTREL_COUNTER_ACTIVE, .recovery = KESTREL_COUNTER_RECOVERY,
		.cooldown = KESTREL_COUNTER_COOLDOWN, .damage = KESTREL_COUNTER_DAMAGE, .kb = KESTREL_COUNTER_KB,
		.upward = KESTREL_COUNTER_UPWARD, .range = KESTREL_ARC3_RANGE, .radius = KESTREL_ARC3_RADIUS
	},
	[MOVE_IDX_KESTREL_RECOVERY] = {
		.id = KESTREL_RECOVERY_ID, .name = "Kestrel Rising Slash", .kind = MOVE_KIND_RECOVERY,
		.startup = KESTREL_RECOVERY_STARTUP, .active = KESTREL_RECOVERY_ACTIVE, .recovery = KESTREL_RECOVERY_RECOVERY,
		.cooldown = KESTREL_RECOVERY_COOLDOWN, .damage = KESTREL_RECOVERY_DAMAGE, .kb = KESTREL_RECOVERY_KB,
		.upward = KESTREL_RECOVERY_UPWARD, .radius = KESTREL_RECOVERY_RADIUS,
		.rise_vel = KESTREL_RECOVERY_RISE, .lift = KESTREL_RECOVERY_LIFT,
		.drift_speed = KESTREL_RECOVERY_DRIFT, .drift_time = KESTREL_RECOVERY_DRIFT_TIME, .steerable = true
	},

	/* Boulder */
	[MOVE_IDX_BOULDER_HIT1] = {
		.id = BOULDER_HIT1_ID, .name = "Boulder Hit 1", .kind = MOVE_KIND_MELEE,
		.startup = BOULDER_HIT1_STARTUP, .active = BOULDER_HIT1_ACTIVE, .recovery = BOULDER_HIT1_RECOVERY,
		.cooldown = BOULDER_NORMAL_COOLDOWN, .damage = BOULDER_HIT1_DAMAGE, .kb = BOULDER_HIT1_KB,
		.upward = BOULDER_HIT1_UPWARD, .range = BOULDER_HIT1_RANGE, .radius = BOULDER_HIT1_RADIUS
	},
	[MOVE_IDX_BOULDER_HIT2] = {
		.id = BOULDER_HIT2_ID, .name = "Boulder Hit 2", .kind = MOVE_KIND_MELEE,
		.startup = BOULDER_HIT2_STARTUP, .active = BOULDER_HIT2_ACTIVE, .recovery = BOULDER_HIT2_RECOVERY,
		.cooldown = BOULDER_NORMAL_COOLDOWN, .damage = BOULDER_HIT2_DAMAGE, .kb = BOULDER_HIT2_KB,
		.upward = BOULDER_HIT2_UPWARD, .range = BOULDER_HIT2_RANGE, .radius = BOULDER_HIT2_RADIUS
	},
	[MOVE_IDX_BOULDER_CHARGE] = {
		.id = BOULDER_STRONG_ID, .name = "Boulder Charge", .kind = MOVE_KIND_DASH,
		.startup = BOULDER_STRONG_STARTUP, .active = BOULDER_STRONG_ACTIVE, .recovery = BOULDER_STRONG_RECOVERY,
		.cooldown = BOULDER_STRONG_COOLDOWN, .damage = BOULDER_STRONG_DAMAGE, .kb = BOULDER_STRONG_KB,
		.upward = BOULDER_STRONG_UPWARD, .range = BOULDER_STRONG_RANGE, .radius = BOULDER_STRONG_RADIUS,
		.dash_speed = BOULDER_STRONG_DASH_SPEED, .dash_time = BOULDER_STRONG_DASH_TIME
	},
	[MOVE_IDX_BOULDER_SLAM] = {
		.id = BOULDER_SPECIAL_ID, .name = "Boulder Slam", .kind = MOVE_KIND_AOE,
		.startup = BOULDER_SPECIAL_STARTUP, .active = BOULDER_SPECIAL_ACTIVE, .recovery = BOULDER_SPECIAL_RECOVERY,
		.cooldown = BOULDER_SPECIAL_COOLDOWN, .damage = BOULDER_SPECIAL_DAMAGE, .kb = BOULDER_SPECIAL_KB,
		.upward = BOULDER_SPECIAL_UPWARD, .radius = BOULDER_SPECIAL_RADIUS, .aoe_y_offset = BOULDER_SPECIAL_Y_OFFSET
	},
	[MOVE_IDX_BOULDER_RECOVERY] = {
		.id = BOULDER_RECOVERY_ID, .name = "Boulder Rise", .kind = MOVE_KIND_RECOVERY,
		.startup = BOULDER_RECOVERY_STARTUP, .active = BOULDER_RECOVERY_ACTIVE, .recovery = BOULDER_RECOVERY_RECOVERY,
		.cooldown = BOULDER_RECOVERY_COOLDOWN, .damage = BOULDER_RECOVERY_DAMAGE, .kb = BOULDER_RECOVERY_KB,
		.upward = BOULDER_RECOVERY_UPWARD, .radius = BOULDER_RECOVERY_RADIUS,
		.rise_vel = BOULDER_RECOVERY_RISE, .lift = BOULDER_RECOVERY_LIFT,
		.drift_speed = BOULDER_RECOVERY_DRIFT, .drift_time = BOULDER_RECOVERY_DRIFT_TIME, .armored = true
	}
};

const struct move_def *move_get(enum move_index idx)
{
	if ((int)idx < 0 || idx >= MOVE_IDX_COUNT)
		return &MOVE_DEFS[0];
	return &MOVE_DEFS[idx];
}

void moves_state_reset(struct move_state *st)
{
	memset(st, 0, sizeof(*st));
	st->chain_index = -1;
}

static void normalize3_or(vec3 v, vec3 fallback)
{
	if (glm_vec3_norm2(v) < 1e-6f)
		glm_vec3_copy(fallback, v);
	if (glm_vec3_norm2(v) < 1e-6f) {
		v[0] = 0.0f; v[1] = 0.0f; v[2] = -1.0f;
	}
	glm_vec3_normalize(v);
}

void moves_aim_dir(float yaw, float pitch, vec3 out)
{
	float cp = cosf(pitch);
	out[0] = -sinf(yaw) * cp;
	out[1] = -sinf(pitch);
	out[2] = -cosf(yaw) * cp;
	normalize3_or(out, (vec3){ 0.0f, 0.0f, -1.0f });
}

void moves_move_dir_from_input(const struct input *in, float cam_yaw, vec3 out)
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

void moves_intent_from_input(const struct input *in, float cam_yaw, vec3 aim_dir,
			     struct action_intent *out)
{
	memset(out, 0, sizeof(*out));
	out->normal_pressed = input_mouse_pressed(in, MOUSE_LEFT);
	out->strong_pressed = input_mouse_pressed(in, MOUSE_RIGHT);
	out->special_pressed = input_pressed(in, KEY_E);
	out->recovery_pressed = input_pressed(in, KEY_Q);
	glm_vec3_copy(aim_dir, out->aim_dir);
	moves_move_dir_from_input(in, cam_yaw, out->move_dir);
}

bool moves_is_busy(const struct actor *a)
{
	return a && a->moves.move != NULL;
}

bool moves_is_attacking(const struct actor *a)
{
	const struct move_state *st;
	const struct move_def *m;
	if (!a || !a->moves.move)
		return false;
	st = &a->moves;
	m = st->move;
	return st->elapsed >= m->startup && st->elapsed < (m->startup + m->active);
}

bool moves_counter_active(const struct actor *a)
{
	return a && a->moves.move && a->moves.move->kind == MOVE_KIND_COUNTER && moves_is_attacking(a) && !a->moves.counter_triggered;
}

float moves_slot_cooldown(const struct actor *a, enum move_slot slot)
{
	if (!a || slot < 0 || slot >= MOVE_SLOT_COUNT)
		return 0.0f;
	return a->moves.cooldown[slot];
}

static float v3_horiz_len(vec3 v)
{
	return sqrtf(v[0] * v[0] + v[2] * v[2]);
}

static void move_hit_params(const struct move_def *m, vec3 origin, vec3 aim, const struct actor *target,
			    float *damage, float *kb, float *upward)
{
	*damage = m->damage;
	*kb = m->kb;
	*upward = m->upward;
	if (!m->has_sweetspot)
		return;
	{
		vec3 tc, to;
		float proj;
		tc[0] = target->body.pos[0];
		tc[1] = target->body.pos[1] + target->body.height * 0.55f;
		tc[2] = target->body.pos[2];
		glm_vec3_sub(tc, origin, to);
		proj = glm_vec3_dot(to, aim);
		if (proj >= m->sweet_range - 0.15f) {
			*damage = m->sweet_damage;
			*kb = m->sweet_kb;
			*upward = m->sweet_upward;
		}
	}
}

static bool move_hit_test(const struct move_def *m, vec3 origin, vec3 aim, const struct actor *target)
{
	vec3 tc, to, seg_end, closest;
	float r, t;

	tc[0] = target->body.pos[0];
	tc[1] = target->body.pos[1] + target->body.height * 0.55f;
	tc[2] = target->body.pos[2];
	glm_vec3_sub(tc, origin, to);

	/* Melee/dash: horizontal capsule + generous vertical tolerance.
	 * Camera pitch should not make a grounded swing whiff vertically. */
	if (m->kind == MOVE_KIND_MELEE || m->kind == MOVE_KIND_DASH) {
		vec3 aim_h;
		if (fabsf(tc[1] - origin[1]) > MOVE_MELEE_VERTICAL_TOLERANCE)
			return false;
		aim_h[0] = aim[0];
		aim_h[1] = 0.0f;
		aim_h[2] = aim[2];
		if (glm_vec3_norm2(aim_h) < 1e-6f)
			return false;
		glm_vec3_normalize(aim_h);
		r = m->radius * MOVE_MELEE_HIT_RADIUS_MULT + target->body.radius;
		if (m->range <= 0.0f)
			return (to[0] * to[0] + to[2] * to[2]) <= r * r;
		seg_end[0] = aim_h[0] * m->range * MOVE_MELEE_HIT_RANGE_MULT;
		seg_end[1] = 0.0f;
		seg_end[2] = aim_h[2] * m->range * MOVE_MELEE_HIT_RANGE_MULT;
		t = (to[0] * seg_end[0] + to[2] * seg_end[2]) /
		    (seg_end[0] * seg_end[0] + seg_end[2] * seg_end[2]);
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		closest[0] = to[0] - seg_end[0] * t;
		closest[1] = 0.0f;
		closest[2] = to[2] - seg_end[2] * t;
		return (closest[0] * closest[0] + closest[2] * closest[2]) <= r * r;
	}

	if (m->range > 0.0f) {
		seg_end[0] = aim[0] * m->range;
		seg_end[1] = aim[1] * m->range;
		seg_end[2] = aim[2] * m->range;
		t = glm_vec3_dot(to, seg_end);
		{
			float denom = glm_vec3_dot(seg_end, seg_end);
			t = (denom > 1e-6f) ? (t / denom) : 0.0f;
		}
		if (t < 0.0f) t = 0.0f;
		if (t > 1.0f) t = 1.0f;
		closest[0] = seg_end[0] * t;
		closest[1] = seg_end[1] * t;
		closest[2] = seg_end[2] * t;
		glm_vec3_sub(to, closest, closest);
		r = m->radius + target->body.radius;
		return glm_vec3_dot(closest, closest) <= r * r;
	}

	r = m->radius + target->body.radius;
	return glm_vec3_dot(to, to) <= r * r;
}

/* Pick the target closest to aim inside a forward cone and max distance. */
static struct actor *find_assist_target(const struct move_world *w, const struct actor *a,
					vec3 aim, float max_dist, float cone_cos)
{
	struct actor *best = NULL;
	vec3 origin, aim_n, tc, to;
	float best_dot = -2.0f;
	int i;

	if (!w || !a || !a->alive)
		return NULL;
	actor_center(a, origin);
	glm_vec3_copy(aim, aim_n);
	normalize3_or(aim_n, (vec3){ sinf(a->facing), 0.0f, cosf(a->facing) });
	for (i = 0; i < w->actor_count; i++) {
		struct actor *t = w->actors[i];
		float dist, dot;
		if (!t || t == a || !t->alive)
			continue;
		tc[0] = t->body.pos[0];
		tc[1] = t->body.pos[1] + t->body.height * 0.55f;
		tc[2] = t->body.pos[2];
		glm_vec3_sub(tc, origin, to);
		dist = glm_vec3_norm(to);
		if (dist < 1e-4f || dist > max_dist)
			continue;
		dot = glm_vec3_dot(to, aim_n) / dist;
		if (dot < cone_cos)
			continue;
		if (dot > best_dot) {
			best_dot = dot;
			best = t;
		}
	}
	return best;
}

bool moves_melee_target_in_range(const struct move_world *w, const struct actor *a, vec3 aim_dir)
{
	const struct character_def *def;
	vec3 aim, origin;
	int i, step;

	if (!w || !a || !a->alive)
		return false;
	def = character_get(a->kind);
	glm_vec3_copy(aim_dir, aim);
	normalize3_or(aim, (vec3){ sinf(a->facing), 0.0f, cosf(a->facing) });
	if (a->body.grounded) {
		aim[1] = 0.0f;
		if (glm_vec3_norm2(aim) > 1e-6f)
			glm_vec3_normalize(aim);
	}
	actor_center(a, origin);
	for (i = 0; i < w->actor_count; i++) {
		const struct actor *t = w->actors[i];
		if (!t || t == a || !t->alive)
			continue;
		for (step = 0; step < def->normal_count; step++) {
			const struct move_def *m = character_normal_move(def, step);
			if (m && (m->kind == MOVE_KIND_MELEE || m->kind == MOVE_KIND_DASH) &&
			    move_hit_test(m, origin, aim, t))
				return true;
		}
		for (enum move_slot slot = MOVE_SLOT_STRONG; slot <= MOVE_SLOT_SPECIAL; slot++) {
			const struct move_def *m = character_slot_move(def, slot, 0);
			if (m && (m->kind == MOVE_KIND_MELEE || m->kind == MOVE_KIND_DASH) &&
			    move_hit_test(m, origin, aim, t))
				return true;
		}
	}
	return false;
}

enum combat_hit_result moves_apply_hit(struct actor *attacker, struct actor *target,
				       vec3 dir, float upward, float damage,
				       float kb, int move_id)
{
	vec3 ndir;
	enum combat_hit_result res;
	float kbg;

	if (!attacker || !target || !target->alive || target == attacker)
		return COMBAT_HIT_NONE;
	if (combat_is_intangible(&target->combat))
		return COMBAT_HIT_NONE;

	if (moves_counter_active(target) && target->moves.move) {
		const struct move_def *cm = target->moves.move;
		vec3 ret = { -dir[0], -dir[1], -dir[2] };
		target->moves.counter_triggered = true;
		target->moves.move = NULL;
		target->moves.armor_timer = 0.0f;
		normalize3_or(ret, (vec3){ sinf(target->facing), 0.0f, cosf(target->facing) });
		kbg = COMBAT_KBG_BASE + cm->damage * COMBAT_KBG_PER_DAMAGE;
		if (kbg > COMBAT_KBG_MAX) kbg = COMBAT_KBG_MAX;
		res = combat_apply_hit(&attacker->combat, &attacker->body, &attacker->damage_pct,
				       attacker->kb_weight, ret, cm->upward, cm->damage, cm->kb, kbg, cm->id);
		if (res == COMBAT_HIT_LANDED)
			attacker->hit_flash = HIT_FLASH_TIME;
		return COMBAT_HIT_NONE;
	}

	if (target->moves.armor_timer > 0.0f && !target->combat.grabbed)
		return COMBAT_HIT_NONE;

	glm_vec3_copy(dir, ndir);
	normalize3_or(ndir, (vec3){ 0.0f, 0.0f, 1.0f });
	kbg = COMBAT_KBG_BASE + damage * COMBAT_KBG_PER_DAMAGE;
	if (kbg > COMBAT_KBG_MAX) kbg = COMBAT_KBG_MAX;
	res = combat_apply_hit(&target->combat, &target->body, &target->damage_pct,
			       target->kb_weight, ndir, upward, damage, kb, kbg, move_id);
	if (res == COMBAT_HIT_LANDED) {
		target->hit_flash = HIT_FLASH_TIME;
		if (target->body.ledge_hanging || target->body.ledge_climbing) {
			target->body.ledge_hanging = false;
			target->body.ledge_climbing = false;
			target->body.ledge_cooldown = LEDGE_GRAB_COOLDOWN;
		}
	}
	return res;
}

bool moves_counter_reflect(struct actor *target, vec3 vel)
{
	if (!moves_counter_active(target))
		return false;
	target->moves.counter_triggered = true;
	target->moves.move = NULL;
	target->moves.armor_timer = 0.0f;
	glm_vec3_scale(vel, -MOVE_PROJECTILE_REFLECT_MULT, vel);
	return true;
}

static void start_runtime(struct actor *a, struct move_state *st, const struct move_def *m, vec3 aim, vec3 steer_dir)
{
	glm_vec3_copy(aim, st->aim_dir);
	a->facing = atan2f(aim[0], aim[2]);
	st->dash_timer = m->dash_time;
	glm_vec3_copy(aim, st->dash_dir);
	st->dash_dir[1] = 0.0f;
	if (glm_vec3_norm2(st->dash_dir) < 1e-6f) {
		st->dash_dir[0] = sinf(a->facing);
		st->dash_dir[2] = cosf(a->facing);
	}
	glm_vec3_normalize(st->dash_dir);
	st->drift_timer = m->drift_time;
	glm_vec3_zero(st->drift_dir);
	if (steer_dir && v3_horiz_len(steer_dir) > 0.05f) {
		st->drift_dir[0] = steer_dir[0];
		st->drift_dir[2] = steer_dir[2];
		glm_vec3_normalize(st->drift_dir);
	} else {
		st->drift_dir[0] = st->dash_dir[0];
		st->drift_dir[2] = st->dash_dir[2];
	}
	st->armor_timer = (m->armored && m->kind == MOVE_KIND_RECOVERY) ? (m->startup + m->active) : 0.0f;
	if (m->kind == MOVE_KIND_RECOVERY) {
		/* Full 3D recovery: vertical impulse + horizontal drift toward chosen direction. */
		a->body.vel[1] = m->rise_vel;
		a->body.grounded = false;
		a->body.ledge_hanging = false;
		a->body.ledge_climbing = false;
		a->combat.air_dodge_used = true; /* consume air dodge state to prevent abuse */
		st->air_recovery_used = true;
		if (m->drift_speed > 0.0f && v3_horiz_len(st->drift_dir) > 0.01f) {
			a->body.vel[0] = st->drift_dir[0] * m->drift_speed * 0.35f;
			a->body.vel[2] = st->drift_dir[2] * m->drift_speed * 0.35f;
		}
	}
	if (m->kind == MOVE_KIND_DASH) {
		a->body.vel[0] = st->dash_dir[0] * m->dash_speed;
		a->body.vel[2] = st->dash_dir[2] * m->dash_speed;
	}
	if (m->kind == MOVE_KIND_MELEE || m->kind == MOVE_KIND_DASH || m->kind == MOVE_KIND_AOE || m->kind == MOVE_KIND_RECOVERY) {
		combat_note_air_attack(&a->combat);
	}
}

bool moves_start(struct move_world *w, struct actor *a, enum move_slot slot,
		 vec3 aim_dir, vec3 steer_dir)
{
	const struct character_def *def;
	const struct move_def *m;
	struct move_state *st;
	int chain = 0;
	vec3 aim;

	if (!a || !a->alive)
		return false;
	if (a->combat.grabbed || a->grab_target || a->combat.grab_startup > 0.0f ||
	    a->combat.grab_hold > 0.0f || a->combat.grab_recovery > 0.0f)
		return false;
	if (!combat_can_act(&a->combat))
		return false;
	st = &a->moves;
	if (st->move)
		return false;
	if (slot < 0 || slot >= MOVE_SLOT_COUNT)
		return false;
	if (st->cooldown[slot] > 0.0f)
		return false;
	if (slot == MOVE_SLOT_RECOVERY && st->air_recovery_used && !a->body.grounded)
		return false;

	def = character_get(a->kind);
	if (slot == MOVE_SLOT_NORMAL) {
		if (st->chain_timer > 0.0f && st->chain_index >= 0)
			chain = (st->chain_index + 1) % def->normal_count;
		else
			chain = 0;
		m = character_normal_move(def, chain);
	} else {
		m = character_slot_move(def, slot, 0);
		chain = 0;
	}
	if (!m)
		return false;

	glm_vec3_copy(aim_dir, aim);
	normalize3_or(aim, (vec3){ sinf(a->facing), 0.0f, cosf(a->facing) });

	/* Shared 3D assist for players and bots. Grounded melee/dash attacks
	 * use horizontal aim; airborne melee keeps full 3D aim. */
	if (m->kind == MOVE_KIND_MELEE || m->kind == MOVE_KIND_DASH) {
		bool horizontal = a->body.grounded || m->kind == MOVE_KIND_DASH;
		if (horizontal) {
			aim[1] = 0.0f;
			normalize3_or(aim, (vec3){ sinf(a->facing), 0.0f, cosf(a->facing) });
		}
		if (w) {
			float max_dist = m->range * MOVE_MELEE_HIT_RANGE_MULT + MOVE_MELEE_ASSIST_RANGE_PAD;
			struct actor *target = find_assist_target(w, a, aim, max_dist,
								  MOVE_MELEE_ASSIST_CONE_COS);
			if (target) {
				vec3 origin, tc, to, blended;
				actor_center(a, origin);
				tc[0] = target->body.pos[0];
				tc[1] = target->body.pos[1] + target->body.height * 0.55f;
				tc[2] = target->body.pos[2];
				glm_vec3_sub(tc, origin, to);
				if (horizontal)
					to[1] = 0.0f;
				normalize3_or(to, aim);
				blended[0] = aim[0] * (1.0f - MOVE_MELEE_ASSIST_STRENGTH) + to[0] * MOVE_MELEE_ASSIST_STRENGTH;
				blended[1] = aim[1] * (1.0f - MOVE_MELEE_ASSIST_STRENGTH) + to[1] * MOVE_MELEE_ASSIST_STRENGTH;
				blended[2] = aim[2] * (1.0f - MOVE_MELEE_ASSIST_STRENGTH) + to[2] * MOVE_MELEE_ASSIST_STRENGTH;
				glm_vec3_normalize(blended);
				glm_vec3_copy(blended, aim);
			}
		}
	} else if (m->kind == MOVE_KIND_PROJECTILE && w) {
		struct actor *target = find_assist_target(w, a, aim, MOVE_PROJECTILE_ASSIST_RANGE,
							  MOVE_PROJECTILE_ASSIST_CONE_COS);
		if (target) {
			vec3 origin, tc, to, blended;
			actor_center(a, origin);
			tc[0] = target->body.pos[0];
			tc[1] = target->body.pos[1] + target->body.height * 0.55f;
			tc[2] = target->body.pos[2];
			glm_vec3_sub(tc, origin, to);
			normalize3_or(to, aim);
			blended[0] = aim[0] * (1.0f - MOVE_PROJECTILE_ASSIST_STRENGTH) + to[0] * MOVE_PROJECTILE_ASSIST_STRENGTH;
			blended[1] = aim[1] * (1.0f - MOVE_PROJECTILE_ASSIST_STRENGTH) + to[1] * MOVE_PROJECTILE_ASSIST_STRENGTH;
			blended[2] = aim[2] * (1.0f - MOVE_PROJECTILE_ASSIST_STRENGTH) + to[2] * MOVE_PROJECTILE_ASSIST_STRENGTH;
			glm_vec3_normalize(blended);
			glm_vec3_copy(blended, aim);
		}
	}

	/* reset per-move runtime but preserve cooldowns/chain state */
	{
		float cooldowns[MOVE_SLOT_COUNT];
		bool air_recovery_used = st->air_recovery_used;
		memcpy(cooldowns, st->cooldown, sizeof(cooldowns));
		memset(st, 0, sizeof(*st));
		memcpy(st->cooldown, cooldowns, sizeof(cooldowns));
		st->air_recovery_used = air_recovery_used;
		st->move = m;
		st->slot = slot;
		st->chain_index = chain;
		st->anim_timer = m->startup + m->active + m->recovery;
		st->anim_step = chain;
		glm_vec3_copy(aim, st->aim_dir);
	}
	start_runtime(a, st, m, aim, steer_dir);
	return true;
}

bool moves_handle_intent(struct move_world *w, struct actor *a,
			 const struct action_intent *intent, bool can_act)
{
	enum move_slot slot;
	if (!w || !a || !intent)
		return false;
	if (!a->alive)
		return false;
	if (moves_is_busy(a))
		return false;
	if (!can_act)
		return false;

	slot = MOVE_SLOT_COUNT;
	if (intent->recovery_pressed)
		slot = MOVE_SLOT_RECOVERY;
	else if (intent->special_pressed)
		slot = MOVE_SLOT_SPECIAL;
	else if (intent->strong_pressed)
		slot = MOVE_SLOT_STRONG;
	else if (intent->normal_pressed)
		slot = MOVE_SLOT_NORMAL;
	if (slot == MOVE_SLOT_COUNT)
		return false;
	return moves_start(w, a, slot, (float *)intent->aim_dir, (float *)intent->move_dir);
}

static void spawn_projectile_for_move(struct move_world *w, struct actor *a, const struct move_def *m)
{
	vec3 origin, dir;
	enum projectile_kind kind;

	if (!w || !w->projectiles || !a || !m)
		return;
	actor_center(a, origin);
	glm_vec3_copy(a->moves.aim_dir, dir);
	normalize3_or(dir, (vec3){ sinf(a->facing), 0.0f, cosf(a->facing) });
	origin[0] += dir[0] * MOVE_SPAWN_FORWARD;
	origin[1] += dir[1] * MOVE_SPAWN_FORWARD * 0.3f;
	origin[2] += dir[2] * MOVE_SPAWN_FORWARD;
	kind = (m->id == ROOK_SPECIAL_ID) ? PROJECTILE_ORB : PROJECTILE_BOLT;
	projectile_spawn(w->projectiles, a, kind, origin, dir, m->proj_speed,
			 m->proj_life, m->proj_radius, m->damage, m->kb, m->upward,
			 m->proj_gravity, m->proj_bounces, m->proj_bounce_damp, m->id);
}

static void apply_move_hits(struct move_world *w, struct actor *a, const struct move_def *m)
{
	int i;
	vec3 origin, aim;
	uint32_t mask = 1u;

	if (!w || !a || !m)
		return;
	actor_center(a, origin);
	glm_vec3_copy(a->moves.aim_dir, aim);
	normalize3_or(aim, (vec3){ sinf(a->facing), 0.0f, cosf(a->facing) });
	if (m->kind == MOVE_KIND_AOE)
		origin[1] += m->aoe_y_offset;

	for (i = 0; i < w->actor_count; i++) {
		struct actor *t = w->actors[i];
		float damage, kb, upward;
		vec3 hit_dir;
		if (!t || t == a || !t->alive)
			continue;
		if (a->moves.hit_mask & (mask << i))
			continue;
		if (!move_hit_test(m, origin, aim, t))
			continue;
		move_hit_params(m, origin, aim, t, &damage, &kb, &upward);
		glm_vec3_copy(aim, hit_dir);
		if (m->kind == MOVE_KIND_AOE || m->range <= 0.0f) {
			glm_vec3_sub((vec3){ t->body.pos[0], t->body.pos[1] + t->body.height * 0.5f, t->body.pos[2] }, origin, hit_dir);
			hit_dir[1] = 0.0f;
			if (glm_vec3_norm2(hit_dir) < 1e-6f) glm_vec3_copy(aim, hit_dir);
		}
		normalize3_or(hit_dir, aim);
		(void)moves_apply_hit(a, t, hit_dir, upward, damage, kb, m->id);
		a->moves.hit_mask |= (mask << i);
	}
}

void moves_advance(struct move_world *w, struct actor *a, vec3 steer_dir, float dt)
{
	struct move_state *st;
	const struct move_def *m;
	float prev, total, end;
	bool was_active, now_active;

	if (!a)
		return;
	st = &a->moves;
	for (int i = 0; i < MOVE_SLOT_COUNT; i++) {
		if (st->cooldown[i] > 0.0f) {
			st->cooldown[i] -= dt;
			if (st->cooldown[i] < 0.0f) st->cooldown[i] = 0.0f;
		}
	}
	if (st->chain_timer > 0.0f) {
		st->chain_timer -= dt;
		if (st->chain_timer <= 0.0f) {
			st->chain_timer = 0.0f;
			st->chain_index = -1;
		}
	}
	if (st->anim_timer > 0.0f) {
		st->anim_timer -= dt;
		if (st->anim_timer < 0.0f) st->anim_timer = 0.0f;
	}
	if (a->body.grounded || a->body.ledge_hanging || a->body.ledge_climbing)
		st->air_recovery_used = false;
	if (st->armor_timer > 0.0f) {
		st->armor_timer -= dt;
		if (st->armor_timer < 0.0f) st->armor_timer = 0.0f;
	}
	m = st->move;
	if (!m)
		return;
	if (!a->alive) {
		st->move = NULL;
		return;
	}

	prev = st->elapsed;
	st->elapsed += dt;
	total = m->startup + m->active;
	end = total + m->recovery;
	was_active = (prev >= m->startup && prev < total);
	now_active = (st->elapsed >= m->startup && st->elapsed < total);

	/* Movement during active window. */
	if (now_active && m->kind == MOVE_KIND_DASH) {
		if (st->dash_timer > 0.0f) {
			a->body.vel[0] = st->dash_dir[0] * m->dash_speed;
			a->body.vel[2] = st->dash_dir[2] * m->dash_speed;
			st->dash_timer -= dt;
			if (st->dash_timer < 0.0f) st->dash_timer = 0.0f;
		}
	}
	if (now_active && m->kind == MOVE_KIND_RECOVERY) {
		if (st->drift_timer > 0.0f) {
			vec3 d = { 0.0f, 0.0f, 0.0f };
			if (steer_dir && v3_horiz_len(steer_dir) > 0.05f) {
				d[0] = steer_dir[0]; d[2] = steer_dir[2];
				glm_vec3_normalize(d);
				glm_vec3_copy(d, st->drift_dir);
			} else {
				glm_vec3_copy(st->drift_dir, d);
			}
			if (v3_horiz_len(d) > 0.01f) {
				a->body.vel[0] += (d[0] * m->drift_speed - a->body.vel[0]) * fminf(1.0f, dt * 6.0f);
				a->body.vel[2] += (d[2] * m->drift_speed - a->body.vel[2]) * fminf(1.0f, dt * 6.0f);
			}
			if (m->lift > 0.0f)
				a->body.vel[1] += m->lift;
			st->drift_timer -= dt;
			if (st->drift_timer < 0.0f) st->drift_timer = 0.0f;
		}
	}

	/* Fire projectiles at active start. */
	if (!st->fired && prev < m->startup && st->elapsed >= m->startup && m->kind == MOVE_KIND_PROJECTILE) {
		spawn_projectile_for_move(w, a, m);
		st->fired = true;
	}

	/* Apply active hits once per target. */
	if (now_active && (m->kind == MOVE_KIND_MELEE || m->kind == MOVE_KIND_DASH || m->kind == MOVE_KIND_AOE || m->kind == MOVE_KIND_RECOVERY)) {
		apply_move_hits(w, a, m);
		(void)was_active;
	}

	/* End move. */
	if (st->elapsed >= end) {
		enum move_slot slot = st->slot;
		int chain_index = st->chain_index;
		const struct character_def *def = character_get(a->kind);
		st->cooldown[slot] = m->cooldown;
		st->move = NULL;
		st->hit_mask = 0;
		st->fired = false;
		st->counter_triggered = false;
		st->armor_timer = 0.0f;
		st->dash_timer = 0.0f;
		if (slot == MOVE_SLOT_NORMAL) {
			st->chain_index = chain_index;
			st->chain_timer = def->normal_window;
		} else {
			st->chain_index = -1;
			st->chain_timer = 0.0f;
		}
	}
}
