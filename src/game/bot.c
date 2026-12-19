#include "game/bot.h"

#include <math.h>
#include <string.h>

#include "config.h"
#include "game/actor.h"
#include "game/character.h"
#include "game/level.h"

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

float bot_skill01(int ai_level)
{
	if (ai_level < 1) ai_level = 1;
	if (ai_level > 5) ai_level = 5;
	return (float)(ai_level - 1) / 4.0f;
}

const char *bot_archetype_name(enum bot_archetype a)
{
	switch (a) {
	case BOT_ARCH_RUSHDOWN: return "rush";
	case BOT_ARCH_ZONER: return "zone";
	case BOT_ARCH_DEFENSIVE: return "def";
	case BOT_ARCH_UNPREDICTABLE: return "wild";
	default: return "?";
	}
}

static float frand(struct rng *r, float lo, float hi) { return rng_float(r, lo, hi); }

void bot_cmd_to_input(const struct bot_cmd *cmd, struct input *in)
{
	memset(in, 0, sizeof(*in));
	in->keys[KEY_W] = cmd->move_fwd > 0.2f;
	in->keys[KEY_S] = cmd->move_fwd < -0.2f;
	in->keys[KEY_D] = cmd->move_side > 0.2f;
	in->keys[KEY_A] = cmd->move_side < -0.2f;
	in->keys[KEY_SPACE] = cmd->jump_held || cmd->jump_pressed;
	in->keys[KEY_F] = cmd->shield_held || cmd->shield_pressed;
	in->prev_keys[KEY_F] = !cmd->shield_pressed;
	in->prev_keys[KEY_W] = in->keys[KEY_W];
	in->prev_keys[KEY_S] = in->keys[KEY_S];
	in->prev_keys[KEY_A] = in->keys[KEY_A];
	in->prev_keys[KEY_D] = in->keys[KEY_D];
	in->captured = true;
}

void bot_cmd_to_intent(const struct bot_cmd *cmd, struct action_intent *intent)
{
	memset(intent, 0, sizeof(*intent));
	intent->normal_pressed = cmd->normal_pressed;
	intent->strong_pressed = cmd->strong_pressed;
	intent->special_pressed = cmd->special_pressed;
	intent->recovery_pressed = cmd->recovery_pressed;
	moves_aim_dir(cmd->look_yaw, cmd->look_pitch, intent->aim_dir);
	{
		float sf = sinf(cmd->look_yaw);
		float cf = cosf(cmd->look_yaw);
		intent->move_dir[0] = -sf * cmd->move_fwd + cf * cmd->move_side;
		intent->move_dir[1] = 0.0f;
		intent->move_dir[2] = -cf * cmd->move_fwd - sf * cmd->move_side;
		if (glm_vec3_norm2(intent->move_dir) > 1e-6f)
			glm_vec3_normalize(intent->move_dir);
	}
}

static void pick_traits(struct bot_brain *b, int ai_level)
{
	float s = bot_skill01(ai_level);
	struct bot_traits *t = &b->traits;
	memset(t, 0, sizeof(*t));
	t->archetype = (enum bot_archetype)(rng_u32(&b->rng) % BOT_ARCH_COUNT);
	t->preferred_range = 4.0f;
	t->aggression = 0.5f;
	t->patience = 0.5f;
	t->jumpiness = 0.35f;
	t->ledge_affinity = 0.4f;
	t->edge_risk = 0.35f;
	t->reaction_speed = 0.45f + s * 0.45f;
	t->mechanical_consistency = 0.45f + s * 0.5f;

	switch (t->archetype) {
	case BOT_ARCH_RUSHDOWN:
		t->preferred_range = 2.6f; t->aggression = 0.82f; t->patience = 0.25f;
		t->jumpiness = 0.55f; t->ledge_affinity = 0.55f; t->edge_risk = 0.58f;
		break;
	case BOT_ARCH_ZONER:
		t->preferred_range = 7.5f; t->aggression = 0.35f; t->patience = 0.75f;
		t->jumpiness = 0.25f; t->ledge_affinity = 0.35f; t->edge_risk = 0.25f;
		break;
	case BOT_ARCH_DEFENSIVE:
		t->preferred_range = 5.0f; t->aggression = 0.38f; t->patience = 0.82f;
		t->jumpiness = 0.20f; t->ledge_affinity = 0.50f; t->edge_risk = 0.22f;
		break;
	case BOT_ARCH_UNPREDICTABLE:
		t->preferred_range = frand(&b->rng, 2.5f, 8.5f); t->aggression = frand(&b->rng, 0.25f, 0.85f);
		t->patience = frand(&b->rng, 0.2f, 0.85f); t->jumpiness = frand(&b->rng, 0.15f, 0.75f);
		t->ledge_affinity = frand(&b->rng, 0.2f, 0.8f); t->edge_risk = frand(&b->rng, 0.15f, 0.75f);
		break;
	default: break;
	}
	t->aggression = clampf(t->aggression + frand(&b->rng, -0.08f, 0.08f), 0.05f, 0.95f);
	t->patience = clampf(t->patience + frand(&b->rng, -0.08f, 0.08f), 0.05f, 0.95f);
	t->preferred_range = clampf(t->preferred_range + frand(&b->rng, -0.6f, 0.6f), 2.0f, 10.0f);
	t->reaction_speed = clampf(t->reaction_speed + frand(&b->rng, -0.05f, 0.05f), 0.1f, 1.0f);
	t->mechanical_consistency = clampf(t->mechanical_consistency + frand(&b->rng, -0.05f, 0.05f), 0.1f, 1.0f);
}

void bot_brain_reset(struct bot_brain *b, unsigned int seed, int ai_level)
{
	memset(b, 0, sizeof(*b));
	rng_seed(&b->rng, (uint64_t)seed * 1099511628211ULL + 1469598103934665603ULL);
	pick_traits(b, ai_level);
	b->initialized = true;
	b->confidence = 0.0f;
	b->seen_timer = 999.0f;
	b->composure = 1.0f;
	b->strafe_dir = (rng_u32(&b->rng) & 1) ? 1.0f : -1.0f;
	b->aim_yaw = frand(&b->rng, -3.14159f, 3.14159f);
	b->plan = BOT_PLAN_SPACE;
	b->think_timer = frand(&b->rng, 0.0f, 0.15f);
}

static bool has_los(const struct level *level, vec3 origin, vec3 target)
{
	vec3 dir; float dist, wall;
	glm_vec3_sub(target, origin, dir);
	dist = glm_vec3_norm(dir);
	if (dist <= 0.001f) return true;
	glm_vec3_scale(dir, 1.0f / dist, dir);
	wall = level_ray_distance(level, origin, dir, dist, 0.0f);
	return wall >= dist - 0.05f;
}

bool bot_ground_ahead_check(const struct level *level, const struct actor *bot, vec3 dir, float dist)
{
	vec3 probe, minv, maxv;
	int bi;
	glm_vec3_copy((float *)bot->body.pos, probe);
	probe[0] += dir[0] * dist;
	probe[2] += dir[2] * dist;
	probe[1] += 0.2f;
	minv[0] = probe[0] - bot->body.radius; minv[1] = probe[1] - 1.5f; minv[2] = probe[2] - bot->body.radius;
	maxv[0] = probe[0] + bot->body.radius; maxv[1] = probe[1] + 0.1f; maxv[2] = probe[2] + bot->body.radius;
	for (bi = 0; bi < level->count; bi++) {
		const struct box *bx = &level->boxes[bi];
		if (minv[0] < bx->max[0] && maxv[0] > bx->min[0] && minv[1] < bx->max[1] && maxv[1] > bx->min[1] && minv[2] < bx->max[2] && maxv[2] > bx->min[2])
			return true;
	}
	return false;
}

static float edge_dist_xz(vec3 pos)
{
	float ex = RING_OUT_X - fabsf(pos[0]);
	float ez = RING_OUT_Z - fabsf(pos[2]);
	return ex < ez ? ex : ez;
}

static void to_center(vec3 pos, vec3 out)
{
	out[0] = -pos[0]; out[1] = 0.0f; out[2] = -pos[2];
	if (glm_vec3_norm2(out) > 0.0001f) glm_vec3_normalize(out);
	else { out[0] = 0.0f; out[2] = 1.0f; }
}

static bool in_fov(const struct bot_brain *b, const struct actor *self, const float *target_pos)
{
	vec3 to; float d, yaw, dy;
	glm_vec3_sub((float *)target_pos, (float *)self->body.pos, to);
	to[1] = 0.0f; d = glm_vec3_norm(to);
	if (d < 0.001f) return true;
	yaw = atan2f(to[0], to[2]);
	dy = yaw - b->aim_yaw;
	while (dy > 3.14159265f) dy -= 6.2831853f;
	while (dy < -3.14159265f) dy += 6.2831853f;
	return fabsf(dy) < 1.05f;
}

void bot_brain_update(struct bot_brain *b, const struct actor *self, const struct actor *target,
		      const struct level *level, float dt, int ai_level, int bot_index)
{
	float s = bot_skill01(ai_level);
	vec3 self_eye, target_eye, to, to2, dir;
	float d;
	bool los = false;
	float edge_self, edge_tgt;
	float react_base;

	(void)bot_index;
	if (!b->initialized) {
		bot_brain_reset(b, (unsigned int)(bot_index * 101 + ai_level * 13 + 7), ai_level);
		glm_vec3_sub((float *)target->body.pos, (float *)self->body.pos, to);
		b->aim_yaw = atan2f(-to[0], -to[2]);
		glm_vec3_copy((float *)target->body.pos, b->obs_pos);
		glm_vec3_copy((float *)target->body.pos, b->last_seen_pos);
	}

	b->think_timer -= dt; b->plan_timer -= dt; b->commit_timer -= dt; b->strafe_timer -= dt; b->hesitate_timer -= dt;
	b->aim_noise_timer -= dt; b->react_timer -= dt; b->decision_hold_timer -= dt; b->shield_timer -= dt;
	b->shield_cooldown -= dt; b->tech_delay_timer -= dt; b->grab_cooldown -= dt; b->throw_timer -= dt; b->recovery_cooldown -= dt;
	if (b->think_timer < 0.0f) b->think_timer = 0.0f;
	if (b->plan_timer < 0.0f) b->plan_timer = 0.0f;
	if (b->commit_timer < 0.0f) b->commit_timer = 0.0f;
	if (b->strafe_timer < 0.0f) b->strafe_timer = 0.0f;
	if (b->hesitate_timer < 0.0f) b->hesitate_timer = 0.0f;
	if (b->aim_noise_timer < 0.0f) b->aim_noise_timer = 0.0f;
	if (b->react_timer < 0.0f) b->react_timer = 0.0f;
	if (b->decision_hold_timer < 0.0f) b->decision_hold_timer = 0.0f;
	if (b->shield_timer < 0.0f) b->shield_timer = 0.0f;
	if (b->shield_cooldown < 0.0f) b->shield_cooldown = 0.0f;
	if (b->tech_delay_timer < 0.0f) b->tech_delay_timer = 0.0f;
	if (b->grab_cooldown < 0.0f) b->grab_cooldown = 0.0f;
	if (b->throw_timer < 0.0f) b->throw_timer = 0.0f;
	if (b->recovery_cooldown < 0.0f) b->recovery_cooldown = 0.0f;

	b->stress *= expf(-0.45f * dt);
	if (self->damage_pct > b->last_damage_pct + 0.5f) {
		float hit = (self->damage_pct - b->last_damage_pct);
		b->stress = clampf(b->stress + hit * 0.012f + 0.08f, 0.0f, 1.0f);
		b->composure = clampf(b->composure - hit * 0.004f - 0.03f, 0.0f, 1.0f);
	}
	b->last_damage_pct = self->damage_pct;
	b->composure = clampf(b->composure + dt * (0.05f + s * 0.10f) * (1.0f - b->stress * 0.5f), 0.0f, 1.0f);
	if (ai_level >= 5) b->composure = clampf(b->composure + dt * 0.08f, 0.25f, 1.0f);

	self_eye[0] = self->body.pos[0]; self_eye[1] = self->body.pos[1] + self->body.height * 0.6f; self_eye[2] = self->body.pos[2];
	target_eye[0] = target->body.pos[0]; target_eye[1] = target->body.pos[1] + target->body.height * 0.55f; target_eye[2] = target->body.pos[2];
	glm_vec3_sub((float *)target->body.pos, (float *)self->body.pos, to);
	to2[0]=to[0]; to2[1]=0.0f; to2[2]=to[2];
	d = glm_vec3_norm(to2);
	if (d > 0.0001f) { dir[0]=to2[0]/d; dir[1]=0; dir[2]=to2[2]/d; }
	else { dir[0]=sinf(self->facing); dir[1]=0; dir[2]=cosf(self->facing); }

	b->sees_target = false;
	if (target->alive) {
		bool fov = in_fov(b, self, target->body.pos);
		bool range_ok = d < BOT_VISION_RANGE;
		los = has_los(level, self_eye, target_eye);
		if (range_ok && los && (fov || d < 3.0f || b->seen_timer < 0.2f))
			b->sees_target = true;
	}
	if (b->sees_target) {
		b->seen_timer = 0.0f;
		b->confidence = clampf(b->confidence + dt * (2.2f + s * 1.5f), 0.0f, 1.0f);
		{
			float track = 1.0f - expf(-(3.5f + s * 5.0f) * dt);
			b->obs_pos[0] += (target->body.pos[0] - b->obs_pos[0]) * track;
			b->obs_pos[1] += (target->body.pos[1] - b->obs_pos[1]) * track;
			b->obs_pos[2] += (target->body.pos[2] - b->obs_pos[2]) * track;
			b->obs_vel[0] += (target->body.vel[0] - b->obs_vel[0]) * track;
			b->obs_vel[1] += (target->body.vel[1] - b->obs_vel[1]) * track;
			b->obs_vel[2] += (target->body.vel[2] - b->obs_vel[2]) * track;
		}
		glm_vec3_copy((float *)target->body.pos, b->last_seen_pos);
		glm_vec3_copy((float *)target->body.vel, b->last_seen_vel);
		b->obs_dist = d;
		b->obs_target_pct = target->damage_pct;
		b->obs_self_pct = self->damage_pct;
	} else {
		b->seen_timer += dt;
		b->confidence = clampf(b->confidence - dt * (0.55f + (1.0f - s) * 0.35f), 0.0f, 1.0f);
		if (b->seen_timer < 1.5f) {
			float track = 1.0f - expf(-1.5f * dt);
			b->obs_pos[0] += (b->last_seen_pos[0] - b->obs_pos[0]) * track;
			b->obs_pos[2] += (b->last_seen_pos[2] - b->obs_pos[2]) * track;
			b->obs_vel[0] *= expf(-2.0f * dt);
			b->obs_vel[2] *= expf(-2.0f * dt);
		}
	}
	b->obs_self_pct = self->damage_pct;
	if (target->alive && b->sees_target) b->obs_target_pct = target->damage_pct;

	edge_self = edge_dist_xz((float *)self->body.pos);
	edge_tgt = edge_dist_xz((float *)target->body.pos);
	b->self_edge_dist = edge_self;
	b->target_edge_dist = edge_tgt;
	b->self_near_edge = edge_self < 6.0f;
	b->target_near_edge = edge_tgt < 6.5f;

	{
		float dy = target->body.pos[1] - b->last_target_y;
		b->last_target_dy = dy / fmaxf(dt, 0.001f);
		b->last_target_y = target->body.pos[1];
	}
	react_base = lerpf(BOT_REACT_MAX, BOT_REACT_MIN, b->traits.reaction_speed * (0.5f + s * 0.5f));
	react_base += (1.0f - b->composure) * 0.10f;
	if (ai_level >= 5) react_base = fminf(react_base, 0.16f);
	if (ai_level <= 1) react_base = fmaxf(react_base, 0.28f);
	if (b->react_timer <= 0.0f) {
		b->reacted_jump = (b->sees_target && b->last_target_dy > 3.0f);
		b->reacted_attack = (b->sees_target && (target->moves.move != NULL || target->combat.grab_startup > 0.0f));
		b->reacted_edge_danger = b->self_near_edge;
		b->react_timer = react_base * frand(&b->rng, 0.8f, 1.25f);
	}

	if (b->aim_noise_timer <= 0.0f) {
		float mag = (1.0f - b->traits.mechanical_consistency) * 0.55f + (1.0f - b->composure) * 0.25f;
		if (ai_level >= 5) mag *= 0.25f;
		b->aim_noise[0] = frand(&b->rng, -mag, mag);
		b->aim_noise[1] = frand(&b->rng, -mag, mag) * 0.35f;
		b->aim_noise[2] = frand(&b->rng, -mag, mag);
		b->aim_noise_timer = lerpf(0.35f, 0.12f, s) + frand(&b->rng, 0.0f, 0.12f);
	}

	/* 3D aim toward observed target with AI-scaled turn rate and inaccuracy. */
	{
		vec3 aim_target, aim_dir;
		float desired_yaw, desired_pitch, dyaw, dpitch, max_turn, turn_rate;
		glm_vec3_copy(b->obs_pos, aim_target);
		aim_target[1] += target->body.height * 0.55f;
		aim_target[0] += b->obs_vel[0] * clampf(d * 0.03f, 0.0f, 0.35f) * s;
		aim_target[2] += b->obs_vel[2] * clampf(d * 0.03f, 0.0f, 0.35f) * s;
		aim_target[0] += b->aim_noise[0];
		aim_target[1] += b->aim_noise[1];
		aim_target[2] += b->aim_noise[2];
		glm_vec3_sub(aim_target, self_eye, aim_dir);
		if (glm_vec3_norm2(aim_dir) < 0.0001f) { aim_dir[0]=dir[0]; aim_dir[1]=0; aim_dir[2]=dir[2]; }
		desired_yaw = atan2f(-aim_dir[0], -aim_dir[2]);
		desired_pitch = asinf(clampf(-aim_dir[1] / fmaxf(glm_vec3_norm(aim_dir), 0.001f), -1.0f, 1.0f));
		desired_pitch = clampf(desired_pitch, -1.2f, 1.2f);
		dyaw = desired_yaw - b->aim_yaw;
		while (dyaw > 3.14159265f) dyaw -= 6.2831853f;
		while (dyaw < -3.14159265f) dyaw += 6.2831853f;
		dpitch = desired_pitch - b->aim_pitch;
		turn_rate = lerpf(BOT_AIM_TURN_MIN, BOT_AIM_TURN_MAX, s) * (0.75f + b->composure * 0.35f);
		max_turn = turn_rate * dt;
		b->aim_yaw += clampf(dyaw, -max_turn, max_turn);
		b->aim_pitch += clampf(dpitch, -max_turn * 0.7f, max_turn * 0.7f);
		b->aim_pitch = clampf(b->aim_pitch, -1.2f, 1.2f);
	}

	/* stuck detection */
	{
		vec3 moved; glm_vec3_sub((float *)self->body.pos, b->last_pos, moved); moved[1]=0;
		if (glm_vec3_norm(moved) < 0.01f * dt * 60.0f && b->obs_dist > 2.5f) b->stuck_timer += dt;
		else b->stuck_timer = fmaxf(0.0f, b->stuck_timer - dt * 2.0f);
		glm_vec3_copy((float *)self->body.pos, b->last_pos);
	}

	if (b->strafe_timer <= 0.0f) {
		b->strafe_dir = (rng_u32(&b->rng) & 1) ? 1.0f : -1.0f;
		b->strafe_timer = lerpf(1.2f, 0.35f, s) + frand(&b->rng, 0.0f, 0.35f);
	}

	/* Tech plan (per hitstun). */
	{
		bool in_hs = self->combat.hitstun > 0.0f;
		if (in_hs && !b->prev_hitstun) {
			float chance = 0.22f + s * 0.62f + (b->traits.mechanical_consistency - 0.45f) * 0.15f;
			float hi = 0.16f - s * 0.10f;
			if (ai_level >= 5) chance = fmaxf(chance, 0.88f);
			chance = clampf(chance, 0.05f, 0.97f);
			b->tech_planned = frand(&b->rng, 0.0f, 1.0f) < chance;
			if (hi < 0.06f) hi = 0.06f;
			b->tech_delay_timer = frand(&b->rng, 0.02f, hi);
			b->tech_latch = false;
		}
		if (!in_hs) { b->tech_latch = false; b->tech_planned = false; }
		b->prev_hitstun = in_hs;
	}
}
static float aim_alignment(const struct bot_brain *b, vec3 target_pos, vec3 self_eye)
{
	vec3 to, aim;
	float d;
	glm_vec3_sub(target_pos, self_eye, to);
	d = glm_vec3_norm(to);
	if (d < 0.001f) return 1.0f;
	glm_vec3_scale(to, 1.0f / d, to);
	aim[0] = -sinf(b->aim_yaw) * cosf(b->aim_pitch);
	aim[1] = -sinf(b->aim_pitch);
	aim[2] = -cosf(b->aim_yaw) * cosf(b->aim_pitch);
	return glm_vec3_dot(to, aim);
}

void bot_brain_build_cmd(struct bot_brain *b, const struct actor *self, const struct actor *target,
			 const struct level *level, float dt, int ai_level, struct bot_cmd *out)
{
	float s = bot_skill01(ai_level);
	vec3 to, dir, side, tc, self_eye;
	float d, edge_self, edge_tgt;
	enum bot_plan plan = b->plan;
	const struct character_def *def = character_get(self->kind);
	float preferred = def->preferred_range;
	float aggression = b->traits.aggression;
	float patience = b->traits.patience;
	bool target_alive = target && target->alive;
	bool has_target_info = (b->sees_target || (b->seen_timer < 1.2f && b->confidence > 0.2f));
	float align;

	(void)dt;
	memset(out, 0, sizeof(*out));
	out->look_yaw = b->aim_yaw;
	out->look_pitch = b->aim_pitch;

	if (!self->alive) return;

	/* Held victim: wait, then throw. */
	if (self->grab_target) {
		struct actor *held = self->grab_target;
		if (!b->holding_latch) {
			b->holding_latch = true;
			b->throw_timer = (0.18f + frand(&b->rng, 0.0f, 0.12f)) * (1.15f - s * 0.45f);
		}
		if (b->throw_timer <= 0.0f) {
			enum grab_throw_dir td = GRAB_THROW_FORWARD;
			vec3 look_fwd = { -sinf(b->aim_yaw), 0.0f, -cosf(b->aim_yaw) };
			vec3 outward = { held->body.pos[0], 0.0f, held->body.pos[2] };
			float ex = RING_OUT_X - fabsf(held->body.pos[0]);
			float ez = RING_OUT_Z - fabsf(held->body.pos[2]);
			float edge_dist = ex < ez ? ex : ez;
			if (glm_vec3_norm2(outward) > 0.0001f) glm_vec3_normalize(outward);
			else { outward[0] = look_fwd[0]; outward[2] = look_fwd[2]; }
			if (edge_dist < 7.5f) {
				float dot = outward[0] * look_fwd[0] + outward[2] * look_fwd[2];
				td = dot >= 0.0f ? GRAB_THROW_FORWARD : GRAB_THROW_BACK;
			} else {
				float r = frand(&b->rng, 0.0f, 1.0f);
				if (r < 0.44f) td = GRAB_THROW_FORWARD;
				else if (r < 0.66f) td = GRAB_THROW_UP;
				else if (r < 0.86f) td = GRAB_THROW_DOWN;
				else td = GRAB_THROW_BACK;
			}
			out->throw_dir = td;
		}
		return;
	}
	b->holding_latch = false;

	/* Tech attempt. */
	if (self->combat.hitstun > 0.0f && self->combat.hitlag <= 0.0f && !self->body.grounded &&
	    self->body.vel[1] < 0.5f && !b->tech_latch) {
		if (b->tech_delay_timer <= 0.0f) {
			if (b->tech_planned) {
				vec3 origin = { self->body.pos[0], self->body.pos[1] + 0.05f, self->body.pos[2] };
				vec3 down = { 0.0f, -1.0f, 0.0f };
				float d_ground = level_ray_distance(level, origin, down, 30.0f, 0.0f);
				float fall = self->body.vel[1] < -0.5f ? -self->body.vel[1] : 0.5f;
				float t_land = d_ground / fall;
				if (t_land <= TECH_WINDOW * 0.85f) { out->shield_pressed = true; b->tech_latch = true; }
			} else {
				b->tech_latch = true;
			}
		}
	}

	/* L-cancel attempt. */
	if (!self->combat.airborne_attack || self->body.grounded) {
		b->lcancel_latch = false;
	} else if (!b->lcancel_latch && self->body.vel[1] < 0.5f) {
		vec3 origin = { self->body.pos[0], self->body.pos[1] + 0.05f, self->body.pos[2] };
		vec3 down = { 0.0f, -1.0f, 0.0f };
		float d_ground = level_ray_distance(level, origin, down, 30.0f, 0.0f);
		float fall = self->body.vel[1] < -0.5f ? -self->body.vel[1] : 0.5f;
		float t_land = d_ground / fall;
		if (t_land <= L_CANCEL_WINDOW * 0.85f) {
			float chance = 0.20f + s * 0.70f;
			if (ai_level >= 5) chance = 0.95f;
			if (frand(&b->rng, 0.0f, 1.0f) < chance) out->shield_pressed = true;
			b->lcancel_latch = true;
		}
	}

	self_eye[0]=self->body.pos[0]; self_eye[1]=self->body.pos[1]+self->body.height*0.6f; self_eye[2]=self->body.pos[2];
	if (has_target_info) glm_vec3_sub(b->obs_pos, (float *)self->body.pos, to);
	else glm_vec3_sub((float *)target->body.pos, (float *)self->body.pos, to);
	to[1] = 0.0f;
	d = glm_vec3_norm(to);
	if (d > 0.0001f) { dir[0]=to[0]/d; dir[1]=0; dir[2]=to[2]/d; }
	else { dir[0]=sinf(b->aim_yaw); dir[1]=0; dir[2]=cosf(b->aim_yaw); }
	side[0] = -dir[2]; side[1]=0; side[2]=dir[0];

	edge_self = b->self_edge_dist;
	edge_tgt = b->target_edge_dist;
	to_center((float *)self->body.pos, tc);

	/* Plan selection */
	plan = b->plan;
	if (b->think_timer <= 0.0f || b->plan_timer <= 0.0f) {
		float score_approach = 0.0f, score_space = 0.0f, score_pressure = 0.0f, score_retreat = 0.0f;
		float score_finish = 0.0f, score_search = 0.0f;
		bool edge_danger = edge_self < 5.5f;
		bool target_edge = target_alive && edge_tgt < 6.5f && d < 10.0f;
		if (!target_alive || (!has_target_info && b->seen_timer > 0.5f)) {
			plan = BOT_PLAN_SEARCH;
		} else {
			score_approach = (d > preferred + 1.0f ? 0.6f : 0.1f) + aggression * 0.4f;
			score_space = (fabsf(d - preferred) < 2.0f ? 0.7f : 0.2f) + patience * 0.25f;
			score_pressure = (d < preferred + 1.5f ? 0.4f : 0.1f) + aggression * 0.3f;
			score_retreat = (d < preferred - 1.5f ? 0.35f : 0.0f) + (self->damage_pct > 110.0f ? 0.55f : 0.0f);
			score_finish = (target_edge && target->damage_pct > 70.0f ? 0.75f : 0.0f) + (target_edge ? 0.25f : 0.0f);
			score_search = (has_target_info ? 0.0f : 0.9f);
			if (edge_danger) { score_retreat += 1.2f; score_approach -= 0.5f; score_pressure -= 0.4f; }
			if (b->traits.archetype == BOT_ARCH_ZONER) { score_space += 0.25f; score_approach -= 0.1f; }
			if (b->traits.archetype == BOT_ARCH_RUSHDOWN) { score_approach += 0.25f; score_pressure += 0.15f; }
			if (b->traits.archetype == BOT_ARCH_DEFENSIVE) { score_retreat += 0.1f; score_space += 0.15f; }
			if (b->composure < 0.3f && self->damage_pct > 90.0f) score_retreat += 0.35f;
			plan = BOT_PLAN_SPACE;
			{
				float best = score_space;
				if (score_approach > best) { best = score_approach; plan = BOT_PLAN_APPROACH; }
				if (score_pressure > best) { best = score_pressure; plan = BOT_PLAN_PRESSURE; }
				if (score_retreat > best) { best = score_retreat; plan = BOT_PLAN_RETREAT; }
				if (score_finish > best) { best = score_finish; plan = BOT_PLAN_FINISH; }
				if (score_search > best) { best = score_search; plan = BOT_PLAN_SEARCH; }
			}
			{
				float mistake = (1.0f - s) * BOT_MISTAKE_MAX * (0.5f + (1.0f - b->composure) * 0.5f);
				if (ai_level >= 5) mistake *= BOT_MISTAKE_MIN_L5;
				if (frand(&b->rng, 0.0f, 1.0f) < mistake) {
					if (plan == BOT_PLAN_APPROACH) plan = BOT_PLAN_SPACE;
					else if (plan == BOT_PLAN_PRESSURE) plan = BOT_PLAN_SPACE;
					else if (plan == BOT_PLAN_RETREAT && edge_self > 8.0f) plan = BOT_PLAN_SPACE;
				}
				if (frand(&b->rng, 0.0f, 1.0f) < mistake * 0.5f)
					b->hesitate_timer = 0.08f + (1.0f - s) * 0.20f;
			}
			b->plan = plan;
			b->plan_timer = lerpf(0.65f, 0.22f, s) + frand(&b->rng, 0.0f, 0.15f);
			b->think_timer = lerpf(0.28f, 0.10f, s);
		}
	}
	if (b->hesitate_timer > 0.0f) return;

	/* Movement (world intent converted to look frame). */
	{
		float mf = 0.0f, ms = 0.0f;
		float mwx = 0.0f, mwz = 0.0f;
		if (plan == BOT_PLAN_SEARCH) {
			if (has_target_info) { mf = 0.6f; ms = b->strafe_dir * 0.3f; }
			else { mf = 0.2f; ms = b->strafe_dir * 0.6f; }
		} else if (plan == BOT_PLAN_APPROACH) {
			mf = 1.0f; ms = b->strafe_dir * 0.25f;
			if (d < preferred) mf = 0.2f;
		} else if (plan == BOT_PLAN_RETREAT) {
			mf = -0.85f; ms = b->strafe_dir * 0.45f;
		} else if (plan == BOT_PLAN_PRESSURE) {
			ms = b->strafe_dir * 0.8f;
			if (d > preferred + 0.8f) mf = 0.35f;
			else if (d < preferred - 0.8f) mf = -0.35f;
		} else if (plan == BOT_PLAN_FINISH) {
			mf = 0.85f; ms = b->strafe_dir * 0.15f;
			if (d < 1.8f) mf = 0.15f;
		} else {
			ms = b->strafe_dir * 0.7f;
			if (d > preferred + 1.0f) mf = 0.35f;
			else if (d < preferred - 1.0f) mf = -0.35f;
		}

		if (edge_self < 7.5f) {
			float cf = tc[0]*dir[0] + tc[2]*dir[2];
			float cs = tc[0]*side[0] + tc[2]*side[2];
			float pull = clampf((7.5f - edge_self) / 7.5f, 0.0f, 1.0f);
			mf = lerpf(mf, cf, 0.45f + pull * 0.45f);
			ms = lerpf(ms, cs, 0.45f + pull * 0.45f);
			if (edge_self < 3.5f) { mf = cf; ms = cs; }
		}

		mwx = dir[0]*mf + side[0]*ms;
		mwz = dir[2]*mf + side[2]*ms;
		{
			vec3 move_world = { mwx, 0.0f, mwz };
			if (glm_vec3_norm2(move_world) > 0.0001f) {
				glm_vec3_normalize(move_world);
				if (!bot_ground_ahead_check(level, self, move_world, 1.0f)) { mwx = tc[0]; mwz = tc[2]; }
			}
		}
		{
			float look_fwd_x = -sinf(b->aim_yaw);
			float look_fwd_z = -cosf(b->aim_yaw);
			float look_side_x = cosf(b->aim_yaw);
			float look_side_z = -sinf(b->aim_yaw);
			out->move_fwd = mwx * look_fwd_x + mwz * look_fwd_z;
			out->move_side = mwx * look_side_x + mwz * look_side_z;
			{
				float mag = sqrtf(out->move_fwd*out->move_fwd + out->move_side*out->move_side);
				if (mag > 1.0f) { out->move_fwd /= mag; out->move_side /= mag; }
			}
		}

		/* Jump */
		out->jump_pressed = false;
		out->jump_held = false;
		if (self->body.grounded) {
			bool want_jump = false;
			if (b->reacted_jump && d < 8.0f && target->body.pos[1] > self->body.pos[1] + 1.0f) want_jump = true;
			if (b->stuck_timer > 0.35f) want_jump = true;
			if (want_jump) {
				vec3 jdir = { mwx, 0.0f, mwz };
				if (glm_vec3_norm2(jdir) > 0.0001f) glm_vec3_normalize(jdir); else { jdir[0]=dir[0]; jdir[2]=dir[2]; }
				if (!bot_ground_ahead_check(level, self, jdir, 1.4f)) want_jump = false;
				if (edge_self < 5.5f) want_jump = false;
			}
			if (want_jump && frand(&b->rng, 0.0f, 1.0f) < (1.0f - (1.0f - s) * 0.2f)) out->jump_pressed = true;
		} else {
			if (self->body.vel[1] > 0.0f && frand(&b->rng, 0.0f, 1.0f) < 0.6f) out->jump_held = true;
		}
	}

	align = aim_alignment(b, (vec3){target->body.pos[0], target->body.pos[1]+target->body.height*0.5f, target->body.pos[2]}, self_eye);
	if (target_alive && has_target_info) {
		/* Normal / strong / special attacks - generic, no character branches. */
		bool in_range = d < preferred + 1.4f;
		bool close = d < preferred + 0.4f;
		bool far = d > preferred + 2.0f && d < 16.0f;
		float attack_chance = lerpf(0.10f, 0.35f, s) + aggression * 0.10f;
		if (ai_level >= 5) attack_chance += 0.08f;
		if (b->sees_target && align > 0.70f && frand(&b->rng, 0.0f, 1.0f) < attack_chance) {
			if (close && moves_slot_cooldown(self, MOVE_SLOT_NORMAL) <= 0.0f) out->normal_pressed = true;
			else if (in_range && moves_slot_cooldown(self, MOVE_SLOT_STRONG) <= 0.0f && frand(&b->rng,0,1) < 0.45f) out->strong_pressed = true;
			else if (far && moves_slot_cooldown(self, MOVE_SLOT_SPECIAL) <= 0.0f) out->special_pressed = true;
			else if (in_range && moves_slot_cooldown(self, MOVE_SLOT_SPECIAL) <= 0.0f && frand(&b->rng,0,1) < 0.25f) out->special_pressed = true;
			else if (moves_slot_cooldown(self, MOVE_SLOT_NORMAL) <= 0.0f) out->normal_pressed = true;
		}

		/* Grab mixup. */
		if (self->body.grounded && !self->combat.grabbed && b->grab_cooldown <= 0.0f &&
		    b->sees_target && !target->combat.grabbed && target->combat.grab_immunity <= 0.0f &&
		    !combat_is_intangible(&target->combat) && align > 0.55f && d < GRAB_RANGE + 0.35f) {
			float chance = target->combat.shielding ? (0.18f + s * 0.32f) : (0.02f + s * 0.05f + aggression * 0.02f);
			if (frand(&b->rng, 0.0f, 1.0f) < chance) {
				out->grab_pressed = true;
				out->normal_pressed = false; out->strong_pressed = false; out->special_pressed = false;
				b->grab_cooldown = 0.55f + frand(&b->rng, 0.0f, 0.45f) * (1.3f - s * 0.5f);
			}
		}

		/* Kestrel counter: use when threatened at close range. */
		if (self->kind == CHAR_KESTREL && moves_slot_cooldown(self, MOVE_SLOT_SPECIAL) <= 0.0f && b->sees_target && d < 2.6f) {
			if (b->reacted_attack && frand(&b->rng, 0.0f, 1.0f) < 0.25f + s * 0.35f) {
				out->special_pressed = true; out->normal_pressed = false; out->strong_pressed = false;
			}
		}
	}

	/* Recovery when in danger / offstage / low: aim toward stage center. */
	{
		bool offstage = edge_self < 4.5f;
		bool low = self->body.pos[1] < -1.5f;
		bool falling = (!self->body.grounded && self->body.vel[1] < -2.0f);
		if ((offstage || low) && falling && moves_slot_cooldown(self, MOVE_SLOT_RECOVERY) <= 0.0f && !self->moves.air_recovery_used) {
			vec3 to_center_dir = { -self->body.pos[0], 1.2f, -self->body.pos[2] };
			if (glm_vec3_norm2(to_center_dir) > 0.0001f) glm_vec3_normalize(to_center_dir);
			out->look_yaw = atan2f(-to_center_dir[0], -to_center_dir[2]);
			out->look_pitch = asinf(clampf(-to_center_dir[1], -1.0f, 1.0f));
			out->recovery_pressed = (frand(&b->rng, 0.0f, 1.0f) < (0.35f + s * 0.55f));
			/* also steer toward center */
			out->move_fwd = 1.0f;
			out->move_side = 0.0f;
		}
	}

	/* Defensive shield / air dodge. */
	{
		bool threat = false;
		bool want_shield = false;
		float react_chance;
		if (target_alive) {
			if (target->moves.move != NULL && moves_is_attacking(target) && d < 3.5f) threat = true;
			if (target->combat.grab_startup > 0.0f && d < 2.0f) threat = true;
		}
		if (b->shield_timer > 0.0f && self->combat.hitstun <= 0.0f && !self->combat.grabbed)
			want_shield = true;
		react_chance = 0.08f + s * 0.22f + patience * 0.10f;
		if (b->traits.archetype == BOT_ARCH_DEFENSIVE) react_chance += 0.10f;
		if (ai_level >= 5) react_chance += 0.05f;
		if (b->composure < 0.25f) react_chance *= 0.5f;
		if (b->shield_timer <= 0.0f && !self->combat.shielding && b->shield_cooldown <= 0.0f &&
		    threat && self->combat.hitstun <= 0.0f && !self->combat.grabbed && !self->grab_target) {
			if (frand(&b->rng, 0.0f, 1.0f) < react_chance) {
				if (!self->body.grounded) {
					if (!self->combat.airborne_attack && !self->combat.air_dodge_used) {
						out->shield_pressed = true;
						out->move_fwd = -0.7f;
						out->move_side = b->strafe_dir * 0.5f;
						b->shield_cooldown = 0.85f + frand(&b->rng, 0.0f, 0.5f);
					}
				} else {
					out->shield_pressed = true;
					b->shield_timer = 0.16f + frand(&b->rng, 0.0f, 0.22f);
					b->shield_cooldown = 0.65f + frand(&b->rng, 0.0f, 0.45f);
					want_shield = true;
				}
			}
		}
		if (want_shield) {
			out->shield_held = true;
			out->move_fwd = 0.0f; out->move_side = 0.0f;
			out->normal_pressed = false; out->strong_pressed = false; out->special_pressed = false; out->recovery_pressed = false;
			out->jump_pressed = false;
		}
	}

	/* ledge: climb or drop */
	if (self->body.ledge_hanging) {
		out->move_fwd = 0; out->move_side = 0;
		if (edge_self < 2.0f || plan == BOT_PLAN_RETREAT) out->jump_pressed = true;
		else out->jump_pressed = (frand(&b->rng, 0.0f, 1.0f) < (0.3f + s * 0.6f));
		out->drop_ledge = !out->jump_pressed && (frand(&b->rng, 0.0f, 1.0f) < 0.02f);
	}
}
