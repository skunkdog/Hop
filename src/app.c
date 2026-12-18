#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"
#include "core/time.h"

static const char *char_name(int c) { return actor_kind_name((enum char_kind)c); }

static void actor_spawn_player(struct actor *a, enum char_kind kind)
{
	actor_init(a, kind, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z }, PLAYER_START_FACING);
}

static void actor_spawn_bot(struct actor *a, enum char_kind kind, int idx)
{
	float z = DUMMY_POS_Z - (float)idx * 2.0f;
	float x = DUMMY_POS_X + (float)(idx % 2) * 1.5f;
	actor_init(a, kind, (vec3){ x, DUMMY_POS_Y, z }, DUMMY_FACING);
}

static void match_reset_round(struct app *a)
{
	int i;
	actor_init(&a->krisp, (enum char_kind)a->player_char, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z }, PLAYER_START_FACING);
	a->krisp.ai_level = 0;
	for (i = 0; i < a->bot_count; i++) {
		float z = DUMMY_POS_Z - (float)i * 2.0f;
		float x = DUMMY_POS_X + (float)(i % 2) * 1.5f;
		actor_init(&a->bots[i], (enum char_kind)a->bot_char, (vec3){ x, DUMMY_POS_Y, z }, DUMMY_FACING);
		a->bots[i].ai_level = a->bot_ai_level;
		a->bots[i].alive = true;
	}
	for (i = a->bot_count; i < MAX_BOTS; i++) {
		a->bots[i].alive = false;
	}
	a->cam_target[0] = a->krisp.body.pos[0];
	a->cam_target[1] = a->krisp.body.pos[1] + CAM_TARGET_HEIGHT;
	a->cam_target[2] = a->krisp.body.pos[2];
	a->cam_lean = 0.0f;
	a->cam_dist = CAM_DISTANCE;
	a->jump_pending = false;
	a->flash_fx_timer = 0.0f;
	for (i = 0; i < 16; i++)
		a->pulses[i].active = false;
	a->pulse_count = 0;
	for (i = 0; i < 16; i++)
		a->explosions[i].active = false;
}

static void app_load_map(struct app *a)
{
	level_init_by_id(&a->level, a->map_id);
}

static void match_start_game(struct app *a)
{
	app_load_map(a);
	match_start(&a->match);
	match_reset_round(a);
}

static void robot_world_pos(const struct actor *owner, vec3 out)
{
	float bob = sinf((float)owner->anim_time * ROBOT_BOB_SPEED) * ROBOT_BOB_AMP;
	float fy = owner->facing;
	vec3 fwd = { sinf(fy), 0.0f, cosf(fy) };
	vec3 right = { fwd[2], 0.0f, -fwd[0] };

	out[0] = owner->body.pos[0] + right[0] * ROBOT_OFFSET_X + fwd[0] * ROBOT_OFFSET_Z;
	out[1] = owner->body.pos[1] + ROBOT_OFFSET_Y + bob;
	out[2] = owner->body.pos[2] + right[2] * ROBOT_OFFSET_X + fwd[2] * ROBOT_OFFSET_Z;
}

static void actor_target_center(const struct actor *a, vec3 out)
{
	out[0] = a->body.pos[0];
	out[1] = a->body.pos[1] + a->body.height * 0.6f;
	out[2] = a->body.pos[2];
}

static bool hits_sphere(vec3 center, float radius, vec3 target, float target_radius)
{
	vec3 d;
	float r;

	glm_vec3_sub(target, center, d);
	r = radius + target_radius;
	return glm_vec3_dot(d, d) <= r * r;
}

static void world_to_screen_m(const struct camera *cam, int width, int height, vec3 world, float *sx, float *sy, bool *ok)
{
	mat4 view, proj, vp;
	vec4 in = { world[0], world[1], world[2], 1.0f };
	vec4 clip;

	camera_view(cam, view);
	camera_projection(cam, proj);
	glm_mat4_mul(proj, view, vp);
	glm_mat4_mulv(vp, in, clip);
	if (clip[3] <= 0.001f) {
		*ok = false;
		return;
	}
	*sx = (clip[0] / clip[3] * 0.5f + 0.5f) * (float)width;
	*sy = (1.0f - (clip[1] / clip[3] * 0.5f + 0.5f)) * (float)height;
	*ok = (*sx >= -200.0f && *sx <= (float)width + 200.0f && *sy >= -200.0f && *sy <= (float)height + 200.0f);
}

static void actor_simple_physics(struct actor *a, const struct level *lvl, float dt)
{
	int i;
	bool grounded = false;
	float radius = a->body.radius;
	float height = a->body.height;

	a->body.vel[1] -= GRAVITY * dt;
	if (a->body.vel[1] < TERMINAL_VEL)
		a->body.vel[1] = TERMINAL_VEL;

	a->body.pos[0] += a->body.vel[0] * dt;
	for (i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (a->body.pos[1] + height <= b->min[1] || a->body.pos[1] >= b->max[1]) continue;
		if (a->body.pos[2] + radius <= b->min[2] || a->body.pos[2] - radius >= b->max[2]) continue;
		if (a->body.pos[0] + radius <= b->min[0] || a->body.pos[0] - radius >= b->max[0]) continue;
		if (a->body.vel[0] > 0.0f) a->body.pos[0] = b->min[0] - radius;
		else if (a->body.vel[0] < 0.0f) a->body.pos[0] = b->max[0] + radius;
		a->body.vel[0] = 0.0f;
	}
	a->body.pos[2] += a->body.vel[2] * dt;
	for (i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (a->body.pos[1] + height <= b->min[1] || a->body.pos[1] >= b->max[1]) continue;
		if (a->body.pos[0] + radius <= b->min[0] || a->body.pos[0] - radius >= b->max[0]) continue;
		if (a->body.pos[2] + radius <= b->min[2] || a->body.pos[2] - radius >= b->max[2]) continue;
		if (a->body.vel[2] > 0.0f) a->body.pos[2] = b->min[2] - radius;
		else if (a->body.vel[2] < 0.0f) a->body.pos[2] = b->max[2] + radius;
		a->body.vel[2] = 0.0f;
	}
	a->body.pos[1] += a->body.vel[1] * dt;
	for (i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (a->body.pos[0] + radius <= b->min[0] || a->body.pos[0] - radius >= b->max[0]) continue;
		if (a->body.pos[2] + radius <= b->min[2] || a->body.pos[2] - radius >= b->max[2]) continue;
		if (a->body.pos[1] + height <= b->min[1] || a->body.pos[1] >= b->max[1]) continue;
		if (a->body.vel[1] > 0.0f) {
			a->body.pos[1] = b->min[1] - height;
			a->body.vel[1] = 0.0f;
		} else {
			a->body.pos[1] = b->max[1];
			a->body.vel[1] = 0.0f;
			grounded = true;
		}
	}
	a->body.grounded = grounded;

	{
		float damp = grounded ? 10.0f : 1.5f;
		float k = expf(-damp * dt);
		a->body.vel[0] *= k;
		a->body.vel[2] *= k;
		if (fabsf(a->body.vel[0]) < 0.05f) a->body.vel[0] = 0.0f;
		if (fabsf(a->body.vel[2]) < 0.05f) a->body.vel[2] = 0.0f;
	}
}

static void spawn_projectile(struct app *a, struct actor *owner, int owner_id, enum proj_kind kind,
			     vec3 origin, vec3 dir_in, float speed, float life, float radius,
			     float damage, float stun, float slow, float knockback, bool gravity)
{
	int i;
	for (i = 0; i < 16; i++) {
		struct pulse_proj *p = &a->pulses[i];
		vec3 dir;
		if (p->active) continue;
		glm_vec3_copy(dir_in, dir);
		if (glm_vec3_norm2(dir) < 0.0001f) { dir[0]=sinf(owner->facing); dir[1]=0; dir[2]=cosf(owner->facing); }
		glm_vec3_normalize(dir);
		p->active = true;
		p->kind = kind;
		p->life = life;
		p->radius = radius;
		p->damage = damage;
		p->stun = stun;
		p->slow = slow;
		p->knockback = knockback;
		p->gravity = gravity;
		p->travel = 0.0f;
		p->owner = owner_id;
		glm_vec3_copy(origin, p->pos);
		p->pos[0] += dir[0] * 0.8f;
		p->pos[1] += dir[1] * 0.8f;
		p->pos[2] += dir[2] * 0.8f;
		glm_vec3_scale(dir, speed, p->vel);
		a->pulse_count++;
		return;
	}
}

static void spawn_pulse(struct app *a, struct actor *owner, int owner_id)
{
	vec3 origin;
	glm_vec3_copy(a->camera.pos, origin);
	spawn_projectile(a, owner, owner_id, PROJ_PULSE, origin, a->camera.forward,
			 PULSE_SPEED, PULSE_LIFE, owner->pulse_radius, owner->pulse_damage,
			 PULSE_STUN_TIME, 0.0f, PULSE_KNOCKBACK, false);
	owner->pulse_cooldown = owner->pulse_cooldown_max;
	owner->pulse_charge = 0.0f;
	owner->pulse_charging = false;
}

static void spawn_explosion_fx(struct app *a, vec3 pos, float radius)
{
	int i;
	for (i = 0; i < 16; i++) {
		struct explosion_fx *e = &a->explosions[i];
		if (e->active) continue;
		e->active = true;
		glm_vec3_copy(pos, e->pos);
		e->timer = ROCK_EXPLOSION_FX_TIME;
		e->radius = radius;
		return;
	}
}

static bool actor_is_out(const struct actor *a)
{
	return a->body.pos[1] < RING_OUT_Y ||
	       a->body.pos[0] < -RING_OUT_X || a->body.pos[0] > RING_OUT_X ||
	       a->body.pos[2] < -RING_OUT_Z || a->body.pos[2] > RING_OUT_Z;
}

static void actor_apply_smash_hit(struct actor *target, vec3 hit_dir, float pct_add,
				  float base_kb, float upward, float stun, float slow)
{
	float pct;
	vec3 dir;
	if (!target || !target->alive) return;
	target->damage_pct += pct_add;
	if (target->damage_pct > SMASH_PCT_MAX) target->damage_pct = SMASH_PCT_MAX;
	if (target->damage_pct < 0.0f) target->damage_pct = 0.0f;
	pct = target->damage_pct;
	target->hit_flash = DUMMY_HIT_FLASH_TIME;
	if (stun > target->stun_timer) target->stun_timer = stun;
	if (slow > target->slow_timer) target->slow_timer = slow;
	if (base_kb > 0.0f || upward > 0.0f) {
		float kb;
		float up;
		glm_vec3_copy(hit_dir, dir);
		dir[1] = 0.0f;
		if (glm_vec3_norm2(dir) < 0.0001f) { dir[0] = 0.0f; dir[1] = 0.0f; dir[2] = 1.0f; }
		glm_vec3_normalize(dir);
		kb = (KB_BASE + base_kb + pct * KB_PCT_SCALE) / (target->kb_weight > 0.1f ? target->kb_weight : 1.0f);
		if (kb > KB_MAX_SPEED) kb = KB_MAX_SPEED;
		up = upward + KB_UP_BASE + pct * KB_UP_SCALE;
		target->body.vel[0] = dir[0] * kb;
		target->body.vel[1] = up;
		target->body.vel[2] = dir[2] * kb;
		target->body.grounded = false;
	}
}

static void apply_projectile_hit(struct actor *target, vec3 hit_pos, float damage, float stun, float slow, float knockback)
{
	vec3 dir = {0.0f, 0.0f, 1.0f};
	vec3 tc = { target->body.pos[0], target->body.pos[1] + target->body.height*0.5f, target->body.pos[2] };
	vec3 to;
	glm_vec3_sub(tc, hit_pos, to);
	if (glm_vec3_norm2(to) > 0.0001f) { glm_vec3_normalize(to); glm_vec3_copy(to, dir); }
	actor_apply_smash_hit(target, dir, damage, knockback, knockback * 0.35f, stun, slow);
}

static void update_pulses(struct app *a, float dt)
{
	int i;
	for (i = 0; i < 16; i++) {
		struct explosion_fx *e = &a->explosions[i];
		if (!e->active) continue;
		e->timer -= dt;
		if (e->timer <= 0.0f) e->active = false;
	}
	for (i = 0; i < 16; i++) {
		struct pulse_proj *p = &a->pulses[i];
		float dmg = p->damage;
		int bi;
		if (!p->active) continue;
		if (p->kind == PROJ_ROCK) {
			float scale = 1.0f - p->travel * 0.03f;
			if (scale < 0.25f) scale = 0.25f;
			dmg = p->damage * scale;
		}
		if (p->gravity) p->vel[1] -= 10.0f * dt;
		{
			vec3 step = { p->vel[0] * dt, p->vel[1] * dt, p->vel[2] * dt };
			p->travel += sqrtf(glm_vec3_dot(step, step));
		}
		p->pos[0] += p->vel[0] * dt;
		p->pos[1] += p->vel[1] * dt;
		p->pos[2] += p->vel[2] * dt;
		p->life -= dt;
		if (p->life <= 0.0f) { p->active = false; continue; }

		/* collide with world */
		{
			vec3 min = { p->pos[0] - p->radius*0.3f, p->pos[1] - p->radius*0.3f, p->pos[2] - p->radius*0.3f };
			vec3 max = { p->pos[0] + p->radius*0.3f, p->pos[1] + p->radius*0.3f, p->pos[2] + p->radius*0.3f };
			int b;
			for (b = 0; b < a->level.count; b++) {
				const struct box *bx = &a->level.boxes[b];
				if (min[0] < bx->max[0] && max[0] > bx->min[0] && min[1] < bx->max[1] && max[1] > bx->min[1] && min[2] < bx->max[2] && max[2] > bx->min[2]) {
					/* explosive projectile detonates on world hit */
					if (p->kind == PROJ_GRAVITY_ORB || p->kind == PROJ_ROCK) {
						float ar = (p->kind == PROJ_ROCK) ? VIPER_ROCK_EXPLOSION_RADIUS : p->radius;
						spawn_explosion_fx(a, p->pos, ar);
						for (bi = 0; bi < a->bot_count; bi++) {
							struct actor *t = &a->bots[bi]; vec3 to; float d;
							if (!t->alive) continue;
							glm_vec3_sub((vec3){t->body.pos[0], t->body.pos[1]+t->body.height*0.5f, t->body.pos[2]}, p->pos, to);
							d = glm_vec3_norm(to);
							if (d < ar + t->body.radius) apply_projectile_hit(t, p->pos, dmg, p->stun, p->slow, p->knockback);
						}
						{
							struct actor *t = &a->krisp; vec3 to; float d;
							if (t->alive) {
								glm_vec3_sub((vec3){t->body.pos[0], t->body.pos[1]+t->body.height*0.5f, t->body.pos[2]}, p->pos, to);
								d = glm_vec3_norm(to);
								if (d < ar + t->body.radius) apply_projectile_hit(t, p->pos, dmg, p->stun, p->slow, p->knockback);
							}
						}
					}
					p->active = false;
					break;
				}
			}
			if (!p->active) continue;
		}

		if (p->owner == 0) {
			for (bi = 0; bi < a->bot_count; bi++) {
				struct actor *target = &a->bots[bi];
				vec3 to; float d;
				if (!target->alive) continue;
				glm_vec3_sub((vec3){target->body.pos[0], target->body.pos[1] + target->body.height*0.5f, target->body.pos[2]}, p->pos, to);
				d = glm_vec3_norm(to);
				if (d < p->radius + target->body.radius) {
					if (p->kind == PROJ_GRAVITY_ORB || p->kind == PROJ_ROCK) {
						float ar = (p->kind == PROJ_ROCK) ? VIPER_ROCK_EXPLOSION_RADIUS : p->radius;
						spawn_explosion_fx(a, p->pos, ar);
						/* AoE (includes owner so rock jumps work) */
						int bj;
						for (bj = 0; bj < a->bot_count; bj++) {
							struct actor *t2 = &a->bots[bj]; vec3 to2; float d2;
							if (!t2->alive) continue;
							glm_vec3_sub((vec3){t2->body.pos[0], t2->body.pos[1]+t2->body.height*0.5f, t2->body.pos[2]}, p->pos, to2);
							d2 = glm_vec3_norm(to2);
							if (d2 < ar + t2->body.radius) apply_projectile_hit(t2, p->pos, dmg, p->stun, p->slow, p->knockback);
						}
						{
							struct actor *t2 = &a->krisp; vec3 to2; float d2;
							if (t2->alive) {
								glm_vec3_sub((vec3){t2->body.pos[0], t2->body.pos[1]+t2->body.height*0.5f, t2->body.pos[2]}, p->pos, to2);
								d2 = glm_vec3_norm(to2);
								if (d2 < ar + t2->body.radius) apply_projectile_hit(t2, p->pos, dmg, p->stun, p->slow, p->knockback);
							}
						}
					} else {
						apply_projectile_hit(target, p->pos, dmg, p->stun, p->slow, p->knockback);
					}
					p->active = false;
					break;
				}
			}
		} else {
			struct actor *target = &a->krisp;
			vec3 to; float d;
			if (!target->alive) continue;
			glm_vec3_sub((vec3){target->body.pos[0], target->body.pos[1] + target->body.height*0.5f, target->body.pos[2]}, p->pos, to);
			d = glm_vec3_norm(to);
			if (d < p->radius + target->body.radius) {
				if (p->kind == PROJ_ROCK || p->kind == PROJ_GRAVITY_ORB) {
					float ar = (p->kind == PROJ_ROCK) ? VIPER_ROCK_EXPLOSION_RADIUS : p->radius;
					spawn_explosion_fx(a, p->pos, ar);
				}
				apply_projectile_hit(target, p->pos, dmg, p->stun, p->slow, (p->kind == PROJ_ROCK) ? p->knockback : p->knockback);
				/* use ar for radius check? already hit */
				if (p->kind == PROJ_ROCK) {
					/* ensure AoE applied by radius around player too (single target is fine) */
				}
				p->active = false;
			}
		}
	}
}

static void draw_pulses(struct app *a)
{
	int i;
	/* solid rock projectiles (lit, so they look like rocks) */
	for (i = 0; i < 16; i++) {
		struct pulse_proj *p = &a->pulses[i];
		vec3 p0, px1, px2, py1, py2, pz1, pz2;
		if (!p->active || p->kind != PROJ_ROCK) continue;
		p0[0]=p->pos[0]; p0[1]=p->pos[1]; p0[2]=p->pos[2];
		px1[0]=p->pos[0]+p->radius*0.28f; px1[1]=p->pos[1]; px1[2]=p->pos[2];
		px2[0]=p->pos[0]-p->radius*0.28f; px2[1]=p->pos[1]; px2[2]=p->pos[2];
		py1[0]=p->pos[0]; py1[1]=p->pos[1]+p->radius*0.28f; py1[2]=p->pos[2];
		py2[0]=p->pos[0]; py2[1]=p->pos[1]-p->radius*0.28f; py2[2]=p->pos[2];
		pz1[0]=p->pos[0]; pz1[1]=p->pos[1]; pz1[2]=p->pos[2]+p->radius*0.28f;
		pz2[0]=p->pos[0]; pz2[1]=p->pos[1]; pz2[2]=p->pos[2]-p->radius*0.28f;
		renderer_box_flat(&a->renderer, p0,  (vec3){p->radius*0.95f, p->radius*0.95f, p->radius*0.95f}, (vec3){0.45f,0.45f,0.45f});
		renderer_box_flat(&a->renderer, px1, (vec3){p->radius*0.45f, p->radius*0.70f, p->radius*0.70f}, (vec3){0.38f,0.38f,0.38f});
		renderer_box_flat(&a->renderer, px2, (vec3){p->radius*0.45f, p->radius*0.70f, p->radius*0.70f}, (vec3){0.34f,0.34f,0.34f});
		renderer_box_flat(&a->renderer, py1, (vec3){p->radius*0.70f, p->radius*0.45f, p->radius*0.70f}, (vec3){0.55f,0.55f,0.55f});
		renderer_box_flat(&a->renderer, py2, (vec3){p->radius*0.70f, p->radius*0.45f, p->radius*0.70f}, (vec3){0.32f,0.32f,0.32f});
		renderer_box_flat(&a->renderer, pz1, (vec3){p->radius*0.70f, p->radius*0.70f, p->radius*0.45f}, (vec3){0.42f,0.42f,0.42f});
		renderer_box_flat(&a->renderer, pz2, (vec3){p->radius*0.70f, p->radius*0.70f, p->radius*0.45f}, (vec3){0.40f,0.40f,0.40f});
	}

	renderer_fx_begin(&a->renderer, &a->camera);
	for (i = 0; i < 16; i++) {
		struct pulse_proj *p = &a->pulses[i];
		float t;
		vec4 core, glow, corona;
		if (!p->active || p->kind == PROJ_ROCK) continue;
		t = (float)a->sim_time;
		core[0]=0.75f; core[1]=0.92f; core[2]=1.0f; core[3]=0.95f;
		glow[0]=0.30f; glow[1]=0.65f; glow[2]=1.0f; glow[3]=0.35f;
		corona[0]=0.15f; corona[1]=0.45f; corona[2]=1.0f; corona[3]=0.18f;
		renderer_fx_box(&a->renderer, p->pos, (vec3){p->radius*1.15f,p->radius*1.15f,p->radius*1.15f}, corona);
		renderer_fx_box(&a->renderer, p->pos, (vec3){p->radius*0.75f,p->radius*0.75f,p->radius*0.75f}, glow);
		renderer_fx_box(&a->renderer, p->pos, (vec3){p->radius*0.38f,p->radius*0.38f,p->radius*0.38f}, core);
		{
			vec3 sp = { p->pos[0] + sinf(t*12.0f+i)*p->radius*0.5f, p->pos[1] + cosf(t*10.0f+i)*p->radius*0.5f, p->pos[2] + sinf(t*9.0f+i*2.0f)*p->radius*0.5f };
			vec4 sc = {0.6f,0.9f,1.0f,0.35f};
			renderer_fx_box(&a->renderer, sp, (vec3){p->radius*0.12f,p->radius*0.12f,p->radius*0.12f}, sc);
		}
	}
	for (i = 0; i < 16; i++) {
		struct explosion_fx *e = &a->explosions[i];
		float k, r;
		vec4 c1 = {1.0f, 0.65f, 0.2f, 0.35f};
		vec4 c2 = {1.0f, 0.9f, 0.4f, 0.20f};
		if (!e->active) continue;
		k = 1.0f - (e->timer / ROCK_EXPLOSION_FX_TIME);
		if (k < 0.0f) k = 0.0f;
		r = e->radius * (0.35f + 0.65f * k);
		c1[3] *= (1.0f - k);
		c2[3] *= (1.0f - k);
		renderer_fx_box(&a->renderer, e->pos, (vec3){r*0.6f, r*0.6f, r*0.6f}, c1);
		renderer_fx_box(&a->renderer, e->pos, (vec3){r, r*0.35f, r}, c2);
	}
	renderer_fx_end(&a->renderer);
}

static void actor_update_flash(struct app *a, struct actor *ac, float dt)
{
	if (!ac->has_flash)
		return;
	if (ac->flash_charges < ac->flash_max_charges) {
		ac->flash_recharge_timer += dt;
		while (ac->flash_recharge_timer >= ac->flash_recharge_time && ac->flash_charges < ac->flash_max_charges) {
			ac->flash_recharge_timer -= ac->flash_recharge_time;
			ac->flash_charges++;
		}
		if (ac->flash_charges >= ac->flash_max_charges)
			ac->flash_recharge_timer = 0.0f;
	}

	if (input_pressed(&a->input, KEY_LEFT_SHIFT) && ac->flash_charges > 0 && ac->alive) {
		vec3 forward = { -sinf(a->camera.yaw), 0.0f, -cosf(a->camera.yaw) };
		vec3 right = { cosf(a->camera.yaw), 0.0f, -sinf(a->camera.yaw) };
		float fwd = (float)input_down(&a->input, KEY_W) - (float)input_down(&a->input, KEY_S);
		float side = (float)input_down(&a->input, KEY_D) - (float)input_down(&a->input, KEY_A);
		vec3 dir = { forward[0], 0.0f, forward[2] };
		vec3 wish = { 0.0f, 0.0f, 0.0f };
		float remaining = FLASH_DISTANCE;
		if (ac->kind == CHAR_VIPER) remaining = FLASH_DISTANCE * 1.5f;
		if (ac->kind == CHAR_TANK) remaining = FLASH_DISTANCE * 0.6f;

		wish[0] = forward[0] * fwd + right[0] * side;
		wish[2] = forward[2] * fwd + right[2] * side;
		if (glm_vec3_norm2(wish) > 1e-6f)
			glm_vec3_copy(wish, dir);
		glm_vec3_normalize(dir);

		ac->flash_charges--;
		glm_vec3_copy(ac->body.pos, a->flash_fx_start);

		if (ac->kind == CHAR_TANK) {
			/* shoulder charge */
			ac->lunge_timer = TANK_CHARGE_TIME;
			ac->lunge_dir[0] = dir[0] * TANK_CHARGE_SPEED; ac->lunge_dir[1] = 0; ac->lunge_dir[2] = dir[2] * TANK_CHARGE_SPEED;
			glm_vec3_copy(ac->body.pos, a->flash_fx_end);
			a->flash_fx_timer = FLASH_FX_DURATION;
		} else {
			while (remaining > 0.001f) {
				float step = remaining < 0.2f ? remaining : 0.2f;
				ac->body.pos[0] += dir[0] * step;
				{
					vec3 min = { ac->body.pos[0] - ac->body.radius, ac->body.pos[1], ac->body.pos[2] - ac->body.radius };
					vec3 max = { ac->body.pos[0] + ac->body.radius, ac->body.pos[1] + ac->body.height, ac->body.pos[2] + ac->body.radius };
					for (int i = 0; i < a->level.count; i++) {
						const struct box *b = &a->level.boxes[i];
						if (!(min[0] < b->max[0] && max[0] > b->min[0] && min[1] < b->max[1] && max[1] > b->min[1] && min[2] < b->max[2] && max[2] > b->min[2]))
							continue;
						if (dir[0] > 0.0f) ac->body.pos[0] = b->min[0] - ac->body.radius;
						else if (dir[0] < 0.0f) ac->body.pos[0] = b->max[0] + ac->body.radius;
						ac->body.vel[0] = 0.0f;
						break;
					}
				}
				ac->body.pos[2] += dir[2] * step;
				{
					vec3 min = { ac->body.pos[0] - ac->body.radius, ac->body.pos[1], ac->body.pos[2] - ac->body.radius };
					vec3 max = { ac->body.pos[0] + ac->body.radius, ac->body.pos[1] + ac->body.height, ac->body.pos[2] + ac->body.radius };
					for (int i = 0; i < a->level.count; i++) {
						const struct box *b = &a->level.boxes[i];
						if (!(min[0] < b->max[0] && max[0] > b->min[0] && min[1] < b->max[1] && max[1] > b->min[1] && min[2] < b->max[2] && max[2] > b->min[2]))
							continue;
						if (dir[2] > 0.0f) ac->body.pos[2] = b->min[2] - ac->body.radius;
						else if (dir[2] < 0.0f) ac->body.pos[2] = b->max[2] + ac->body.radius;
						ac->body.vel[2] = 0.0f;
						break;
					}
				}
				remaining -= step;
			}
			glm_vec3_copy(ac->body.pos, a->flash_fx_end);
			a->flash_fx_timer = FLASH_FX_DURATION;
		}

		/* Flash cancels owner's laser lock. */
		ac->laser_locked = false;
		ac->laser_tick_timer = 0.0f;
		ac->laser_beam_active = false;
		ac->laser_beam_timer = 0.0f;
	}
}

static bool ray_hit_actor(const struct actor *ac, vec3 origin, vec3 dir, float max_dist, float *out_t)
{
	/* Ray vs actor AABB (simple/robust). */
	vec3 bmin, bmax;
	float tmin = 0.0f;
	float tmax = max_dist;
	int i;
	if (!ac || !ac->alive)
		return false;
	bmin[0] = ac->body.pos[0] - ac->body.radius;
	bmin[1] = ac->body.pos[1];
	bmin[2] = ac->body.pos[2] - ac->body.radius;
	bmax[0] = ac->body.pos[0] + ac->body.radius;
	bmax[1] = ac->body.pos[1] + ac->body.height;
	bmax[2] = ac->body.pos[2] + ac->body.radius;
	for (i = 0; i < 3; i++) {
		float o = origin[i];
		float d = dir[i];
		float minv = bmin[i];
		float maxv = bmax[i];
		if (fabsf(d) < 0.00001f) {
			if (o < minv || o > maxv)
				return false;
		} else {
			float inv = 1.0f / d;
			float t1 = (minv - o) * inv;
			float t2 = (maxv - o) * inv;
			float tn = t1 < t2 ? t1 : t2;
			float tf = t1 > t2 ? t1 : t2;
			if (tn > tmin) tmin = tn;
			if (tf < tmax) tmax = tf;
			if (tmin > tmax)
				return false;
		}
	}
	if (tmin < 0.0f) tmin = 0.0f;
	if (out_t) *out_t = tmin;
	return true;
}

static void actor_update_laser(struct app *a, struct actor *owner, struct actor *target, float dt, bool wants_fire)
{
	vec3 robot;
	vec3 target_pos;
	vec3 to;
	vec3 dir;
	float dist;
	float hit;
	bool aimed = false;
	float aim_t = 0.0f;

	if (!owner->has_laser || !owner->alive)
		return;

	/* Must aim crosshair at target (and not be blocked by world). */
	if (target && target->alive) {
		aimed = ray_hit_actor(target, a->camera.pos, a->camera.forward, LASER_RANGE + 12.0f, &aim_t);
		if (aimed) {
			float wall = level_ray_distance(&a->level, a->camera.pos, a->camera.forward, aim_t, 0.0f);
			if (wall < aim_t - 0.05f)
				aimed = false;
		}
	}

	owner->laser_locked = (wants_fire && owner->laser_energy > 0.0f && aimed && target && target->alive);
	if (!owner->laser_locked) {
		owner->laser_energy += owner->laser_regen_rate * dt;
		if (owner->laser_energy > owner->laser_energy_max)
			owner->laser_energy = LASER_MAX_ENERGY;
		return;
	}

	robot_world_pos(owner, robot);
	robot[1] += LASER_MUZZLE_OFFSET_Y;
	actor_target_center(target, target_pos);

	glm_vec3_sub(target_pos, robot, to);
	dist = sqrtf(glm_vec3_dot(to, to));
	if (dist > LASER_RANGE || dist < LASER_MIN_TARGET_DIST) {
		owner->laser_locked = false;
		owner->laser_energy += LASER_REGEN_RATE * dt;
		if (owner->laser_energy > LASER_MAX_ENERGY)
			owner->laser_energy = LASER_MAX_ENERGY;
		return;
	}

	glm_vec3_scale(to, 1.0f / dist, dir);
	hit = level_ray_distance(&a->level, robot, dir, dist, 0.0f);

	glm_vec3_copy(robot, owner->laser_beam_start);
	if (hit < dist - 0.05f) {
		vec3 hitp;
		glm_vec3_scale(dir, hit, hitp);
		glm_vec3_add(robot, hitp, owner->laser_beam_end);
		owner->laser_beam_timer = LASER_BEAM_TIME;
		owner->laser_beam_active = true;
		owner->laser_locked = false;
		owner->laser_energy += LASER_REGEN_RATE * dt;
		if (owner->laser_energy > LASER_MAX_ENERGY)
			owner->laser_energy = LASER_MAX_ENERGY;
		return;
	}

	glm_vec3_copy(target_pos, owner->laser_beam_end);
	owner->laser_beam_timer = LASER_BEAM_TIME;
	owner->laser_beam_active = true;

	/* Drain energy and deal percent over time. */
	owner->laser_energy -= owner->laser_drain_rate * dt;
	if (owner->laser_energy <= 0.0f) {
		owner->laser_energy = 0.0f;
		owner->laser_locked = false;
		owner->laser_tick_timer = 0.0f;
		return;
	}
	{
		vec3 lkb = { dir[0], 0.0f, dir[2] };
		actor_apply_smash_hit(target, lkb, owner->laser_dps * dt, 0.0f, 0.0f, 0.0f, LASER_SLOW_TIME);
		target->hit_flash = 0.06f;
	}
}

static void actor_try_punch(struct actor *attacker, struct actor *target, vec3 forward, float range, float radius, float knockback, float upward, float damage, float anim_time, float cooldown)
{
	vec3 center;
	vec3 punch_pos;
	vec3 target_pos;

	if (!attacker->has_punch || !attacker->alive)
		return;
	if (attacker->punch_cooldown > 0.0f)
		return;

	center[0] = attacker->body.pos[0];
	center[1] = attacker->body.pos[1] + attacker->body.height * 0.6f;
	center[2] = attacker->body.pos[2];
	glm_vec3_scale(forward, range, punch_pos);
	glm_vec3_add(center, punch_pos, punch_pos);

	if (attacker->punch_combo_timer <= 0.0f)
		attacker->punch_combo_step = 0;
	else
		attacker->punch_combo_step = (attacker->punch_combo_step + 1) % 3;
	attacker->punch_combo_timer = PUNCH_COMBO_WINDOW;
	attacker->punch_cooldown = cooldown;
	attacker->punch_anim_timer = anim_time;
	glm_vec3_copy(punch_pos, attacker->punch_hit_pos);

	if (target && target->alive) {
		actor_target_center(target, target_pos);
		if (hits_sphere(punch_pos, radius, target_pos, target->body.radius)) {
			vec3 kb = { forward[0], 0.0f, forward[2] };
			if (glm_vec3_norm2(kb) < 0.0001f) {
				kb[0] = 0.0f; kb[2] = -1.0f;
			}
			glm_vec3_normalize(kb);
			actor_apply_smash_hit(target, kb, damage, knockback, upward, 0.0f, 0.0f);
		}
	}
}

static void actor_tick_timers(struct actor *a, float dt)
{
	if (a->hit_flash > 0.0f) {
		a->hit_flash -= dt;
		if (a->hit_flash < 0.0f)
			a->hit_flash = 0.0f;
	}
	if (a->punch_cooldown > 0.0f) {
		a->punch_cooldown -= dt;
		if (a->punch_cooldown < 0.0f)
			a->punch_cooldown = 0.0f;
	}
	if (a->punch_anim_timer > 0.0f) {
		a->punch_anim_timer -= dt;
		if (a->punch_anim_timer < 0.0f)
			a->punch_anim_timer = 0.0f;
	}
	if (a->punch_combo_timer > 0.0f) {
		a->punch_combo_timer -= dt;
		if (a->punch_combo_timer < 0.0f)
			a->punch_combo_timer = 0.0f;
	}
	if (a->rmb_cooldown > 0.0f) { a->rmb_cooldown -= dt; if (a->rmb_cooldown < 0.0f) a->rmb_cooldown = 0.0f; }
	if (a->special_cooldown > 0.0f) { a->special_cooldown -= dt; if (a->special_cooldown < 0.0f) a->special_cooldown = 0.0f; }
	if (a->shockwave_cd > 0.0f) { a->shockwave_cd -= dt; if (a->shockwave_cd < 0.0f) a->shockwave_cd = 0.0f; }
	if (a->shockwave_active > 0.0f) { a->shockwave_active -= dt; if (a->shockwave_active < 0.0f) a->shockwave_active = 0.0f; }
	if (a->speed_boost_timer > 0.0f) { a->speed_boost_timer -= dt; if (a->speed_boost_timer < 0.0f) a->speed_boost_timer = 0.0f; }
	if (a->kind == CHAR_VIPER && a->rock_charges < a->rock_max_charges) {
		a->rock_recharge_timer += dt;
		while (a->rock_recharge_timer >= a->rock_recharge_time && a->rock_charges < a->rock_max_charges) {
			a->rock_recharge_timer -= a->rock_recharge_time;
			a->rock_charges++;
		}
		if (a->rock_charges >= a->rock_max_charges) a->rock_recharge_timer = 0.0f;
	}
	if (a->kind == CHAR_VIPER) {
		if (a->float_cooldown > 0.0f) { a->float_cooldown -= dt; if (a->float_cooldown < 0.0f) a->float_cooldown = 0.0f; }
		if (a->float_active) {
			a->float_timer -= dt;
			if (a->float_timer <= 0.0f) { a->float_timer = 0.0f; a->float_active = false; a->float_cooldown = VIPER_FLOAT_COOLDOWN; }
		}
		if (a->body.grounded && !a->float_active && a->float_cooldown <= 0.0f)
			a->float_timer = VIPER_FLOAT_MAX_TIME;
	}
	if (a->lunge_timer > 0.0f) {
		a->lunge_timer -= dt;
		a->body.vel[0] = a->lunge_dir[0];
		a->body.vel[2] = a->lunge_dir[2];
		if (a->lunge_timer <= 0.0f) { a->lunge_timer = 0.0f; }
	}
	if (a->laser_beam_timer > 0.0f) {
		a->laser_beam_timer -= dt;
		if (a->laser_beam_timer <= 0.0f) {
			a->laser_beam_timer = 0.0f;
			a->laser_beam_active = false;
		}
	}
	if (a->slow_timer > 0.0f) {
		a->slow_timer -= dt;
		if (a->slow_timer < 0.0f)
			a->slow_timer = 0.0f;
	}
}

static void camera_follow(struct app *a, float dt)
{
	vec3 target;
	vec3 back;
	float k = 1.0f - expf(-CAM_SMOOTH * dt);
	float want = CAM_DISTANCE;
	float rate, kd;

	target[0] = a->krisp.body.pos[0];
	target[1] = a->krisp.body.pos[1] + CAM_TARGET_HEIGHT + a->cam_lean;
	target[2] = a->krisp.body.pos[2];

	for (int i = 0; i < 3; i++)
		a->cam_target[i] += (target[i] - a->cam_target[i]) * k;

	glm_vec3_negate_to(a->camera.forward, back);
	{
		float hit = level_ray_distance(&a->level, a->cam_target, back,
					       CAM_DISTANCE, CAM_COLLIDE_PAD);

		if (hit < CAM_DISTANCE)
			want = hit - CAM_COLLIDE_PAD * 0.5f;
		if (want < CAM_MIN_DIST)
			want = CAM_MIN_DIST;
	}

	rate = want < a->cam_dist ? CAM_ZOOM_IN_SPEED : CAM_ZOOM_OUT_SPEED;
	kd = 1.0f - expf(-rate * dt);
	a->cam_dist += (want - a->cam_dist) * kd;

	glm_vec3_scale(back, a->cam_dist, back);
	glm_vec3_add(a->cam_target, back, a->camera.pos);
}

static void idle_look_anim(const struct app *a, int *anim, float *anim_time)
{
	float slot = IDLE_LOOK_SLOT_TIME;
	float t = fmodf((float)a->sim_time, slot * 2.0f);
	float local = fmodf(t, slot);
	int pick = (t < slot) ? a->player_anim_idle_left : a->player_anim_idle_right;
	float dur = model_anim_duration(&a->player_model, pick);

	*anim = pick;
	if (dur > 0.05f) {
		float max_t = dur - IDLE_LOOK_CLIP_EPS;
		if (max_t < 0.0f)
			max_t = 0.0f;
		*anim_time = (local < max_t) ? local : max_t;
	} else {
		*anim_time = fmodf((float)a->sim_time, 1.0f);
	}
	if (*anim < 0)
		*anim = a->player_anim_idle;
}

static void app_start_round(struct app *a)
{
	match_begin_round(&a->match);
	match_reset_round(a);
}

static void app_finish_round(struct app *a, bool player_won)
{
	match_end_round(&a->match, player_won);
}

static void do_aoe(struct app *a, struct actor *owner, vec3 center, float radius, float damage, float knockback, float stun, float slow)
{
	int bi;
	for (bi = 0; bi < a->bot_count; bi++) {
		struct actor *t = (owner == &a->krisp) ? &a->bots[bi] : &a->krisp;
		vec3 tc, to; float d;
		if (!t->alive) continue;
		glm_vec3_copy((float[]){t->body.pos[0], t->body.pos[1] + t->body.height*0.5f, t->body.pos[2]}, tc);
		glm_vec3_sub(tc, center, to);
		d = glm_vec3_norm(to);
		if (d <= radius + t->body.radius) {
			vec3 dir = {0,0,1};
			if (d > 0.0001f) glm_vec3_scale(to, 1.0f/d, dir);
			actor_apply_smash_hit(t, dir, damage, knockback, knockback * 0.35f, stun, slow);
		}
		if (owner != &a->krisp) break; /* owner is bot: only hit krisp */
	}
}


static void do_ace_shockwave(struct app *a, struct actor *owner)
{
	vec3 center = { owner->body.pos[0], owner->body.pos[1] + owner->body.height * 0.45f, owner->body.pos[2] };
	spawn_explosion_fx(a, center, ACE_SHOCKWAVE_RADIUS * 0.55f);
	do_aoe(a, owner, center, ACE_SHOCKWAVE_RADIUS, ACE_SHOCKWAVE_DAMAGE, ACE_SHOCKWAVE_KB, 0.0f, 0.0f);
}
static void do_cone_blast(struct app *a, struct actor *owner, vec3 origin, vec3 dir, int pellets, float spread, float range, float damage, float knockback)
{
	int p;
	for (p = 0; p < pellets; p++) {
		vec3 d;
		float ang = ((float)p / (float)(pellets > 1 ? pellets - 1 : 1) - 0.5f) * spread * (float)pellets;
		float cs = cosf(ang), sn = sinf(ang);
		d[0] = dir[0]*cs + dir[2]*sn;
		d[1] = dir[1];
		d[2] = -dir[0]*sn + dir[2]*cs;
		glm_vec3_normalize(d);
		if (owner == &a->krisp) {
			int bi;
			for (bi=0; bi<a->bot_count; bi++) {
				struct actor *t=&a->bots[bi]; vec3 to; float tdist;
				if (!t->alive) continue;
				glm_vec3_sub((vec3){t->body.pos[0], t->body.pos[1]+t->body.height*0.5f, t->body.pos[2]}, origin, to);
				tdist = glm_vec3_norm(to);
				if (tdist > range) continue;
				if (glm_vec3_dot(to, d) / (tdist > 0.0001f?tdist:1.0f) > 0.92f) {
					float wall = level_ray_distance(&a->level, origin, d, tdist, 0.0f);
					if (wall >= tdist - 0.1f) actor_apply_smash_hit(t, d, damage, knockback, 1.0f, 0.0f, 0.0f);
				}
			}
		} else {
			struct actor *t=&a->krisp; vec3 to; float tdist;
			if (t->alive) {
				glm_vec3_sub((vec3){t->body.pos[0], t->body.pos[1]+t->body.height*0.5f, t->body.pos[2]}, origin, to);
				tdist = glm_vec3_norm(to);
				if (tdist <= range && glm_vec3_dot(to, d) / (tdist > 0.0001f?tdist:1.0f) > 0.92f) {
					float wall = level_ray_distance(&a->level, origin, d, tdist, 0.0f);
					if (wall >= tdist - 0.1f) actor_apply_smash_hit(t, d, damage, knockback, 1.0f, 0.0f, 0.0f);
				}
			}
		}
	}
}

enum { AI_MODE_APPROACH=0, AI_MODE_STRAFE=1, AI_MODE_RETREAT=2, AI_MODE_PRESSURE=3, AI_MODE_RUSH=4 };

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static float bot_ai_norm(const struct actor *bot) { return clampf((float)bot->ai_level / 5.0f, 0.0f, 1.0f); }

static bool bot_has_los(const struct app *a, vec3 origin, vec3 target)
{
	vec3 dir; float dist, wall;
	glm_vec3_sub(target, origin, dir);
	dist = glm_vec3_norm(dir);
	if (dist <= 0.001f) return true;
	glm_vec3_scale(dir, 1.0f / dist, dir);
	wall = level_ray_distance(&a->level, origin, dir, dist, 0.0f);
	return wall >= dist - 0.05f;
}

static bool bot_ground_ahead(const struct app *a, struct actor *bot, vec3 dir, float dist)
{
	vec3 probe;
	vec3 min, max;
	int b;
	glm_vec3_copy(bot->body.pos, probe);
	probe[0] += dir[0] * dist;
	probe[2] += dir[2] * dist;
	probe[1] += 0.2f;
	min[0] = probe[0] - bot->body.radius; min[1] = probe[1] - 1.5f; min[2] = probe[2] - bot->body.radius;
	max[0] = probe[0] + bot->body.radius; max[1] = probe[1] + 0.1f; max[2] = probe[2] + bot->body.radius;
	for (b = 0; b < a->level.count; b++) {
		const struct box *bx = &a->level.boxes[b];
		if (min[0] < bx->max[0] && max[0] > bx->min[0] && min[1] < bx->max[1] && max[1] > bx->min[1] && min[2] < bx->max[2] && max[2] > bx->min[2])
			return true;
	}
	return false;
}

static bool bot_blocked_ahead(const struct app *a, struct actor *bot, vec3 dir, float dist)
{
	vec3 probe;
	glm_vec3_copy(bot->body.pos, probe);
	probe[0] += dir[0] * dist;
	probe[2] += dir[2] * dist;
	return player_blocked_at(&bot->body, &a->level, probe);
}

static void bot_do_flash(struct app *a, struct actor *bot, vec3 dir)
{
	vec3 oldp = { bot->body.pos[0], bot->body.pos[1], bot->body.pos[2] };
	bot->body.pos[0] += dir[0] * FLASH_DISTANCE;
	bot->body.pos[2] += dir[2] * FLASH_DISTANCE;
	if (player_blocked_at(&bot->body, &a->level, bot->body.pos)) {
		glm_vec3_copy(oldp, bot->body.pos);
	} else {
		bot->flash_charges--;
		bot->ai_dodge_cd = AI_DODGE_COOLDOWN;
		glm_vec3_copy(bot->body.pos, a->flash_fx_start);
		glm_vec3_copy(bot->body.pos, a->flash_fx_end);
		a->flash_fx_timer = FLASH_FX_DURATION;
	}
}

static void bot_pick_aim_point(struct app *a, struct actor *bot, int bi, const vec3 target_pos, const vec3 target_vel, float dist_to_target, vec3 out, bool projectile, float proj_speed)
{
	float skill = bot_ai_norm(bot);
	float lead_t = 0.0f;
	float err = (AI_AIM_ERROR_MAX * (1.0f - skill) + (1.0f - bot->ai_confidence) * 0.18f);
	float panic = (bot->damage_pct > AI_RETREAT_PCT) ? AI_PANIC_AIM_ADD * (1.0f - skill) * clampf((bot->damage_pct - AI_RETREAT_PCT) / 80.0f, 0.0f, 1.0f) : 0.0f;
	out[0] = target_pos[0];
	out[1] = target_pos[1];
	out[2] = target_pos[2];
	if (projectile && proj_speed > 0.1f) {
		lead_t = clampf(dist_to_target / proj_speed, 0.0f, AI_AIM_LEAD_MAX);
		out[0] += target_vel[0] * lead_t * (0.20f + 0.60f * skill);
		out[1] += target_vel[1] * lead_t * (0.05f + 0.20f * skill);
		out[2] += target_vel[2] * lead_t * (0.20f + 0.60f * skill);
		if (skill < 0.6f) { out[0] += target_vel[0] * 0.05f * (0.6f - skill); out[2] += target_vel[2] * 0.05f * (0.6f - skill); }
	} else {
		lead_t = clampf(dist_to_target * 0.015f, 0.0f, 0.12f);
		out[0] += target_vel[0] * lead_t * skill;
		out[2] += target_vel[2] * lead_t * skill;
	}
	if (proj_speed > 1.0f && proj_speed < 20.0f && bot->kind == CHAR_VIPER)
		out[1] = target_pos[1] - 0.45f + AI_ROCK_AIM_HEIGHT;
	err += panic;
	out[0] += bot->ai_aim_offset[0] * err;
	out[1] += bot->ai_aim_offset[1] * err * 0.35f;
	out[2] += bot->ai_aim_offset[2] * err;
	if (skill < 0.99f) {
		float t = (float)a->sim_time * (0.9f + 0.3f * (float)bot->ai_level);
		float phase = (float)bi * 2.1f;
		out[0] += sinf(t * 1.1f + phase) * err * 0.35f;
		out[2] += cosf(t * 1.3f + phase) * err * 0.35f;
	}
}

static void bot_ai_update_one(struct app *a, struct actor *bot, int bi, float dt)
{
	struct actor *target = &a->krisp;
	vec3 to, to2, dir, side, origin, target_center, aim;
	float d2, d, skill, think_dt;
	bool los;
	float self_pct;
	float target_pct;
	float ideal_min, ideal_max;
	float spd;
	float inertia;
	float max_turn;
	float desired_yaw;

	if (!bot->alive) return;
	actor_tick_timers(bot, dt);
	{
		float bspd = sqrtf(bot->body.vel[0]*bot->body.vel[0] + bot->body.vel[2]*bot->body.vel[2]);
		float ar = (bot->body.grounded && bspd > 0.3f) ? (PLAYER_ANIM_RUN_SPEED * (bspd / RUN_SPEED)) : PLAYER_ANIM_IDLE_SPEED;
		if (ar < 0.05f) ar = 0.05f;
		if (ar > PLAYER_ANIM_MAX_RATE) ar = PLAYER_ANIM_MAX_RATE;
		bot->anim_time += dt * ar;
	}

	if (bot->stun_timer > 0.0f) {
		bot->stun_timer -= dt;
		if (bot->stun_timer < 0.0f) bot->stun_timer = 0.0f;
		bot->body.vel[0] = 0.0f;
		bot->body.vel[2] = 0.0f;
		actor_simple_physics(bot, &a->level, dt);
		if (actor_is_out(bot)) { bot->alive = false; }
		return;
	}

	skill = bot_ai_norm(bot);
	think_dt = AI_THINK_DT_MAX - (AI_THINK_DT_MAX - AI_THINK_DT_MIN) * skill;
	bot->ai_think_timer -= dt;
	bot->ai_strafe_timer -= dt;
	bot->ai_jump_cd -= dt; if (bot->ai_jump_cd < 0.0f) bot->ai_jump_cd = 0.0f;
	bot->ai_dodge_cd -= dt; if (bot->ai_dodge_cd < 0.0f) bot->ai_dodge_cd = 0.0f;
	bot->ai_commit_timer -= dt; if (bot->ai_commit_timer < 0.0f) bot->ai_commit_timer = 0.0f;
	bot->ai_hesitate_timer -= dt; if (bot->ai_hesitate_timer < 0.0f) bot->ai_hesitate_timer = 0.0f;
	bot->ai_next_aim_shift -= dt;
	bot->ai_seen_timer += dt;

	/* flash recharge */
	if (bot->has_flash && bot->flash_charges < bot->flash_max_charges) {
		bot->flash_recharge_timer += dt;
		while (bot->flash_recharge_timer >= bot->flash_recharge_time && bot->flash_charges < bot->flash_max_charges) {
			bot->flash_recharge_timer -= bot->flash_recharge_time;
			bot->flash_charges++;
		}
		if (bot->flash_charges >= bot->flash_max_charges) bot->flash_recharge_timer = 0.0f;
	}

	/* personality (stable per round, derived from spawn/identity) */
	if (bot->ai_personality == 0.0f) bot->ai_personality = sinf((float)(bi + 1) * 2.37f + bot->tint[0] * 3.1f);

	/* aim drift target */
	if (bot->ai_next_aim_shift <= 0.0f) {
		float mag = 0.35f + (1.0f - skill) * 0.65f;
		bot->ai_aim_offset_target[0] = sinf((float)a->sim_time * 1.3f + (float)bi * 1.7f) * mag;
		bot->ai_aim_offset_target[1] = cosf((float)a->sim_time * 0.9f + (float)bi * 2.3f) * mag;
		bot->ai_aim_offset_target[2] = cosf((float)a->sim_time * 1.1f + (float)bi * 1.1f) * mag;
		bot->ai_next_aim_shift = 0.18f + (1.0f - skill) * 0.45f;
	}
	{
		float ak = 1.0f - expf(-AI_AIM_DRIFT_SPEED * dt);
		bot->ai_aim_offset[0] += (bot->ai_aim_offset_target[0] - bot->ai_aim_offset[0]) * ak;
		bot->ai_aim_offset[1] += (bot->ai_aim_offset_target[1] - bot->ai_aim_offset[1]) * ak;
		bot->ai_aim_offset[2] += (bot->ai_aim_offset_target[2] - bot->ai_aim_offset[2]) * ak;
	}

	glm_vec3_sub(target->body.pos, bot->body.pos, to);
	bot->ai_target_dy = to[1];
	to2[0]=to[0]; to2[1]=0.0f; to2[2]=to[2];
	d2 = glm_vec3_norm(to2);
	d = d2;
	bot->ai_target_dist = d;
	if (d > 0.0001f) { dir[0]=to2[0]/d; dir[1]=0.0f; dir[2]=to2[2]/d; }
	else { dir[0]=sinf(bot->ai_face_yaw); dir[1]=0.0f; dir[2]=cosf(bot->ai_face_yaw); }

	origin[0] = bot->body.pos[0]; origin[1] = bot->body.pos[1] + bot->body.height*0.6f; origin[2] = bot->body.pos[2];
	target_center[0] = target->body.pos[0]; target_center[1] = target->body.pos[1] + target->body.height*0.55f; target_center[2] = target->body.pos[2];
	los = target->alive && bot_has_los(a, origin, target_center);
	bot->ai_has_los = los;
	if (los) {
		bot->ai_seen_timer = 0.0f;
		bot->ai_confidence += AI_CONFIDENCE_GAIN * dt;
		glm_vec3_copy(target->body.pos, bot->ai_last_seen_pos);
		glm_vec3_copy(target->body.vel, bot->ai_last_seen_vel);
	} else {
		bot->ai_confidence -= AI_CONFIDENCE_DECAY * dt * (0.7f + (1.0f - skill) * 0.8f);
	}
	bot->ai_confidence = clampf(bot->ai_confidence, 0.0f, 1.0f);

	/* use last seen when confidence remains */
	if (!los && bot->ai_seen_timer < AI_SEEN_MEMORY && bot->ai_confidence > 0.15f) {
		vec3 mem; glm_vec3_sub(bot->ai_last_seen_pos, bot->body.pos, mem); mem[1]=0; d = glm_vec3_norm(mem);
		if (d > 0.0001f) { dir[0]=mem[0]/d; dir[1]=0; dir[2]=mem[2]/d; }
		bot->ai_target_dist = d;
	} else if (!los) {
		/* lost target: slow search */
		if (bot->ai_strafe_timer <= 0.0f) bot->ai_strafe_dir = -bot->ai_strafe_dir;
	}

	/* smooth facing (human turn rate) */
	desired_yaw = atan2f(dir[0], dir[2]);
	{
		float dy = desired_yaw - bot->ai_face_yaw;
		while (dy > 3.14159265f) dy -= 6.2831853f;
		while (dy < -3.14159265f) dy += 6.2831853f;
		max_turn = (2.5f + 4.5f * skill) * dt;
		if (dy > max_turn) dy = max_turn;
		if (dy < -max_turn) dy = -max_turn;
		bot->ai_face_yaw += dy;
		bot->facing = bot->ai_face_yaw;
		dir[0] = sinf(bot->ai_face_yaw); dir[1]=0.0f; dir[2] = cosf(bot->ai_face_yaw);
	}

	/* stuck detection */
	{
		vec3 moved; glm_vec3_sub(bot->body.pos, bot->ai_last_pos, moved); moved[1]=0.0f;
		if (glm_vec3_norm(moved) < 0.01f && bot->ai_target_dist > 2.0f) bot->ai_stuck_timer += dt; else bot->ai_stuck_timer = 0.0f;
		glm_vec3_copy(bot->body.pos, bot->ai_last_pos);
	}

	if (bot->ai_strafe_timer <= 0.0f) {
		float rnd = sinf((float)a->sim_time * (1.1f + skill) + (float)bi * 2.4f);
		bot->ai_strafe_dir = (rnd > (bot->ai_personality * 0.1f)) ? 1.0f : -1.0f;
		bot->ai_strafe_timer = AI_STRAFE_SWITCH_MIN + (AI_STRAFE_SWITCH_MAX - AI_STRAFE_SWITCH_MIN) * (0.45f + 0.55f * (1.0f - skill)) * (0.6f + 0.4f * fabsf(sinf((float)bi + (float)a->sim_time * 0.7f)));
	}

	self_pct = bot->damage_pct;
	target_pct = target ? target->damage_pct : 0.0f;
	ideal_min = AI_CLOSE_RANGE; ideal_max = AI_MID_RANGE;
	if (bot->kind == CHAR_ACE) { ideal_min = 3.2f; ideal_max = 8.5f; }
	else if (bot->kind == CHAR_TANK) { ideal_min = 1.2f; ideal_max = 3.2f; }
	else if (bot->kind == CHAR_VIPER) { ideal_min = 5.5f; ideal_max = 11.5f; }
	ideal_min += bot->ai_personality * 0.4f;
	ideal_max += bot->ai_personality * 0.6f;

	/* periodic decision (slower / human) */
	if (bot->ai_think_timer <= 0.0f || bot->ai_commit_timer <= 0.0f) {
		float noise = sinf((float)a->sim_time * 2.3f + (float)bi * 4.1f);
		bot->ai_think_timer = think_dt * (0.85f + 0.3f * (1.0f - skill));
		bot->ai_commit_timer = AI_COMMIT_TIME + (1.0f - skill) * 0.25f;
		bot->ai_want_primary = 0.0f; bot->ai_want_secondary = 0.0f; bot->ai_want_special = 0.0f; bot->ai_want_utility = 0.0f; bot->ai_want_jump = 0.0f;

		(void)target_pct;
		if (self_pct > AI_RETREAT_PCT && target->alive && d < ideal_max) bot->ai_mode = AI_MODE_RETREAT;
		else if (bot->kind == CHAR_TANK && d > 2.8f && self_pct < 150.0f) bot->ai_mode = AI_MODE_RUSH;
		else if (d > ideal_max) bot->ai_mode = AI_MODE_APPROACH;
		else if (d < ideal_min) bot->ai_mode = (bot->kind == CHAR_TANK && self_pct < 130.0f) ? AI_MODE_PRESSURE : AI_MODE_RETREAT;
		else bot->ai_mode = AI_MODE_STRAFE;

		/* occasional human mistake: wrong mode */
		if (fabsf(noise) > (0.92f - AI_DECISION_NOISE * (1.0f - skill))) {
			if (bot->ai_mode == AI_MODE_APPROACH) bot->ai_mode = AI_MODE_STRAFE;
			else if (bot->ai_mode == AI_MODE_STRAFE) bot->ai_mode = AI_MODE_APPROACH;
		}
		/* hesitation */
		if (bot->ai_hesitate_timer <= 0.0f && (1.0f - skill) * AI_HESITATION_MAX > 0.05f) {
			float h = (sinf((float)a->sim_time * 3.7f + (float)bi * 5.3f) * 0.5f + 0.5f);
			if (h < (1.0f - skill) * AI_HESITATION_MAX * 0.25f) bot->ai_hesitate_timer = 0.12f + (1.0f - skill) * 0.25f;
		}

		/* ability intent */
		if (target->alive) {
			if (bot->kind == CHAR_ACE) {
				bot->ai_want_secondary = (los && d < LASER_RANGE && bot->laser_energy > bot->laser_energy_max * (AI_ACE_LASER_MIN_ENERGY + (1.0f-skill)*0.15f)) ? 1.0f : 0.0f;
				bot->ai_want_special = (d < 9.0f && bot->pulse_cooldown <= 0.0f && bot->body.grounded && los && bot->ai_confidence > 0.35f) ? 1.0f : 0.0f;
				bot->ai_want_primary = (d < DUMMY_PUNCH_RANGE + 0.3f) ? 1.0f : 0.0f;
			} else if (bot->kind == CHAR_TANK) {
				bot->ai_want_primary = (d < 2.0f) ? 1.0f : 0.0f;
				bot->ai_want_secondary = (d < TANK_BLAST_RANGE && los && bot->ai_confidence > 0.25f) ? 1.0f : 0.0f;
				bot->ai_want_special = (d < 2.6f && los) ? 1.0f : 0.0f;
				bot->ai_want_utility = (d > 4.5f && d < 8.0f && bot->flash_charges > 0 && bot->ai_mode == AI_MODE_RUSH) ? 1.0f : 0.0f;
			} else if (bot->kind == CHAR_VIPER) {
				bot->ai_want_primary = (d < DUMMY_PUNCH_RANGE) ? 1.0f : 0.0f;
				bot->ai_want_secondary = (d < 16.0f && bot->rock_charges > (AI_ROCK_RESERVE - 1) && (los || bot->ai_confidence > 0.45f)) ? 1.0f : 0.0f;
				bot->ai_want_special = (bot->special_cooldown <= 0.0f && (d < 3.0f || bot->body.pos[1] < target->body.pos[1] - 1.0f || (self_pct > AI_RETREAT_PCT && d < 4.0f))) ? 1.0f : 0.0f;
				bot->ai_want_utility = (!bot->body.grounded && bot->float_cooldown <= 0.0f && bot->float_timer > 0.2f && bot->body.pos[1] > target->body.pos[1] + 0.5f) ? 1.0f : 0.0f;
			}
		}

		/* dodge / jump intent */
		if (bot->body.grounded && bot->ai_jump_cd <= 0.0f) {
			if (bot->ai_target_dy > 1.2f && d < 8.0f) bot->ai_want_jump = 1.0f;
			else if (bot_blocked_ahead(a, bot, dir, 0.8f)) bot->ai_want_jump = 1.0f;
			else if (bot->ai_stuck_timer > 0.25f) bot->ai_want_jump = 1.0f;
			/* sometimes miss jump */
			if (bot->ai_want_jump > 0.5f && sinf((float)a->sim_time * 5.1f + (float)bi) > 0.98f - skill*0.02f) bot->ai_want_jump = 0.0f;
		}
	}

	/* movement */
	side[0] = -dir[2]; side[1] = 0.0f; side[2] = dir[0];
	glm_vec3_zero(bot->ai_move_dir);
	if (bot->ai_hesitate_timer <= 0.0f) {
		if (bot->ai_mode == AI_MODE_APPROACH || bot->ai_mode == AI_MODE_RUSH) {
			glm_vec3_copy(dir, bot->ai_move_dir);
			if (bot->ai_mode == AI_MODE_APPROACH) { bot->ai_move_dir[0] += side[0] * 0.25f * bot->ai_strafe_dir; bot->ai_move_dir[2] += side[2] * 0.25f * bot->ai_strafe_dir; }
		} else if (bot->ai_mode == AI_MODE_RETREAT) {
			bot->ai_move_dir[0] = -dir[0] + side[0] * 0.45f * bot->ai_strafe_dir;
			bot->ai_move_dir[2] = -dir[2] + side[2] * 0.45f * bot->ai_strafe_dir;
		} else if (bot->ai_mode == AI_MODE_STRAFE || bot->ai_mode == AI_MODE_PRESSURE) {
			bot->ai_move_dir[0] = side[0] * bot->ai_strafe_dir + dir[0] * ((d > ideal_max-0.5f) ? 0.35f : (d < ideal_min+0.3f ? -0.35f : 0.0f));
			bot->ai_move_dir[2] = side[2] * bot->ai_strafe_dir + dir[2] * ((d > ideal_max-0.5f) ? 0.35f : (d < ideal_min+0.3f ? -0.35f : 0.0f));
		}
	}
	if (glm_vec3_norm2(bot->ai_move_dir) > 0.0001f) glm_vec3_normalize(bot->ai_move_dir);

	/* hazard avoidance */
	if (glm_vec3_norm2(bot->ai_move_dir) > 0.0001f) {
		vec3 ahead = { bot->ai_move_dir[0], 0.0f, bot->ai_move_dir[2] };
		if (!bot_ground_ahead(a, bot, ahead, 1.0f) && bot->body.grounded) {
			if (bot->has_flash && bot->flash_charges > 0 && bot->ai_dodge_cd <= 0.0f && target->alive) {
				vec3 back = { -ahead[0], 0.0f, -ahead[2] };
				bot_do_flash(a, bot, back);
			}
			bot->ai_move_dir[0] -= ahead[0] * 1.5f;
			bot->ai_move_dir[2] -= ahead[2] * 1.5f;
			if (bot->ai_mode == AI_MODE_RUSH || bot->ai_mode == AI_MODE_APPROACH) bot->ai_want_jump = 1.0f;
			if (glm_vec3_norm2(bot->ai_move_dir) > 0.0001f) glm_vec3_normalize(bot->ai_move_dir);
			else { bot->ai_move_dir[0] = -dir[0]; bot->ai_move_dir[2] = -dir[2]; }
		}
	}

	spd = 2.6f + (float)bot->ai_level * 0.75f;
	if (bot->kind == CHAR_TANK) spd *= 0.92f;
	if (bot->kind == CHAR_VIPER) spd *= 1.02f;
	if (bot->slow_timer > 0.0f) spd *= LASER_SLOW_FACTOR;
	if (bot->ai_mode == AI_MODE_RETREAT) spd *= 1.02f;
	if (bot->ai_mode == AI_MODE_RUSH) spd *= 1.08f;
	/* movement inertia (human smoothness) */
	{
		float target_vx = bot->ai_move_dir[0] * spd;
		float target_vz = bot->ai_move_dir[2] * spd;
		inertia = 1.0f - expf(-(AI_MOVE_INERTIA - (1.0f-skill)*2.5f) * dt);
		bot->body.vel[0] += (target_vx - bot->body.vel[0]) * inertia;
		bot->body.vel[2] += (target_vz - bot->body.vel[2]) * inertia;
	}

	/* jumping */
	if (bot->ai_want_jump && bot->body.grounded && bot->ai_jump_cd <= 0.0f) {
		bot->body.vel[1] = JUMP_SPEED * bot->body.vertical_mult * (0.95f + 0.03f * skill);
		bot->body.grounded = false;
		bot->ai_jump_cd = AI_JUMP_COOLDOWN + (1.0f-skill)*0.12f;
	}

	/* tactical flash */
	if (bot->has_flash && bot->flash_charges > 0 && bot->ai_dodge_cd <= 0.0f && target->alive) {
		vec3 fdir = { dir[0], 0.0f, dir[2] };
		bool do_flash = false;
		if (bot->ai_mode == AI_MODE_RETREAT && d < 2.8f && bot->ai_confidence > 0.2f) { fdir[0] = -dir[0]; fdir[2] = -dir[2]; do_flash = true; }
		else if (bot->ai_mode == AI_MODE_RUSH && d > 5.0f && d < 9.0f && los && skill > 0.35f) { do_flash = (sinf((float)a->sim_time + (float)bi) > 0.2f); }
		else if (bot->kind == CHAR_TANK && bot->ai_want_utility > 0.5f && d > 4.0f) { do_flash = true; }
		else if (bot->ai_stuck_timer > 0.45f) { fdir[0] = side[0] * bot->ai_strafe_dir; fdir[2] = side[2] * bot->ai_strafe_dir; do_flash = true; }
		if (do_flash && glm_vec3_norm2(fdir) > 0.0001f) { glm_vec3_normalize(fdir); if (bot_ground_ahead(a, bot, fdir, FLASH_DISTANCE * 0.8f) || !bot->body.grounded) bot_do_flash(a, bot, fdir); }
	}

	actor_simple_physics(bot, &a->level, dt);

	/* Viper float (AI) */
	if (bot->kind == CHAR_VIPER) {
		if (bot->body.grounded) {
			bot->float_active = false;
			if (bot->float_cooldown <= 0.0f) bot->float_timer = VIPER_FLOAT_MAX_TIME;
		} else if (bot->ai_want_utility > 0.5f && bot->float_cooldown <= 0.0f && bot->float_timer > 0.2f) {
			bot->float_active = true;
		} else if (bot->float_active && (bot->float_timer <= 0.0f || bot->body.vel[1] > -0.5f)) {
			if (bot->float_active) { bot->float_active = false; bot->float_cooldown = VIPER_FLOAT_COOLDOWN; }
		}
		if (bot->float_active && !bot->body.grounded && bot->body.vel[1] < VIPER_FLOAT_FALL_SPEED) bot->body.vel[1] = VIPER_FLOAT_FALL_SPEED;
	}

	/* combat */
	if (!target->alive) return;

	/* aim point (from last seen/real pos depending on confidence) */
	{
		vec3 aim_pos = { target->body.pos[0], target->body.pos[1] + target->body.height * 0.55f, target->body.pos[2] };
		vec3 aim_vel = { target->body.vel[0], target->body.vel[1], target->body.vel[2] };
		if (!los && bot->ai_confidence > 0.15f) {
			aim_pos[0] = bot->ai_last_seen_pos[0]; aim_pos[1] = bot->ai_last_seen_pos[1] + target->body.height * 0.45f; aim_pos[2] = bot->ai_last_seen_pos[2];
			aim_vel[0] = bot->ai_last_seen_vel[0] * 0.5f; aim_vel[1] = 0; aim_vel[2] = bot->ai_last_seen_vel[2] * 0.5f;
		}
		bot_pick_aim_point(a, bot, bi, aim_pos, aim_vel, d, aim, bot->kind == CHAR_VIPER && bot->ai_want_secondary > 0.5f, VIPER_ROCK_SPEED);
	}

	/* occasional human miss: skip firing window */
	{
		float miss = (1.0f - skill) * AI_MISS_CHANCE_MAX;
		if (miss > 0.0f && (sinf((float)a->sim_time * 7.3f + (float)bi * 3.7f) * 0.5f + 0.5f) < miss * 0.08f) {
			bot->ai_want_primary = 0.0f;
			bot->ai_want_secondary *= 0.5f;
		}
	}

	/* primary */
	{
		vec3 atk_dir = { dir[0], 0.0f, dir[2] };
		if (glm_vec3_norm2(atk_dir) < 0.0001f) { atk_dir[0]=0; atk_dir[2]=1; }
		if (bot->kind == CHAR_TANK) {
			if (bot->ai_want_primary > 0.5f && d < 2.0f && bot->punch_cooldown <= 0.0f) { bot->punch_cooldown = TANK_SLAM_COOLDOWN; bot->punch_anim_timer = PUNCH_ANIM_TIME; do_aoe(a, bot, (vec3){bot->body.pos[0]+atk_dir[0]*1.2f, bot->body.pos[1]+0.2f, bot->body.pos[2]+atk_dir[2]*1.2f}, TANK_SLAM_RADIUS, TANK_SLAM_DAMAGE, TANK_SLAM_KB, 0.0f, 0.0f); }
		} else if (bot->kind == CHAR_VIPER) {
			if (bot->ai_want_primary > 0.5f && d < DUMMY_PUNCH_RANGE && bot->punch_cooldown <= 0.0f) actor_try_punch(bot, target, atk_dir, DUMMY_PUNCH_RANGE, DUMMY_PUNCH_RADIUS*0.8f, VIPER_JAB_KB, PUNCH_UPWARD*0.5f, VIPER_JAB_DAMAGE, PUNCH_ANIM_TIME*0.6f, VIPER_JAB_COOLDOWN);
		} else {
			if (bot->ai_want_primary > 0.5f && d < DUMMY_PUNCH_RANGE && bot->has_punch) actor_try_punch(bot, target, atk_dir, DUMMY_PUNCH_RANGE, DUMMY_PUNCH_RADIUS, bot->punch_knockback, DUMMY_PUNCH_UPWARD, bot->punch_damage, DUMMY_PUNCH_ANIM_TIME, DUMMY_PUNCH_COOLDOWN);
		}
	}

	/* secondary / laser */
	if (bot->kind == CHAR_ACE && bot->has_laser) {
		vec3 muzzle, ldir, ltarget; float ldist, wall;
		robot_world_pos(bot, muzzle); muzzle[1] += LASER_MUZZLE_OFFSET_Y;
		ltarget[0] = aim[0]; ltarget[1] = target->body.pos[1] + target->body.height * 0.5f; ltarget[2] = aim[2];
		if (!los && bot->ai_confidence < 0.25f) { ltarget[0] = bot->ai_last_seen_pos[0]; ltarget[2] = bot->ai_last_seen_pos[2]; }
		glm_vec3_sub(ltarget, muzzle, ldir); ldist = glm_vec3_norm(ldir);
		if (ldist > 0.001f) {
			glm_vec3_scale(ldir, 1.0f / ldist, ldir);
			wall = level_ray_distance(&a->level, muzzle, ldir, ldist, 0.0f);
			if (bot->ai_want_secondary > 0.5f && wall >= ldist - 0.05f && bot->laser_energy > 0.2f && d < LASER_RANGE) {
				bot->laser_beam_active = true;
				bot->laser_beam_timer = LASER_BEAM_TIME;
				glm_vec3_copy(muzzle, bot->laser_beam_start);
				glm_vec3_copy(ltarget, bot->laser_beam_end);
				bot->laser_energy -= bot->laser_drain_rate * dt * (0.5f + 0.5f * skill);
				if (bot->laser_energy < 0.0f) bot->laser_energy = 0.0f;
				{
					vec3 lkb = { ldir[0], 0.0f, ldir[2] };
					actor_apply_smash_hit(target, lkb, bot->laser_dps * dt * (0.30f + 0.70f * skill), 0.0f, 0.0f, 0.0f, LASER_SLOW_TIME);
					target->hit_flash = 0.06f;
				}
			} else {
				bot->laser_energy += bot->laser_regen_rate * dt;
				if (bot->laser_energy > bot->laser_energy_max) bot->laser_energy = bot->laser_energy_max;
			}
		}
	} else if (bot->kind == CHAR_ACE) {
		bot->laser_energy += bot->laser_regen_rate * dt;
		if (bot->laser_energy > bot->laser_energy_max) bot->laser_energy = bot->laser_energy_max;
	}

	/* specials / ranged */
	if (bot->kind == CHAR_ACE) {
		if (bot->pulse_cooldown <= 0.0f && bot->ai_want_special > 0.5f && d < 10.0f) {
			bool still = bot->body.grounded && fabsf(bot->body.vel[0]) <= PULSE_CAST_STILL_SPEED && fabsf(bot->body.vel[2]) <= PULSE_CAST_STILL_SPEED;
			if (!bot->pulse_charging && still && los && bot->ai_confidence > 0.35f) { bot->pulse_charging = true; bot->pulse_charge = 0.0f; }
			if (bot->pulse_charging) {
				bot->body.vel[0]=0; bot->body.vel[2]=0;
				if (!still || (!los && bot->ai_confidence < 0.2f)) { bot->pulse_charging=false; bot->pulse_charge=0; }
				else { bot->pulse_charge += dt; if (bot->pulse_charge >= PULSE_CAST_TIME) { vec3 pdir; glm_vec3_sub(aim, origin, pdir); if (glm_vec3_norm2(pdir)>0.0001f) glm_vec3_normalize(pdir); else glm_vec3_copy(dir,pdir); spawn_projectile(a, bot, 1, PROJ_PULSE, (vec3){bot->body.pos[0], bot->body.pos[1]+bot->body.height*0.7f, bot->body.pos[2]}, pdir, PULSE_SPEED, PULSE_LIFE, bot->pulse_radius, bot->pulse_damage, PULSE_STUN_TIME, 0.0f, PULSE_KNOCKBACK, false); bot->pulse_cooldown = bot->pulse_cooldown_max; bot->pulse_charge=0; bot->pulse_charging=false; } }
			}
		} else if (bot->pulse_charging && (bot->pulse_cooldown > 0.0f || d > 11.0f)) { bot->pulse_charging=false; bot->pulse_charge=0; }
		/* Ace shockwave: close AOE knockback to push targets off */
		if (bot->shockwave_cd <= 0.0f && d < ACE_SHOCKWAVE_RADIUS + target->body.radius + 0.3f) {
			float edge = RING_OUT_X - fabsf(target->body.pos[0]);
			float edgez = RING_OUT_Z - fabsf(target->body.pos[2]);
			float ed = edge < edgez ? edge : edgez;
			if (ed < 7.0f || target->damage_pct > 60.0f || d < 1.9f || bot->ai_want_primary > 0.5f) {
				bot->shockwave_cd = ACE_SHOCKWAVE_COOLDOWN;
				bot->shockwave_active = (float)ACE_SHOCKWAVE_ACTIVE_FRAMES * (float)FIXED_DT;
				do_ace_shockwave(a, bot);
			}
		}
	} else if (bot->kind == CHAR_TANK) {
		if (bot->rmb_cooldown <= 0.0f && bot->ai_want_secondary > 0.5f && d < TANK_BLAST_RANGE && los) { bot->rmb_cooldown = TANK_BLAST_COOLDOWN; do_cone_blast(a, bot, origin, dir, TANK_BLAST_PELLETS, TANK_BLAST_SPREAD, TANK_BLAST_RANGE, TANK_BLAST_DAMAGE, 5.0f); }
		if (bot->special_cooldown <= 0.0f && bot->ai_want_special > 0.5f && d < 2.6f) { bot->special_cooldown = TANK_QUAKE_COOLDOWN; do_aoe(a, bot, (vec3){bot->body.pos[0], bot->body.pos[1]+0.2f, bot->body.pos[2]}, TANK_QUAKE_RADIUS, TANK_QUAKE_DAMAGE, TANK_QUAKE_KB, 0.2f, 0.0f); }
	} else if (bot->kind == CHAR_VIPER) {
		if (bot->rock_charges > 0 && bot->ai_want_secondary > 0.5f && d < 16.0f && (los || bot->ai_confidence > 0.55f)) {
			vec3 rdir; glm_vec3_sub(aim, origin, rdir);
			if (glm_vec3_norm2(rdir) > 0.0001f) glm_vec3_normalize(rdir); else glm_vec3_copy(dir,rdir);
			/* sometimes bad timing / hold fire */
			if (!(skill < 0.5f && sinf((float)a->sim_time * 4.0f + (float)bi) > 0.7f)) {
				bot->rock_charges--;
				spawn_projectile(a, bot, 1, PROJ_ROCK, (vec3){bot->body.pos[0], bot->body.pos[1]+bot->body.height*0.7f, bot->body.pos[2]}, rdir, VIPER_ROCK_SPEED, 2.5f, VIPER_ROCK_RADIUS, VIPER_ROCK_DAMAGE, 0.0f, 0.0f, VIPER_ROCK_KB, false);
			}
		}
		if (bot->special_cooldown <= 0.0f && bot->ai_want_special > 0.5f) {
			bot->special_cooldown = VIPER_ROCKET_JUMP_COOLDOWN;
			bot->body.vel[1] = VIPER_ROCKET_JUMP_VEL;
			bot->body.grounded = false;
		}
	}

	/* ring out */
	if (actor_is_out(bot)) {
		bot->alive = false;
	}
}

static void app_update(struct app *a, float dt, bool jump)
{
	float speed;
	float target_fov;
	float fov_k;

	if (a->match.screen == SCREEN_MENU) {
		/* menu handled in app_tick/app_run */
		camera_follow(a, dt);
		return;
	}

	if (a->match.screen == SCREEN_ROUND_OVER || a->match.screen == SCREEN_MATCH_OVER) {
		camera_follow(a, dt);
		return;
	}

	/* Round running */
	a->krisp.body.speed_mult = (a->krisp.slow_timer > 0.0f) ? LASER_SLOW_FACTOR : 1.0f;
	if (a->krisp.stun_timer > 0.0f) {
		a->krisp.stun_timer -= dt;
		if (a->krisp.stun_timer < 0.0f) a->krisp.stun_timer = 0.0f;
		{
			struct input empty; memset(&empty, 0, sizeof(empty));
			player_update(&a->krisp.body, &a->level, &empty, false, a->camera.yaw, dt);
		}
	} else {
		player_update(&a->krisp.body, &a->level, &a->input, jump, a->camera.yaw, dt);
	}

	/* Flash (Krisp ability) */
	if (a->krisp.stun_timer <= 0.0f) actor_update_flash(a, &a->krisp, dt);

	/* Viper float (toggle Q in air) */
	if (a->krisp.kind == CHAR_VIPER && a->krisp.stun_timer <= 0.0f) {
		bool q = input_pressed(&a->input, KEY_Q);
		if (a->krisp.body.grounded) {
			a->krisp.float_active = false;
			if (a->krisp.float_cooldown <= 0.0f) a->krisp.float_timer = VIPER_FLOAT_MAX_TIME;
		} else if (q) {
			if (a->krisp.float_active) {
				a->krisp.float_active = false;
				a->krisp.float_cooldown = VIPER_FLOAT_COOLDOWN;
			} else if (a->krisp.float_cooldown <= 0.0f && a->krisp.float_timer > 0.0f) {
				a->krisp.float_active = true;
			}
		}
		if (a->krisp.float_active && !a->krisp.body.grounded) {
			if (a->krisp.body.vel[1] < VIPER_FLOAT_FALL_SPEED) a->krisp.body.vel[1] = VIPER_FLOAT_FALL_SPEED;
		}
	}
	/* Ace shockwave (Q): 2-frame knockback AOE */
	if (a->krisp.kind == CHAR_ACE && a->krisp.stun_timer <= 0.0f && a->krisp.alive) {
		if (input_pressed(&a->input, KEY_Q) && a->krisp.shockwave_cd <= 0.0f) {
			a->krisp.shockwave_cd = ACE_SHOCKWAVE_COOLDOWN;
			a->krisp.shockwave_active = (float)ACE_SHOCKWAVE_ACTIVE_FRAMES * (float)FIXED_DT;
			do_ace_shockwave(a, &a->krisp);
		}
	}

	if (a->flash_fx_timer > 0.0f) {
		a->flash_fx_timer -= dt;
		if (a->flash_fx_timer < 0.0f)
			a->flash_fx_timer = 0.0f;
	}

	/* Ring out */
	if (actor_is_out(&a->krisp)) {
		a->krisp.alive = false;
	}

	/* Camera/player lean */
	a->cam_lean += (((a->krisp.body.pos[1] - a->cam_target[1]) * 0.5f) - a->cam_lean) * (1.0f - expf(-8.0f * dt));
	camera_follow(a, dt);
	camera_update(&a->camera);
	{
		target_fov = glm_rad(CAMERA_FOV);
		if (a->flash_fx_timer > 0.0f)
			target_fov += glm_rad(FLASH_FOV_PULSE) * (a->flash_fx_timer / FLASH_FX_DURATION);
		fov_k = 1.0f - expf(-FOV_LERP_SPEED * dt);
		a->camera.fov += (target_fov - a->camera.fov) * fov_k;
	}

	speed = sqrtf(a->krisp.body.vel[0] * a->krisp.body.vel[0] + a->krisp.body.vel[2] * a->krisp.body.vel[2]);
	if (a->krisp.body.ledge_hanging || a->krisp.body.ledge_climbing) {
		a->krisp.facing = atan2f(-a->krisp.body.ledge_normal[0], -a->krisp.body.ledge_normal[2]);
	} else if (speed > 0.2f) {
		a->krisp.facing = atan2f(a->krisp.body.vel[0], a->krisp.body.vel[2]);
	}
	/* Anim playback */
	{
		float anim_rate;
		if (a->krisp.body.grounded && speed > 0.3f)
			anim_rate = PLAYER_ANIM_RUN_SPEED * (speed / RUN_SPEED);
		else
			anim_rate = PLAYER_ANIM_IDLE_SPEED;
		if (anim_rate < 0.05f) anim_rate = 0.05f;
		if (anim_rate > PLAYER_ANIM_MAX_RATE) anim_rate = PLAYER_ANIM_MAX_RATE;
		a->krisp.anim_time += dt * anim_rate;
	}

	/* Player actions (per character) */
	actor_tick_timers(&a->krisp, dt);
	/* apply speed boost */
	if (a->krisp.speed_boost_timer > 0.0f) a->krisp.body.speed_mult = actor_profile(a->krisp.kind)->speed_mult * 1.35f;
	else a->krisp.body.speed_mult = actor_profile(a->krisp.kind)->speed_mult;

	if (a->input.captured && a->krisp.alive && a->krisp.stun_timer <= 0.0f) {
		vec3 forward = { -sinf(a->camera.yaw), 0.0f, -cosf(a->camera.yaw) };
		vec3 origin = { a->krisp.body.pos[0], a->krisp.body.pos[1] + a->krisp.body.height*0.6f, a->krisp.body.pos[2] };
		int bi;
		glm_vec3_normalize(forward);

		/* LMB */
		if (input_mouse_pressed(&a->input, MOUSE_LEFT)) {
			if (a->krisp.kind == CHAR_ACE) {
				for (bi = 0; bi < a->bot_count; bi++) { struct actor *bot=&a->bots[bi]; if (!bot->alive) continue; actor_try_punch(&a->krisp, bot, forward, PUNCH_RANGE, PUNCH_RADIUS, a->krisp.punch_knockback, PUNCH_UPWARD, a->krisp.punch_damage, PUNCH_ANIM_TIME, PUNCH_COOLDOWN); }
			} else if (a->krisp.kind == CHAR_TANK) {
				if (a->krisp.punch_cooldown <= 0.0f) {
					vec3 c = { a->krisp.body.pos[0] + forward[0]*1.2f, a->krisp.body.pos[1] + 0.2f, a->krisp.body.pos[2] + forward[2]*1.2f };
					a->krisp.punch_cooldown = TANK_SLAM_COOLDOWN; a->krisp.punch_anim_timer = PUNCH_ANIM_TIME; a->krisp.punch_combo_timer = PUNCH_COMBO_WINDOW; a->krisp.punch_combo_step = 2;
					do_aoe(a, &a->krisp, c, TANK_SLAM_RADIUS, TANK_SLAM_DAMAGE, TANK_SLAM_KB, 0.0f, 0.0f);
				}
			} else if (a->krisp.kind == CHAR_VIPER) {
				if (a->krisp.punch_cooldown <= 0.0f) {
					for (bi = 0; bi < a->bot_count; bi++) { struct actor *bot=&a->bots[bi]; if (!bot->alive) continue; actor_try_punch(&a->krisp, bot, forward, PUNCH_RANGE, PUNCH_RADIUS*0.8f, VIPER_JAB_KB, PUNCH_UPWARD*0.5f, VIPER_JAB_DAMAGE, PUNCH_ANIM_TIME*0.6f, VIPER_JAB_COOLDOWN); }
				}
			}
		}

		/* RMB */
		if (a->krisp.kind == CHAR_ACE) {
			struct actor *laser_target = NULL; float best_t = 1e9f;
			for (bi = 0; bi < a->bot_count; bi++) { struct actor *b=&a->bots[bi]; float t=0; if(!b->alive) continue; if (ray_hit_actor(b, a->camera.pos, a->camera.forward, LASER_RANGE+12.0f, &t)) { if (t<best_t){best_t=t; laser_target=b;} } }
			actor_update_laser(a, &a->krisp, laser_target, dt, input_mouse_down(&a->input, MOUSE_RIGHT));
		} else if (a->krisp.kind == CHAR_TANK) {
			if (input_mouse_pressed(&a->input, MOUSE_RIGHT) && a->krisp.rmb_cooldown <= 0.0f) {
				a->krisp.rmb_cooldown = TANK_BLAST_COOLDOWN;
				do_cone_blast(a, &a->krisp, origin, forward, TANK_BLAST_PELLETS, TANK_BLAST_SPREAD, TANK_BLAST_RANGE, TANK_BLAST_DAMAGE, 5.0f);
			}
		} else if (a->krisp.kind == CHAR_VIPER) {
			if (input_mouse_pressed(&a->input, MOUSE_RIGHT) && a->krisp.rock_charges > 0) {
				a->krisp.rock_charges--;
				spawn_projectile(a, &a->krisp, 0, PROJ_ROCK, a->camera.pos, a->camera.forward, VIPER_ROCK_SPEED, 2.5f, VIPER_ROCK_RADIUS, VIPER_ROCK_DAMAGE, 0.0f, 0.0f, VIPER_ROCK_KB, false);
			}
		}

		/* E special */
		if (input_pressed(&a->input, KEY_E) && a->krisp.special_cooldown <= 0.0f && a->krisp.pulse_cooldown <= 0.0f) {
			if (a->krisp.kind == CHAR_ACE) {
				/* start cast */
				a->krisp.pulse_charging = true; a->krisp.pulse_charge = 0.0f;
			} else if (a->krisp.kind == CHAR_TANK) {
				a->krisp.special_cooldown = TANK_QUAKE_COOLDOWN;
				do_aoe(a, &a->krisp, (vec3){a->krisp.body.pos[0], a->krisp.body.pos[1]+0.2f, a->krisp.body.pos[2]}, TANK_QUAKE_RADIUS, TANK_QUAKE_DAMAGE, TANK_QUAKE_KB, 0.2f, 0.0f);
			} else if (a->krisp.kind == CHAR_VIPER) {
				a->krisp.special_cooldown = VIPER_ROCKET_JUMP_COOLDOWN;
				a->krisp.body.vel[1] = VIPER_ROCKET_JUMP_VEL;
				a->krisp.body.grounded = false;
			}
		}
	}

	/* Ace pulse cast / shared cooldowns */
	if (a->krisp.pulse_cooldown > 0.0f) { a->krisp.pulse_cooldown -= dt; if (a->krisp.pulse_cooldown < 0.0f) a->krisp.pulse_cooldown = 0.0f; }
	if (a->krisp.kind == CHAR_ACE && a->krisp.pulse_charging) {
		float spd = sqrtf(a->krisp.body.vel[0]*a->krisp.body.vel[0] + a->krisp.body.vel[2]*a->krisp.body.vel[2]);
		bool still = a->krisp.body.grounded && spd <= PULSE_CAST_STILL_SPEED;
		if (!a->krisp.alive || !still) { a->krisp.pulse_charging = false; a->krisp.pulse_charge = 0.0f; }
		else { a->krisp.pulse_charge += dt; if (a->krisp.pulse_charge >= PULSE_CAST_TIME) spawn_pulse(a, &a->krisp, 0); }
	} else if (a->krisp.kind != CHAR_ACE) { a->krisp.pulse_charging = false; a->krisp.pulse_charge = 0.0f; }

	update_pulses(a, dt);

	/* Bot updates (smarter AI) */
	{
		int bi;
		int alive_bots = 0;
		for (bi = 0; bi < a->bot_count; bi++) {
			bot_ai_update_one(a, &a->bots[bi], bi, dt);
			if (a->bots[bi].alive) alive_bots++;
		}

		/* Round end conditions */
		if (alive_bots == 0 && a->match.screen == SCREEN_PLAYING) {
			app_finish_round(a, true);
		} else if (!a->krisp.alive && a->match.screen == SCREEN_PLAYING) {
			a->krisp.alive = false;
			app_finish_round(a, false);
		}
	}
}

static int menu_items_count(const struct app *a)
{
	if (a->menu_page == MENU_HOME) return 2; /* Play, Leave */
	return 8; /* 0 player char,1 bot char,2 map,3 bots,4 ai,5 rounds,6 start,7 back */
}

static void app_menu_layout(const struct app *a, float *panel_x, float *panel_w, float *y0, float *item_h)
{
	float cx = (float)a->renderer.width * 0.5f;
	float ui = UI_SCALE;
	(void)a;
	*panel_w = 700.0f * ui;
	*panel_x = cx - *panel_w * 0.5f;
	*y0 = 250.0f * ui;
	*item_h = 42.0f * ui;
}

static void menu_draw_char_picker(struct app *a, float x, float y, float w, const char *label, int char_id, bool selected)
{
	float ui = UI_SCALE;
	float h = 150.0f * ui;
	const char *name = char_name(char_id);
	float nw = debug_text_measure(&a->text, 30.0f * ui, name);
	const struct actor_profile *p = actor_profile((enum char_kind)char_id);
	debug_text_rect(&a->text, x, y, w, h, selected?0.22f:0.12f, selected?0.20f:0.12f, selected?0.14f:0.14f, 0.95f);
	debug_text_add_color(&a->text, x + 14.0f*ui, y + 10.0f*ui, 20.0f*ui, 0.85f,0.85f,0.9f,0.95f, "%s", label);
	debug_text_add_color(&a->text, x + 18.0f*ui, y + 62.0f*ui, 30.0f*ui, 1,0.9f,0.5f,1, "<");
	debug_text_add_color(&a->text, x + w - 34.0f*ui, y + 62.0f*ui, 30.0f*ui, 1,0.9f,0.5f,1, ">");
	debug_text_add_color(&a->text, x + (w-nw)*0.5f, y + 62.0f*ui, 30.0f*ui, p->tint[0], p->tint[1], p->tint[2], 1, "%s", name);
	debug_text_add_color(&a->text, x + 14.0f*ui, y + 112.0f*ui, 16.0f*ui, 0.75f,0.8f,0.85f,0.95f, "A/D or arrows to change");
}

static void app_menu_apply(struct app *a)
{
	if (a->menu_page == MENU_HOME) {
		if (a->menu_index == 0) {
			a->menu_page = MENU_OFFLINE_SETUP;
			a->menu_index = 0;
		} else {
			a->quit_requested = true;
		}
		return;
	}

	/* offline setup */
	if (a->menu_index == 0) a->player_char = (a->player_char + 1) % CHAR_COUNT;
	else if (a->menu_index == 1) a->bot_char = (a->bot_char + 1) % CHAR_COUNT;
	else if (a->menu_index == 2) a->map_id = (a->map_id + 1) % level_map_count();
	else if (a->menu_index == 3) { a->bot_count++; if (a->bot_count > MAX_BOTS) a->bot_count = 1; }
	else if (a->menu_index == 4) { a->bot_ai_level++; if (a->bot_ai_level > 5) a->bot_ai_level = 1; }
	else if (a->menu_index == 5) { a->match.rounds_to_win++; if (a->match.rounds_to_win > 9) a->match.rounds_to_win = 1; }
	else if (a->menu_index == 6) {
		match_start_game(a);
		if (!a->headless) window_capture(&a->window, true);
	} else if (a->menu_index == 7) {
		a->menu_page = MENU_HOME;
		a->menu_index = 0;
	}
}

static void app_menu_update(struct app *a)
{
	int count = menu_items_count(a);
	if (input_pressed(&a->input, KEY_ESCAPE)) {
		if (a->menu_page == MENU_HOME) { a->menu_index = 0; return; }
		a->menu_page = MENU_HOME; a->menu_index = 0; return;
	}

	if (input_pressed(&a->input, KEY_W) || input_pressed(&a->input, KEY_UP))
		a->menu_index = (a->menu_index + count - 1) % count;
	if (input_pressed(&a->input, KEY_S) || input_pressed(&a->input, KEY_DOWN))
		a->menu_index = (a->menu_index + 1) % count;

	if (a->menu_page == MENU_OFFLINE_SETUP) {
		if (a->menu_index == 0) {
			if (input_pressed(&a->input, KEY_A)||input_pressed(&a->input, KEY_LEFT)) a->player_char = (a->player_char + CHAR_COUNT - 1) % CHAR_COUNT;
			if (input_pressed(&a->input, KEY_D)||input_pressed(&a->input, KEY_RIGHT)) a->player_char = (a->player_char + 1) % CHAR_COUNT;
		}
		if (a->menu_index == 1) {
			if (input_pressed(&a->input, KEY_A)||input_pressed(&a->input, KEY_LEFT)) a->bot_char = (a->bot_char + CHAR_COUNT - 1) % CHAR_COUNT;
			if (input_pressed(&a->input, KEY_D)||input_pressed(&a->input, KEY_RIGHT)) a->bot_char = (a->bot_char + 1) % CHAR_COUNT;
		}
		if (a->menu_index == 2) {
			if (input_pressed(&a->input, KEY_A) || input_pressed(&a->input, KEY_LEFT)) a->map_id = (a->map_id + level_map_count() - 1) % level_map_count();
			if (input_pressed(&a->input, KEY_D) || input_pressed(&a->input, KEY_RIGHT)) a->map_id = (a->map_id + 1) % level_map_count();
		}
		if (a->menu_index == 3) {
			if (input_pressed(&a->input, KEY_A) || input_pressed(&a->input, KEY_LEFT)) { a->bot_count--; if (a->bot_count < 1) a->bot_count = MAX_BOTS; }
			if (input_pressed(&a->input, KEY_D) || input_pressed(&a->input, KEY_RIGHT)) { a->bot_count++; if (a->bot_count > MAX_BOTS) a->bot_count = 1; }
		}
		if (a->menu_index == 4) {
			if (input_pressed(&a->input, KEY_A) || input_pressed(&a->input, KEY_LEFT)) { a->bot_ai_level--; if (a->bot_ai_level < 1) a->bot_ai_level = 5; }
			if (input_pressed(&a->input, KEY_D) || input_pressed(&a->input, KEY_RIGHT)) { a->bot_ai_level++; if (a->bot_ai_level > 5) a->bot_ai_level = 1; }
		}
		if (a->menu_index == 5) {
			if (input_pressed(&a->input, KEY_A) || input_pressed(&a->input, KEY_LEFT)) { a->match.rounds_to_win--; if (a->match.rounds_to_win < 1) a->match.rounds_to_win = 9; }
			if (input_pressed(&a->input, KEY_D) || input_pressed(&a->input, KEY_RIGHT)) { a->match.rounds_to_win++; if (a->match.rounds_to_win > 9) a->match.rounds_to_win = 1; }
		}
	}

	if (input_pressed(&a->input, KEY_ENTER) || input_pressed(&a->input, KEY_SPACE))
		app_menu_apply(a);

	if (input_mouse_pressed(&a->input, MOUSE_LEFT)) {
		float mx = (float)a->input.cursor_x;
		float my = (float)a->input.cursor_y;
		float cx = (float)a->renderer.width * 0.5f;
		float ui = UI_SCALE;
		float panel_x, panel_w, y0, item_h;
		app_menu_layout(a, &panel_x, &panel_w, &y0, &item_h);
		if (a->menu_page == MENU_HOME) {
			float bw=420.0f*ui, bx=cx-bw*0.5f, by=300.0f*ui;
			int i;
			for (i=0;i<2;i++) {
				float y = by + (float)i*56.0f*ui;
				if (mx>=bx && mx<=bx+bw && my>=y && my<=y+44.0f*ui) { a->menu_index=i; app_menu_apply(a); return; }
			}
		} else {
			if (mx>=panel_x+20.0f*ui && mx<=panel_x+300.0f*ui && my>=210.0f*ui && my<=360.0f*ui) { a->menu_index=0; app_menu_apply(a); return; }
			if (mx>=panel_x+380.0f*ui && mx<=panel_x+660.0f*ui && my>=210.0f*ui && my<=360.0f*ui) { a->menu_index=1; app_menu_apply(a); return; }
			for (int i=2;i<8;i++) {
				float y = 385.0f*ui + (i-2)*40.0f*ui;
				if (mx>=panel_x && mx<=panel_x+panel_w && my>=y-8.0f*ui && my<=y+28.0f*ui) { a->menu_index=i; app_menu_apply(a); return; }
			}
		}
	}
}

static void draw_menu(struct app *a)
{
	float cx = (float)a->renderer.width * 0.5f;
	float ui = UI_SCALE;
	float panel_x,panel_w,y0,item_h;
	const char *title = "HOP";
	const char *subtitle = "N64 style fighting";
	app_menu_layout(a, &panel_x, &panel_w, &y0, &item_h);
	debug_text_add_color(&a->text, cx - debug_text_measure(&a->text,72.0f*ui,title)*0.5f, 90.0f*ui, 72.0f*ui, 0.95f,0.85f,0.25f,1.0f, "%s", title);
	debug_text_add_color(&a->text, cx - debug_text_measure(&a->text,24.0f*ui,subtitle)*0.5f, 165.0f*ui, 24.0f*ui, 0.85f,0.88f,0.92f,0.95f, "%s", subtitle);

	if (a->menu_page == MENU_HOME) {
		const char *labels[2] = { "Play with bots", "Leave" };
		const char *sub = "Configure a local match vs bots";
		float bw=420.0f*ui, bx=cx-bw*0.5f, by=300.0f*ui;
		int i;
		debug_text_add_color(&a->text, cx - debug_text_measure(&a->text,22.0f*ui,sub)*0.5f, 235.0f*ui, 22.0f*ui, 0.8f,0.85f,0.9f,0.95f, "%s", sub);
		for (i = 0; i < 2; i++) {
			float y = by + (float)i * 56.0f*ui;
			bool sel = (a->menu_index == i);
			debug_text_rect(&a->text, bx, y, bw, 44.0f*ui, sel?0.28f:0.14f, sel?0.24f:0.12f, sel?0.12f:0.16f, 0.95f);
			debug_text_add_color(&a->text, bx+24.0f*ui, y+10.0f*ui, 24.0f*ui, 1,0.95f,0.7f,1, "%s", labels[i]);
		}
		debug_text_add_color(&a->text, cx-170.0f*ui, 430.0f*ui, 18.0f*ui, 0.75f,0.75f,0.75f,0.9f, "Enter/Click select");
		return;
	}

	{
		char vals[8][96];
		menu_draw_char_picker(a, panel_x + 20.0f*ui, 210.0f*ui, 280.0f*ui, "You", a->player_char, a->menu_index==0);
		debug_text_add_color(&a->text, cx-18.0f*ui, 270.0f*ui, 36.0f*ui, 1,0.85f,0.25f,1, "VS");
		menu_draw_char_picker(a, panel_x + 380.0f*ui, 210.0f*ui, 280.0f*ui, "Bot", a->bot_char, a->menu_index==1);
		snprintf(vals[2],96,"Map: %s", level_map_name(a->map_id));
		snprintf(vals[3],96,"Amount of bots: %d", a->bot_count);
		snprintf(vals[4],96,"Bot AI level: %d / 5", a->bot_ai_level);
		snprintf(vals[5],96,"Rounds to win: %d", a->match.rounds_to_win);
		snprintf(vals[6],96,"Start match");
		snprintf(vals[7],96,"Back");
		for (int i=2;i<8;i++) {
			float y = 385.0f*ui + (i-2)*40.0f*ui;
			bool sel = (a->menu_index==i);
			debug_text_rect(&a->text, panel_x, y-8.0f*ui, panel_w, 36.0f*ui, sel?0.24f:0.12f, sel?0.22f:0.12f, sel?0.14f:0.14f, 0.95f);
			debug_text_add_color(&a->text, panel_x+24.0f*ui, y, 22.0f*ui, 1, sel?0.95f:0.82f, sel?0.65f:0.82f, 1, "%s", vals[i]);
		}
		debug_text_add_color(&a->text, cx-260.0f*ui, 625.0f*ui, 18.0f*ui, 0.75f,0.75f,0.75f,0.9f, "Arrows/A/D change   Enter click select   Esc back");
	}
}

static void app_draw_level(const struct app *a)
{
	vec3 tint;

	for (int i = 0; i < a->level.count; i++) {
		const struct box *b = &a->level.boxes[i];
		vec3 center;
		vec3 half;
		float sx, sy, sz;

		center[0] = (b->min[0] + b->max[0]) * 0.5f;
		center[1] = (b->min[1] + b->max[1]) * 0.5f;
		center[2] = (b->min[2] + b->max[2]) * 0.5f;
		half[0] = (b->max[0] - b->min[0]) * 0.5f;
		half[1] = (b->max[1] - b->min[1]) * 0.5f;
		half[2] = (b->max[2] - b->min[2]) * 0.5f;
		sx = half[0] * 2.0f;
		sy = half[1] * 2.0f;
		sz = half[2] * 2.0f;

		if (a->map_id == 0) {
			/* Forest palette */
			if (sy <= 1.05f && sx >= 8.0f && sz >= 8.0f) {
				/* ground */
				tint[0] = 0.28f; tint[1] = 0.36f; tint[2] = 0.20f;
			} else if (sx <= 0.9f && sz <= 0.9f && sy >= 2.0f) {
				/* trunk */
				tint[0] = 0.38f; tint[1] = 0.24f; tint[2] = 0.14f;
			} else if (sx >= 2.0f && sz >= 2.0f && b->min[1] >= 1.8f) {
				/* canopy */
				tint[0] = 0.18f; tint[1] = 0.42f + 0.04f * (float)(i % 3); tint[2] = 0.16f;
			} else if (b->max[1] <= 1.3f && sy <= 1.2f) {
				/* stumps/logs/rocks */
				tint[0] = 0.42f; tint[1] = 0.32f; tint[2] = 0.20f;
			} else {
				tint[0] = 0.34f; tint[1] = 0.28f; tint[2] = 0.18f;
			}
		} else {
			tint[0] = 0.90f;
			tint[1] = 0.45f + 0.05f * (float)(i % 3);
			tint[2] = 0.20f;
			if (i == a->level.count - 1) {
				tint[0] = 0.95f;
				tint[1] = 0.80f;
				tint[2] = 0.25f;
			}
		}
		renderer_box(&a->renderer, center, half, tint);
	}
}

static void draw_laser_beam(struct app *a, const struct actor *owner)
{
	vec3 start, endv, dir;
	float len;
	float pulse;

	if (!owner->laser_beam_active)
		return;
	glm_vec3_copy((float *)owner->laser_beam_start, start);
	glm_vec3_copy((float *)owner->laser_beam_end, endv);
	glm_vec3_sub(endv, start, dir);
	len = glm_vec3_norm(dir);
	if (len < 0.001f)
		return;
	pulse = 0.85f + 0.15f * sinf((float)a->sim_time * 22.0f);
	{
		renderer_fx_begin(&a->renderer, &a->camera);
		/* Smooth blue beam (slows target, no damage) */
		{
			vec4 outer = { 0.20f, 0.55f, 1.0f, 0.10f * pulse };
			vec4 inner = { 0.35f, 0.75f, 1.0f, 0.22f * pulse };
			vec4 core  = { 0.75f, 0.92f, 1.0f, 0.85f };
			renderer_fx_beam(&a->renderer, start, endv, LASER_BEAM_THICKNESS * 2.8f, outer);
			renderer_fx_beam(&a->renderer, start, endv, LASER_BEAM_THICKNESS * 1.2f, inner);
			renderer_fx_beam(&a->renderer, start, endv, LASER_BEAM_THICKNESS * 0.35f, core);
		}

		/* Muzzle/impact effects */
		{
			vec4 glow  = { 0.30f, 0.70f, 1.0f, 0.35f * pulse };
			vec4 spark = { 0.75f, 0.92f, 1.0f, 0.75f * pulse };
			int i;
			renderer_fx_box(&a->renderer, start, (vec3){ 0.07f, 0.07f, 0.07f }, glow);
			renderer_fx_box(&a->renderer, start, (vec3){ 0.025f, 0.025f, 0.025f }, spark);
			renderer_fx_box(&a->renderer, endv, (vec3){ 0.10f, 0.10f, 0.10f }, glow);
			renderer_fx_box(&a->renderer, endv, (vec3){ 0.035f, 0.035f, 0.035f }, spark);
			for (i = 0; i < 4; i++) {
				float a1 = (float)i * 1.5707963f + (float)a->sim_time * 10.0f;
				vec3 sp = {
					endv[0] + cosf(a1) * 0.08f,
					endv[1] + sinf(a1 * 1.3f) * 0.06f,
					endv[2] + sinf(a1) * 0.08f
				};
				vec4 sc = { 0.35f, 0.80f, 1.0f, 0.28f * pulse };
				renderer_fx_box(&a->renderer, sp, (vec3){ 0.018f, 0.018f, 0.018f }, sc);
			}
		}
	}
	renderer_fx_end(&a->renderer);
}

static void draw_flash_fx(struct app *a)
{
	vec3 p;
	float len;
	float tnorm;
	int i;

	if (a->flash_fx_timer <= 0.0f)
		return;
	tnorm = a->flash_fx_timer / FLASH_FX_DURATION;
	if (tnorm < 0.0f) tnorm = 0.0f;
	if (tnorm > 1.0f) tnorm = 1.0f;

	{
		vec3 dir;
		glm_vec3_sub(a->flash_fx_end, a->flash_fx_start, dir);
		len = glm_vec3_norm(dir);
		if (len < 0.001f)
			return;
	}

	renderer_fx_begin(&a->renderer, &a->camera);
	for (i = 0; i <= 16; i++) {
		float t = (float)i / 16.0f;
		vec4 c = { 0.35f, 0.95f, 1.0f, 0.18f * tnorm };
		glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, t, p);
		p[1] += a->krisp.body.height * 0.5f;
		renderer_fx_box(&a->renderer, p, (vec3){ 0.18f, 0.18f, 0.18f }, c);
	}
	for (i = 0; i <= 16; i++) {
		float t = (float)i / 16.0f;
		vec4 c = { 0.75f, 1.0f, 1.0f, 0.35f * tnorm };
		glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, t, p);
		p[1] += a->krisp.body.height * 0.5f;
		renderer_fx_box(&a->renderer, p, (vec3){ 0.07f, 0.07f, 0.07f }, c);
	}
	for (i = 1; i <= 3; i++) {
		float t = (float)i / 4.0f;
		float aalpha = (0.22f * tnorm) * (1.0f - t);
		vec4 c = { 0.25f, 0.85f, 1.0f, aalpha };
		vec4 c2 = { 0.7f, 1.0f, 1.0f, aalpha * 0.7f };
		vec3 gp;
		glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, t, gp);
		renderer_fx_box(&a->renderer, (vec3){ gp[0], gp[1] + a->krisp.body.height * 0.45f, gp[2] }, (vec3){ 0.22f, 0.45f, 0.18f }, c);
		renderer_fx_box(&a->renderer, (vec3){ gp[0], gp[1] + a->krisp.body.height * 0.92f, gp[2] }, (vec3){ 0.16f, 0.16f, 0.16f }, c2);
	}
	{
		vec4 burst = { 0.45f, 1.0f, 1.0f, 0.30f * tnorm };
		vec4 burst2 = { 0.8f, 1.0f, 1.0f, 0.45f * tnorm };
		vec3 s = { a->flash_fx_start[0], a->flash_fx_start[1] + a->krisp.body.height * 0.5f, a->flash_fx_start[2] };
		vec3 e = { a->flash_fx_end[0], a->flash_fx_end[1] + a->krisp.body.height * 0.5f, a->flash_fx_end[2] };
		renderer_fx_box(&a->renderer, s, (vec3){ 0.35f, 0.55f, 0.35f }, burst);
		renderer_fx_box(&a->renderer, s, (vec3){ 0.12f, 0.20f, 0.12f }, burst2);
		renderer_fx_box(&a->renderer, e, (vec3){ 0.35f, 0.55f, 0.35f }, burst);
		renderer_fx_box(&a->renderer, e, (vec3){ 0.12f, 0.20f, 0.12f }, burst2);
	}
	renderer_fx_end(&a->renderer);
}

static void draw_robot(struct app *a, const struct actor *owner)
{
	vec3 pos;
	float pulse;

	if (!owner->has_laser)
		return;
	robot_world_pos(owner, pos);
	pulse = 0.85f + 0.15f * sinf((float)a->sim_time * 8.0f);

	renderer_box(&a->renderer, pos,
		     (vec3){ ROBOT_BODY_SCALE * 0.5f, ROBOT_BODY_SCALE * 0.35f, ROBOT_BODY_SCALE * 0.5f },
		     (vec3){ 0.35f * pulse, 0.75f * pulse, 0.95f });
	{
		vec3 eye = { pos[0], pos[1], pos[2] + ROBOT_BODY_SCALE * 0.25f };
		renderer_box(&a->renderer, eye,
			     (vec3){ ROBOT_EYE_SCALE * 0.5f, ROBOT_EYE_SCALE * 0.5f, ROBOT_EYE_SCALE * 0.2f },
			     (vec3){ 1.0f, 0.25f, 0.25f });
	}
	{
		vec3 ant = { pos[0], pos[1] + ROBOT_BODY_SCALE * 0.45f, pos[2] };
		renderer_box(&a->renderer, ant,
			     (vec3){ 0.015f, 0.07f, 0.015f },
			     (vec3){ 0.9f, 0.9f, 0.9f });
	}
}

static int actor_punch_anim(const struct app *a, const struct actor *ac)
{
	if (ac->punch_combo_step == 1) return a->player_anim_punch2;
	if (ac->punch_combo_step == 2) return a->player_anim_punch3;
	return a->player_anim_punch1;
}

static void draw_actor_model(struct app *a, const struct actor *ac, vec3 tint)
{
	if (a->player_model_loaded) {
		vec3 mpos;
		int anim = a->player_anim_idle;
		float anim_time = ac->anim_time;
		float speed = sqrtf(ac->body.vel[0] * ac->body.vel[0] + ac->body.vel[2] * ac->body.vel[2]);

		if (ac->punch_anim_timer > 0.0f) {
			float dur;
			anim = actor_punch_anim(a, ac);
			anim_time = PUNCH_ANIM_TIME - ac->punch_anim_timer;
			dur = model_anim_duration(&a->player_model, anim);
			if (dur > 0.02f) {
				float max_t = dur - 0.02f;
				if (anim_time > max_t) anim_time = max_t;
				if (anim_time < 0.0f) anim_time = 0.0f;
			}
		} else if (ac->body.ledge_climbing) {
			anim = a->player_anim_ledge_climb;
		} else if (ac->body.ledge_hanging) {
			anim = a->player_anim_ledge_idle;
		} else if (!ac->body.grounded) {
			anim = a->player_anim_jump;
		} else if (speed > 0.3f) {
			anim = a->player_anim_run;
		} else {
			idle_look_anim(a, &anim, &anim_time);
		}
		if (anim < 0) anim = 0;

		glm_vec3_copy((float *)ac->body.pos, mpos);
		mpos[1] += PLAYER_MODEL_Y_OFFSET;
		model_draw_animated(&a->renderer, &a->player_model, mpos,
				    ac->facing + PLAYER_MODEL_YAW_OFFSET, a->player_model_scale,
				    anim, anim_time, tint);
	} else {
		vec3 center = { ac->body.pos[0], ac->body.pos[1] + ac->body.height * 0.5f, ac->body.pos[2] };
		vec3 half = { ac->body.radius, ac->body.height * 0.5f, ac->body.radius };
		renderer_box(&a->renderer, center, half, tint);
	}
}

static void draw_actor(struct app *a, const struct actor *ac)
{
	vec3 tint;

	if (!ac->alive)
		return;
	glm_vec3_copy((float *)ac->tint, tint);
	if (ac->slow_timer > 0.0f) {
		tint[0] = 0.45f; tint[1] = 0.75f; tint[2] = 1.0f;
	}
	if (ac->hit_flash > 0.0f) {
		tint[0] = 1.0f; tint[1] = 0.25f; tint[2] = 0.25f;
	}
	draw_actor_model(a, ac, tint);
}

static void draw_world(struct app *a)
{
	renderer_begin(&a->renderer, &a->camera);
	app_draw_level(a);

	/* Shadow */
	{
		float best_y = -1000.0f;
		bool found = false;
		for (int i = 0; i < a->level.count; i++) {
			const struct box *b = &a->level.boxes[i];
			if (a->krisp.body.pos[0] >= b->min[0] && a->krisp.body.pos[0] <= b->max[0] &&
			    a->krisp.body.pos[2] >= b->min[2] && a->krisp.body.pos[2] <= b->max[2] &&
			    b->max[1] <= a->krisp.body.pos[1] + 0.2f) {
				if (!found || b->max[1] > best_y) {
					best_y = b->max[1];
					found = true;
				}
			}
		}
		if (found) {
			float d = a->krisp.body.pos[1] - best_y;
			float s = 1.0f - d * 0.08f;
			if (s < 0.35f) s = 0.35f;
			{
				vec3 sc = { a->krisp.body.pos[0], best_y + 0.02f, a->krisp.body.pos[2] };
				renderer_disc(&a->renderer, sc, a->krisp.body.radius * s, (vec3){0.15f, 0.15f, 0.15f});
			}
		}
	}

	draw_actor(a, &a->krisp);
	for (int i = 0; i < a->bot_count; i++) draw_actor(a, &a->bots[i]);
	draw_robot(a, &a->krisp);
	for (int i = 0; i < a->bot_count; i++) draw_robot(a, &a->bots[i]);
	draw_laser_beam(a, &a->krisp);
	for (int i = 0; i < a->bot_count; i++) draw_laser_beam(a, &a->bots[i]);
	draw_flash_fx(a);
	draw_pulses(a);
}

static void draw_actor_nameplate(struct app *a, const struct actor *ac)
{
	float sx, sy;
	bool ok;
	float ui = UI_SCALE;
	vec3 head = { ac->body.pos[0], ac->body.pos[1] + ac->body.height + 0.35f, ac->body.pos[2] };
	world_to_screen_m(&a->camera, a->renderer.width, a->renderer.height, head, &sx, &sy, &ok);
	if (!ok) return;
	{
		float name_w = debug_text_measure(&a->text, 24.0f * ui, ac->name);
		float tx = sx - name_w * 0.5f;
		float ty = sy - 12.0f * ui;
		debug_text_rect(&a->text, tx - 4.0f*ui, ty - 2.0f*ui, name_w + 8.0f*ui, 24.0f*ui, 0.08f, 0.08f, 0.08f, 0.45f);
		debug_text_add_color(&a->text, tx, ty, 24.0f*ui, 0.95f, 0.95f, 0.95f, 1.0f, "%s", ac->name);
	}
}

static void pct_color(float pct, float *r, float *g, float *b)
{
	if (pct < 50.0f) { *r = 1.0f; *g = 1.0f; *b = 1.0f; }
	else if (pct < 100.0f) { float t=(pct-50.0f)/50.0f; *r=1.0f; *g=1.0f - 0.25f*t; *b=0.3f*(1.0f-t); }
	else if (pct < 150.0f) { float t=(pct-100.0f)/50.0f; *r=1.0f; *g=0.75f - 0.45f*t; *b=0.0f; }
	else { *r=1.0f; *g=0.25f; *b=0.2f; }
}

static void draw_hud(struct app *a)
{
	float ui = UI_SCALE;
	float x = HUD_MARGIN * ui;
	float y = HUD_MARGIN * ui;
	float pct = a->krisp.damage_pct;
	float pr=1,pg=1,pb=1;
	if (pct < 0.0f) pct = 0.0f;
	pct_color(pct, &pr, &pg, &pb);

	/* HUD background panels for readability */
	debug_text_rect(&a->text, x - 6.0f*ui, y - 6.0f*ui, 320.0f*ui, 132.0f*ui, 0.08f, 0.08f, 0.08f, 0.55f);

	/* avatar */
	debug_text_rect(&a->text, x, y, HUD_AVATAR_SIZE*ui, HUD_AVATAR_SIZE*ui, 0.08f, 0.10f, 0.14f, 0.85f);
	debug_text_rect(&a->text, x + 4*ui, y + 4*ui, (HUD_AVATAR_SIZE - 8)*ui, (HUD_AVATAR_SIZE - 8)*ui, 0.18f, 0.35f, 0.45f, 0.9f);
	{
		char initial[2] = { a->krisp.name && a->krisp.name[0] ? a->krisp.name[0] : '?', 0 };
		debug_text_add_color(&a->text, x + 18.0f*ui, y + 18.0f*ui, 40.0f*ui, a->krisp.tint[0], a->krisp.tint[1], a->krisp.tint[2], 1.0f, "%s", initial);
	}
	debug_text_add_color(&a->text, x + 4.0f*ui, y + (HUD_AVATAR_SIZE + 6.0f)*ui, 20.0f*ui, 0.9f, 0.95f, 1.0f, 0.95f, "%s", a->krisp.name);

	/* Damage percent */
	{
		float bx = x + (HUD_AVATAR_SIZE + 12.0f)*ui;
		float by = y + 8.0f*ui;
		debug_text_add_color(&a->text, bx, by - 4.0f*ui, 18.0f*ui, 0.95f, 0.85f, 0.85f, 0.95f, "DMG");
		debug_text_add_color(&a->text, bx, by + 14.0f*ui, 44.0f*ui, pr, pg, pb, 1.0f, "%.0f%%", pct);
	}

	/* match score */
	debug_text_rect(&a->text, (float)a->renderer.width * 0.5f - 110.0f*ui, 10.0f*ui, 240.0f*ui, 34.0f*ui, 0.08f, 0.08f, 0.08f, 0.55f);
	debug_text_add_color(&a->text, (float)a->renderer.width * 0.5f - 90.0f*ui, 16.0f*ui, 22.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f,
			     "ROUNDS %d : %d  (to %d)", a->match.krisp_rounds, a->match.dummy_rounds, a->match.rounds_to_win);

	/* bot percent */
	{
		int bi; int alive = 0;
		for (bi = 0; bi < a->bot_count; bi++) if (a->bots[bi].alive) alive++;
		debug_text_add_color(&a->text, HUD_MARGIN*ui, y + (HUD_AVATAR_SIZE + 30.0f)*ui, 18.0f*ui, 1.0f, 0.7f, 0.7f, 0.95f, "Bots alive: %d/%d (AI %d)", alive, a->bot_count, a->bot_ai_level);
		for (bi = 0; bi < a->bot_count; bi++) {
			struct actor *bot = &a->bots[bi];
			if (!bot->alive) continue;
			{
				float sx, sy; bool ok;
				vec3 head = { bot->body.pos[0], bot->body.pos[1] + bot->body.height + 0.45f, bot->body.pos[2] };
				world_to_screen_m(&a->camera, a->renderer.width, a->renderer.height, head, &sx, &sy, &ok);
				if (ok) {
					float br,bg,bb; char buf[32];
					pct_color(bot->damage_pct, &br, &bg, &bb);
					snprintf(buf, sizeof(buf), "%.0f%%", bot->damage_pct);
					{
						float tw = debug_text_measure(&a->text, 20.0f*ui, buf);
						debug_text_rect(&a->text, sx - tw*0.5f - 4.0f*ui, sy - 14.0f*ui, tw + 8.0f*ui, 20.0f*ui, 0.05f, 0.05f, 0.05f, 0.75f);
						debug_text_add_color(&a->text, sx - tw*0.5f, sy - 14.0f*ui, 20.0f*ui, br,bg,bb, 1.0f, "%s", buf);
					}
				}
			}
		}
	}

	/* Krisp nameplate */
	draw_actor_nameplate(a, &a->krisp);

	/* ability bar (from Krisp's actor state) */
	{
		int slots = ABILITY_BAR_SLOTS;
		float slot_w = 96.0f*ui;
		float slot_h = 64.0f*ui;
		float gap = 8.0f*ui;
		float total_w = slots * slot_w + (slots - 1) * gap;
		float bar_x = ((float)a->renderer.width - total_w) * 0.5f;
		float bar_y = (float)a->renderer.height - slot_h - 20.0f*ui;
		int i;
		for (i = 0; i < slots; i++) {
			float sx = bar_x + i * (slot_w + gap);
			float sy = bar_y;
			float bg = 0.10f + (i % 2) * 0.02f;
			debug_text_rect(&a->text, sx, sy, slot_w, slot_h, bg, bg, bg + 0.02f, 0.82f);
			debug_text_rect(&a->text, sx, sy, slot_w, 2.0f*ui, 0.35f, 0.35f, 0.40f, 0.9f);

			if (i == 0 && a->krisp.has_flash) {
				float recharge = 0.0f;
				if (a->krisp.flash_charges < a->krisp.flash_max_charges)
					recharge = a->krisp.flash_recharge_timer / FLASH_RECHARGE_TIME;
				if (recharge < 0.0f) recharge = 0.0f;
				if (recharge > 1.0f) recharge = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 6.0f*ui, 16.0f*ui, 0.75f, 0.95f, 1.0f, 0.95f, "SHIFT");
				{ const char *nm = (a->krisp.kind==CHAR_TANK)?"CHARGE":(a->krisp.kind==CHAR_VIPER)?"BLINK":"FLASH";
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 24.0f*ui, 18.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f, "%s", nm); }
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.8f, 0.9f, 1.0f, 0.95f, "%d/%d", a->krisp.flash_charges, FLASH_MAX_CHARGES);
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.15f, 0.15f, 0.18f, 0.9f);
				if (a->krisp.flash_charges < FLASH_MAX_CHARGES)
					debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * recharge, 6.0f*ui, 0.35f, 0.8f, 1.0f, 0.95f);
				else
					debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.35f, 0.8f, 1.0f, 0.95f);
			} else if (i == 1) {
				float e = (a->krisp.laser_energy_max > 0.0f) ? (a->krisp.laser_energy / a->krisp.laser_energy_max) : 0.0f;
				if (e < 0.0f) e = 0.0f;
				if (e > 1.0f) e = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 6.0f*ui, 16.0f*ui, 1.0f, 0.8f, 0.8f, 0.95f, "RMB");
				{ const char *nm = (a->krisp.kind==CHAR_TANK)?"BLAST":(a->krisp.kind==CHAR_VIPER)?"ROCK":"LASER";
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 24.0f*ui, 18.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f, "%s", nm); }
				if (a->krisp.kind==CHAR_ACE)
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "%.0fs", a->krisp.laser_energy);
				else if (a->krisp.kind==CHAR_VIPER)
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "%d/%d", a->krisp.rock_charges, a->krisp.rock_max_charges);
				else
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, a->krisp.rmb_cooldown>0.0f?"%.1fs":"RDY", a->krisp.rmb_cooldown);
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.15f, 0.15f, 0.18f, 0.9f);
				if (a->krisp.kind == CHAR_ACE) {
					debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * e, 6.0f*ui, 1.0f, 0.35f, 0.35f, 0.95f);
				} else if (a->krisp.kind == CHAR_VIPER) {
					float rr = (a->krisp.rock_max_charges > 0) ? (float)a->krisp.rock_charges / (float)a->krisp.rock_max_charges : 0.0f;
					if (a->krisp.rock_charges < a->krisp.rock_max_charges && a->krisp.rock_recharge_time > 0.0f) {
						float partial = a->krisp.rock_recharge_timer / a->krisp.rock_recharge_time;
						if (partial < 0.0f) partial = 0.0f;
						if (partial > 1.0f) partial = 1.0f;
						rr += partial / (float)a->krisp.rock_max_charges;
					}
					if (rr > 1.0f) rr = 1.0f;
					debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * rr, 6.0f*ui, 1.0f, 0.55f, 0.2f, 0.95f);
				} else {
					float cd = a->krisp.rmb_cooldown;
					float maxcd = TANK_BLAST_COOLDOWN;
					float rr = 1.0f - (maxcd>0? (cd/maxcd):0);
					if(rr<0) rr=0;
					if(rr>1) rr=1;
					debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * rr, 6.0f*ui, 0.95f,0.55f,0.2f,0.95f);
				}
			} else if (i == 2 && a->krisp.has_pulse) {
				float ch = a->krisp.pulse_charge / PULSE_CAST_TIME;
				if (ch < 0.0f) ch = 0.0f;
				if (ch > 1.0f) ch = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 6.0f*ui, 16.0f*ui, 0.6f, 0.85f, 1.0f, 0.95f, "E");
				{ const char *nm = (a->krisp.kind==CHAR_TANK)?"QUAKE":(a->krisp.kind==CHAR_VIPER)?"JUMP":"PULSE";
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 24.0f*ui, 18.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f, "%s", nm); }
				{ float cd = (a->krisp.kind==CHAR_ACE)?a->krisp.pulse_cooldown:((a->krisp.special_cooldown>a->krisp.pulse_cooldown)?a->krisp.special_cooldown:a->krisp.pulse_cooldown);
				if (cd > 0.0f)
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "%.0f", ceilf(cd));
				else
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, (a->krisp.kind==CHAR_ACE && a->krisp.pulse_charging) ? "CAST" : "RDY"); }
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.15f, 0.15f, 0.18f, 0.9f);
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * ch, 6.0f*ui, 0.35f, 0.75f, 1.0f, 0.95f);
			} else if (i == 3 && a->krisp.kind == CHAR_VIPER) {
				float ratio = (VIPER_FLOAT_MAX_TIME > 0.0f) ? (a->krisp.float_timer / VIPER_FLOAT_MAX_TIME) : 0.0f;
				if (ratio < 0.0f) ratio = 0.0f;
				if (ratio > 1.0f) ratio = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 6.0f*ui, 16.0f*ui, 0.8f, 0.9f, 0.7f, 0.95f, "Q");
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 24.0f*ui, 18.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f, "FLOAT");
				if (a->krisp.float_active)
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.8f, 1.0f, 0.8f, 0.95f, "ON");
				else if (a->krisp.float_cooldown > 0.0f)
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "%.0f", ceilf(a->krisp.float_cooldown));
				else
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "RDY");
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.15f, 0.15f, 0.18f, 0.9f);
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * ratio, 6.0f*ui, 0.45f, 0.9f, 0.45f, 0.95f);
			} else if (i == 3 && a->krisp.kind == CHAR_ACE) {
				float cd = a->krisp.shockwave_cd;
				float ratio = 1.0f - (ACE_SHOCKWAVE_COOLDOWN > 0.0f ? (cd / ACE_SHOCKWAVE_COOLDOWN) : 0.0f);
				if (ratio < 0.0f) ratio = 0.0f;
				if (ratio > 1.0f) ratio = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 6.0f*ui, 16.0f*ui, 0.8f, 0.9f, 1.0f, 0.95f, "Q");
				debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 24.0f*ui, 18.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f, "BURST");
				if (cd > 0.0f)
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "%.1f", cd);
				else
					debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, "RDY");
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.15f, 0.15f, 0.18f, 0.9f);
				debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * ratio, 6.0f*ui, 0.35f, 0.8f, 1.0f, 0.95f);
			} else {
				debug_text_add_color(&a->text, sx + 30.0f*ui, sy + 24.0f*ui, 16.0f*ui, 0.45f, 0.45f, 0.45f, 0.7f, "-");
			}
		}
	}

	debug_text_rect(&a->text, HUD_MARGIN*ui - 6.0f*ui, (float)a->renderer.height - 112.0f*ui, 760.0f*ui, 24.0f*ui, 0.08f, 0.08f, 0.08f, 0.45f);
	debug_text_add(&a->text, HUD_MARGIN*ui, (float)a->renderer.height - 108.0f*ui, 18.0f*ui,
		       "WASD move  Space jump  Shift flash  LMB punch  RMB laser/attack  E special  Q burst/float  R restart  Esc menu");

	/* Center aim point (punch/aim direction) */
	if (a->match.screen == SCREEN_PLAYING) {
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.5f;
		debug_text_rect(&a->text, cx - 2.0f*ui, cy - 2.0f*ui, 4.0f*ui, 4.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f);
		debug_text_rect(&a->text, cx - 10.0f*ui, cy - 0.5f*ui, 7.0f*ui, 1.0f*ui, 1.0f, 1.0f, 1.0f, 0.55f);
		debug_text_rect(&a->text, cx + 3.0f*ui,  cy - 0.5f*ui, 7.0f*ui, 1.0f*ui, 1.0f, 1.0f, 1.0f, 0.55f);
		debug_text_rect(&a->text, cx - 0.5f*ui,  cy - 10.0f*ui, 1.0f*ui, 7.0f*ui, 1.0f, 1.0f, 1.0f, 0.55f);
		debug_text_rect(&a->text, cx - 0.5f*ui,  cy + 3.0f*ui,  1.0f*ui, 7.0f*ui, 1.0f, 1.0f, 1.0f, 0.55f);
	}



	if (a->match.screen == SCREEN_ROUND_OVER) {
		const char *title = a->match.player_won_round ? "ROUND WON" : "ROUND LOST";
		const char *sub = "Press R for next round";
		float tw = debug_text_measure(&a->text, 36.0f*ui, title);
		float sw = debug_text_measure(&a->text, 22.0f*ui, sub);
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.42f;
		debug_text_rect(&a->text, cx - 260.0f*ui, cy - 30.0f*ui, 520.0f*ui, 110.0f*ui, 0.0f, 0.0f, 0.0f, 0.65f);
		debug_text_add_color(&a->text, cx - tw * 0.5f, cy, 36.0f*ui, a->match.player_won_round ? 0.3f : 1.0f, a->match.player_won_round ? 1.0f : 0.35f, 0.35f, 1.0f, "%s", title);
		debug_text_add_color(&a->text, cx - sw * 0.5f, cy + 44.0f*ui, 22.0f*ui, 0.95f, 0.95f, 0.95f, 0.95f, "%s", sub);
	} else if (a->match.screen == SCREEN_MATCH_OVER) {
		const char *title = a->match.player_won_match ? "MATCH WON" : "MATCH LOST";
		const char *sub = "Press R to return to menu";
		float tw = debug_text_measure(&a->text, 36.0f*ui, title);
		float sw = debug_text_measure(&a->text, 22.0f*ui, sub);
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.42f;
		debug_text_rect(&a->text, cx - 280.0f*ui, cy - 30.0f*ui, 560.0f*ui, 110.0f*ui, 0.0f, 0.0f, 0.0f, 0.7f);
		debug_text_add_color(&a->text, cx - tw * 0.5f, cy, 36.0f*ui, a->match.player_won_match ? 0.3f : 1.0f, a->match.player_won_match ? 1.0f : 0.35f, 0.35f, 1.0f, "%s", title);
		debug_text_add_color(&a->text, cx - sw * 0.5f, cy + 44.0f*ui, 22.0f*ui, 0.95f, 0.95f, 0.95f, 0.95f, "%s", sub);
	}
}

static void app_draw(struct app *a)
{
	if (a->match.screen != SCREEN_MENU) {
		draw_world(a);
	} else {
		renderer_begin(&a->renderer, &a->camera);
	}

	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);
	if (a->match.screen == SCREEN_MENU) {
		/* Dark background for menu */
		debug_text_rect(&a->text, 0.0f, 0.0f, (float)a->renderer.width, (float)a->renderer.height, 0.06f, 0.07f, 0.09f, 1.0f);
		draw_menu(a);
	} else {
		draw_hud(a);
	}
	{
		float ui = UI_SCALE;
		debug_text_rect(&a->text, (float)a->renderer.width - 116.0f*ui, HUD_MARGIN*ui - 2.0f*ui, 96.0f*ui, 22.0f*ui, 0.08f, 0.08f, 0.08f, 0.45f);
		debug_text_add_color(&a->text, (float)a->renderer.width - 110.0f*ui, HUD_MARGIN*ui, 18.0f*ui,
				     0.8f, 0.85f, 0.9f, 0.7f, "%.0f fps", a->fps);
	}
	debug_text_end(&a->text);
}

int app_init(struct app *a, bool headless)
{
	memset(a, 0, sizeof(*a));
	a->headless = headless;

	a->level.count = 0;
	a->bot_count = BOT_DEFAULT_COUNT;
	a->bot_ai_level = BOT_DEFAULT_AI_LEVEL;
	a->player_char = CHAR_ACE;
	a->bot_char = CHAR_ACE;
	actor_spawn_player(&a->krisp, (enum char_kind)a->player_char);
	for (int i = 0; i < MAX_BOTS; i++) {
		actor_spawn_bot(&a->bots[i], (enum char_kind)a->bot_char, i);
		a->bots[i].ai_level = a->bot_ai_level;
		a->bots[i].alive = (i < a->bot_count);
		(void)0;
	}
	match_init(&a->match);
	a->menu_page = MENU_HOME;
	a->menu_index = 0;
	a->map_id = 0;
	a->quit_requested = false;
	a->cam_dist = CAM_DISTANCE;

	camera_init(&a->camera, (vec3){ SPAWN_X, SPAWN_Y + CAM_TARGET_HEIGHT, SPAWN_Z + CAM_DISTANCE },
		    16.0f / 9.0f);
	a->camera.pitch = -0.18f;
	a->camera.pitch_min = THIRD_PITCH_MIN;
	a->camera.pitch_max = THIRD_PITCH_MAX;
	camera_update(&a->camera);

	a->cam_target[0] = a->krisp.body.pos[0];
	a->cam_target[1] = a->krisp.body.pos[1] + CAM_TARGET_HEIGHT;
	a->cam_target[2] = a->krisp.body.pos[2];

	if (headless) {
		log_info("headless mode");
		/* Auto-start a default match for headless verification. */
		a->match.rounds_to_win = 1;
		match_start_game(a);
		return 0;
	}

	if (!window_init(&a->window, &a->input, WINDOW_WIDTH, WINDOW_HEIGHT))
		return -1;
	a->camera.aspect = (float)a->window.fb_width / (float)a->window.fb_height;
	if (!renderer_init(&a->renderer, a->window.fb_width, a->window.fb_height))
		return -1;
	if (!debug_text_init(&a->text)) {
		window_shutdown(&a->window);
		return -1;
	}
	a->player_model_loaded = model_load(&a->player_model, PLAYER_MODEL);
	if (!a->player_model_loaded) {
		log_warn("player model not loaded: %s", PLAYER_MODEL);
	} else {
		model_set_orientation(&a->player_model, PLAYER_MODEL_ROT_X, PLAYER_MODEL_ROT_Y, PLAYER_MODEL_ROT_Z);
		a->player_anim_idle = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_NAME);
		if (a->player_anim_idle < 0)
			a->player_anim_idle = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_FALLBACK);
		a->player_anim_idle_left = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_LEFT_NAME);
		a->player_anim_idle_right = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_RIGHT_NAME);
		if (a->player_anim_idle_left < 0)
			a->player_anim_idle_left = a->player_anim_idle;
		if (a->player_anim_idle_right < 0)
			a->player_anim_idle_right = a->player_anim_idle;
		a->player_anim_run = model_find_anim(&a->player_model, PLAYER_ANIM_RUN_NAME);
		if (a->player_anim_run < 0)
			a->player_anim_run = model_find_anim(&a->player_model, PLAYER_ANIM_WALK_NAME);
		if (a->player_anim_run < 0)
			a->player_anim_run = a->player_anim_idle;
		a->player_anim_jump = model_find_anim(&a->player_model, PLAYER_ANIM_JUMP_NAME);
		if (a->player_anim_jump < 0)
			a->player_anim_jump = a->player_anim_idle;
		a->player_anim_ledge_grab = model_find_anim(&a->player_model, PLAYER_ANIM_LEDGE_GRAB_NAME);
		a->player_anim_ledge_idle = model_find_anim(&a->player_model, PLAYER_ANIM_LEDGE_IDLE_NAME);
		a->player_anim_ledge_climb = model_find_anim(&a->player_model, PLAYER_ANIM_LEDGE_CLIMB_NAME);
		a->player_anim_punch1 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH1_NAME);
		if (a->player_anim_punch1 < 0) a->player_anim_punch1 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH1_FALLBACK);
		a->player_anim_punch2 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH2_NAME);
		if (a->player_anim_punch2 < 0) a->player_anim_punch2 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH2_FALLBACK);
		a->player_anim_punch3 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH3_NAME);
		if (a->player_anim_punch3 < 0) a->player_anim_punch3 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH3_FALLBACK);
		if (a->player_anim_ledge_idle < 0) a->player_anim_ledge_idle = a->player_anim_idle;
		if (a->player_anim_ledge_grab < 0) a->player_anim_ledge_grab = a->player_anim_ledge_idle;
		if (a->player_anim_ledge_climb < 0) a->player_anim_ledge_climb = a->player_anim_run;
		if (a->player_anim_punch1 < 0) a->player_anim_punch1 = a->player_anim_idle;
		if (a->player_anim_punch2 < 0) a->player_anim_punch2 = a->player_anim_punch1;
		if (a->player_anim_punch3 < 0) a->player_anim_punch3 = a->player_anim_punch2;

		if (a->player_anim_idle >= 0)
			model_use_pose(&a->player_model, a->player_anim_idle);
		if (a->player_model.height > 0.0001f)
			a->player_model_scale = PLAYER_HEIGHT / a->player_model.height;
		else
			a->player_model_scale = PLAYER_MODEL_SCALE;
		log_info("player model scale: %.3f (height %.4f) anims idle=%d run=%d jump=%d punch=%d/%d/%d",
			 a->player_model_scale, a->player_model.height,
			 a->player_anim_idle, a->player_anim_run, a->player_anim_jump,
			 a->player_anim_punch1, a->player_anim_punch2, a->player_anim_punch3);
	}

	a->menu_index = 0;
	a->match.screen = SCREEN_MENU;
	return 0;
}

static void app_tick(struct app *a, float dt)
{
	window_poll(&a->window);

	if (a->window.fb_width != a->renderer.width || a->window.fb_height != a->renderer.height) {
		renderer_resize(&a->renderer, a->window.fb_width, a->window.fb_height);
		a->camera.aspect = (float)a->window.fb_width / (float)a->window.fb_height;
	}

	if (a->match.screen == SCREEN_MENU) {
		if (a->input.captured)
			window_capture(&a->window, false);
		app_menu_update(a);
		app_update(a, dt, false);
		a->sim_time += dt;
		app_draw(a);
		window_swap(&a->window);
		input_end_frame(&a->input);
		return;
	}

	/* Match screens */
	if (input_pressed(&a->input, KEY_TAB))
		window_capture(&a->window, !a->input.captured);

	if (a->input.captured && a->match.screen == SCREEN_PLAYING) {
		a->camera.yaw -= a->input.mouse_dx * MOUSE_SENS;
		a->camera.pitch -= a->input.mouse_dy * MOUSE_SENS;
		camera_update(&a->camera);
	}

	if (input_pressed(&a->input, KEY_ESCAPE)) {
		a->match.screen = SCREEN_MENU;
		a->menu_page = MENU_HOME;
		a->menu_index = 0;
		window_capture(&a->window, false);
	}

	/* Context-sensitive R (no old respawn) */
	if (input_pressed(&a->input, KEY_R)) {
		if (a->match.screen == SCREEN_ROUND_OVER) {
			app_start_round(a);
		} else if (a->match.screen == SCREEN_MATCH_OVER) {
			int i;
			match_init(&a->match);
			actor_spawn_player(&a->krisp, (enum char_kind)a->player_char);
			for (i = 0; i < MAX_BOTS; i++) { actor_spawn_bot(&a->bots[i], (enum char_kind)a->bot_char, i); a->bots[i].ai_level = a->bot_ai_level; a->bots[i].alive = (i < a->bot_count); }
			a->match.screen = SCREEN_MENU;
			a->menu_index = 0;
			window_capture(&a->window, false);
		} else if (a->match.screen == SCREEN_PLAYING) {
			/* Restart current round (context-sensitive) */
			match_reset_round(a);
		}
	}

	if (input_pressed(&a->input, KEY_SPACE))
		a->jump_pending = true;
	{
		bool jump = a->jump_pending;
		a->jump_pending = false;
		app_update(a, dt, jump);
	}

	a->sim_time += dt;
	app_draw(a);
	window_swap(&a->window);
	input_end_frame(&a->input);
}

static void app_run_window(struct app *a, long max_frames)
{
	double last = time_now();
	double frame_start = last;
	double fps_accum = 0.0;
	int fps_frames = 0;

	while (window_open(&a->window) && !a->quit_requested) {
		double now = time_now();
		float dt = (float)(now - last);
		int steps = 0;

		last = now;
		if (dt > (float)MAX_FRAME_DT)
			dt = (float)MAX_FRAME_DT;

		fps_accum += now - frame_start;
		frame_start = now;
		fps_frames++;
		if (fps_accum >= 0.25) {
			a->fps = (float)((double)fps_frames / fps_accum);
			fps_accum = 0.0;
			fps_frames = 0;
		}

		a->accum += dt;
		while (a->accum >= FIXED_DT && steps < MAX_STEPS) {
			app_tick(a, (float)FIXED_DT);
			a->accum -= FIXED_DT;
			a->frame++;
			steps++;
			if (max_frames > 0 && a->frame >= max_frames)
				return;
		}

		if (steps == 0) {
			app_tick(a, dt);
			a->frame++;
			if (max_frames > 0 && a->frame >= max_frames)
				return;
		}
	}
}

static void app_run_headless(struct app *a, long max_frames)
{
	long limit = max_frames > 0 ? max_frames : 600;

	for (long i = 0; i < limit; i++) {
		app_update(a, (float)FIXED_DT, false);
		a->sim_time += FIXED_DT;
		a->frame = i + 1;
	}
	log_info("headless: %ld frames, %.3f s simulated", limit, a->sim_time);
}

void app_run(struct app *a, long max_frames)
{
	if (a->headless)
		app_run_headless(a, max_frames);
	else
		app_run_window(a, max_frames);
}

void app_shutdown(struct app *a)
{
	model_free(&a->player_model);
	debug_text_shutdown(&a->text);
	if (!a->headless) {
		renderer_shutdown(&a->renderer);
		window_shutdown(&a->window);
	}
}
