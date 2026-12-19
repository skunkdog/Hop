#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"
#include "core/time.h"
#include "game/moves.h"


static void spawn_explosion(struct app *a, vec3 pos, float radius)
{
	int i;
	for (i = 0; i < EXPLOSION_FX_SLOTS; i++) {
		struct explosion_fx *e = &a->explosions[i];
		if (e->active) continue;
		e->active = true;
		glm_vec3_copy(pos, e->pos);
		e->timer = EXPLOSION_FX_TIME;
		e->radius = radius;
		return;
	}
}

static void on_explosion_cb(void *ud, vec3 pos, float radius)
{
	struct app *a = (struct app *)ud;
	spawn_explosion(a, pos, radius);
}

static void app_add_shake(struct app *a, float amount)
{
	if (!a || amount <= 0.0f)
		return;
	a->cam_shake_strength += amount;
	if (a->cam_shake_strength > HOP_SHAKE_MAX)
		a->cam_shake_strength = HOP_SHAKE_MAX;
	a->cam_shake_time = 0.18f;
}

static void spawn_hit_sparks(struct app *a, vec3 pos, vec3 tint, int count, float power)
{
	int spawned = 0;

	if (!a || count <= 0)
		return;
	for (int i = 0; i < HOP_HITSPARK_MAX && spawned < count; i++) {
		struct hit_spark *s = &a->hit_sparks[i];
		float fi;
		float a1, a2, sp;

		if (s->active)
			continue;
		fi = (float)(i + spawned * 7);
		a1 = sinf(fi * 12.9898f + (float)a->sim_time * 18.0f) * 6.2831853f;
		a2 = cosf(fi * 4.1414f + (float)a->sim_time * 11.0f) * 1.2f;
		sp = HOP_HITSPARK_SPEED * (0.45f + 0.55f * fabsf(sinf(fi * 2.3f))) * power;
		s->active = true;
		glm_vec3_copy(pos, s->pos);
		s->vel[0] = cosf(a1) * sp;
		s->vel[1] = 1.5f + fabsf(sinf(a2)) * sp * 0.8f;
		s->vel[2] = sinf(a1) * sp;
		glm_vec3_copy(tint, s->tint);
		s->life = HOP_HITSPARK_LIFE * (0.75f + 0.25f * fabsf(cosf(fi * 1.7f)));
		s->timer = s->life;
		s->size = HOP_HITSPARK_SIZE * (0.8f + 0.4f * fabsf(sinf(fi * 3.1f)));
		spawned++;
	}
}

static void update_hit_fx(struct app *a, float dt)
{
	if (!a)
		return;
	for (int i = 0; i < HOP_HITSPARK_MAX; i++) {
		struct hit_spark *s = &a->hit_sparks[i];
		if (!s->active)
			continue;
		s->timer -= dt;
		if (s->timer <= 0.0f) {
			s->active = false;
			continue;
		}
		s->vel[1] -= HOP_HITSPARK_GRAVITY * dt;
		glm_vec3_muladds(s->vel, dt, s->pos);
	}
	for (int i = 0; i < 2; i++) {
		struct explosion_fx *e = &a->respawn_fx[i];
		if (!e->active) continue;
		e->timer -= dt;
		if (e->timer <= 0.0f) e->active = false;
	}
	if (a->cam_shake_strength > 0.0f || a->cam_shake_time > 0.0f) {
		float t = (float)a->sim_time;
		a->cam_shake_time -= dt;
		a->cam_shake_strength *= expf(-HOP_SHAKE_DECAY * dt);
		if (a->cam_shake_time <= 0.0f || a->cam_shake_strength < 0.001f) {
			a->cam_shake_time = 0.0f;
			a->cam_shake_strength = 0.0f;
			glm_vec3_zero(a->cam_shake_offset);
		} else {
			a->cam_shake_offset[0] = sinf(t * 53.0f) * a->cam_shake_strength;
			a->cam_shake_offset[1] = cosf(t * 67.0f) * a->cam_shake_strength * 0.6f;
			a->cam_shake_offset[2] = sinf(t * 41.0f) * a->cam_shake_strength * 0.4f;
		}
	} else {
		glm_vec3_zero(a->cam_shake_offset);
	}
	if (a->ko_zoom > 0.0f) {
		a->ko_zoom *= expf(-HOP_KO_ZOOM_DECAY * dt);
		if (a->ko_zoom < 0.01f) a->ko_zoom = 0.0f;
	}
}

static void draw_hit_fx(struct app *a, const struct camera *cam)
{
	renderer_fx_begin(&a->renderer, cam);
	for (int i = 0; i < HOP_HITSPARK_MAX; i++) {
		struct hit_spark *s = &a->hit_sparks[i];
		float k;
		vec4 col;
		vec3 half;
		if (!s->active || s->life <= 0.0f)
			continue;
		k = s->timer / s->life;
		if (k < 0.0f) k = 0.0f;
		col[0] = s->tint[0];
		col[1] = s->tint[1];
		col[2] = s->tint[2];
		col[3] = 0.85f * k;
		half[0] = half[1] = half[2] = s->size * (0.6f + 0.4f * k);
		renderer_fx_box(&a->renderer, s->pos, half, col);
	}
	renderer_fx_end(&a->renderer);
}

static void actor_spawn_player(struct app *app, struct actor *a, enum char_kind kind)
{
	vec3 spawn;
	float facing;
	level_player_spawn(&app->level, spawn, &facing);
	actor_init(a, kind, spawn, facing);
}

static void actor_spawn_bot(struct app *app, struct actor *a, enum char_kind kind, int idx)
{
	vec3 spawn;
	float facing;
	level_bot_spawn(&app->level, idx, spawn, &facing);
	actor_init(a, kind, spawn, facing);
}

static void match_reset_round(struct app *a)
{
	int i;
	actor_spawn_player(a, &a->krisp, (enum char_kind)a->player_char);
	a->krisp.ai_level = 0;
	for (i = 0; i < a->bot_count; i++) {
		actor_spawn_bot(a, &a->bots[i], (enum char_kind)a->bot_char, i);
		a->bots[i].ai_level = a->bot_ai_level;
		a->bots[i].alive = true;
		bot_brain_reset(&a->bots[i].brain, (unsigned int)(i * 101 + a->bot_ai_level * 13 + 7), a->bot_ai_level);
	}
	for (i = a->bot_count; i < MAX_BOTS; i++)
		a->bots[i].alive = false;
	a->cam_target[0] = a->krisp.body.pos[0];
	a->cam_target[1] = a->krisp.body.pos[1] + CAM_TARGET_HEIGHT;
	a->cam_target[2] = a->krisp.body.pos[2];
	a->cam_lean = 0.0f;
	a->cam_dist = CAM_DISTANCE;
	a->jump_pending = false;
	projectiles_reset(&a->projectiles);
	for (i = 0; i < EXPLOSION_FX_SLOTS; i++)
		a->explosions[i].active = false;
	for (i = 0; i < HOP_HITSPARK_MAX; i++)
		a->hit_sparks[i].active = false;
	for (i = 0; i < 2; i++)
		a->respawn_fx[i].active = false;
	a->cam_shake_time = 0.0f;
	a->cam_shake_strength = 0.0f;
	glm_vec3_zero(a->cam_shake_offset);
	a->ko_zoom = 0.0f;
	a->prev_grounded = a->krisp.body.grounded;
	a->prev_alive[0] = a->krisp.alive;
	a->prev_hit_flash[0] = a->krisp.hit_flash;
	for (i = 0; i < MAX_BOTS; i++) { a->prev_alive[1 + i] = a->bots[i].alive; a->prev_hit_flash[1 + i] = a->bots[i].hit_flash; }
	a->prev_proj_count = 0;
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

static bool actor_is_out(const struct actor *a)
{
	return a->body.pos[1] < RING_OUT_Y ||
	       a->body.pos[0] < -RING_OUT_X || a->body.pos[0] > RING_OUT_X ||
	       a->body.pos[2] < -RING_OUT_Z || a->body.pos[2] > RING_OUT_Z;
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
	if (clip[3] <= 0.001f) { *ok = false; return; }
	*sx = (clip[0] / clip[3] * 0.5f + 0.5f) * (float)width;
	*sy = (1.0f - (clip[1] / clip[3] * 0.5f + 0.5f)) * (float)height;
	*ok = (*sx >= -200.0f && *sx <= (float)width + 200.0f && *sy >= -200.0f && *sy <= (float)height + 200.0f);
}

static void build_world(struct app *a, struct actor *self, struct move_world *w, struct actor **actors, int *count)
{
	int i;
	*count = 0;
	actors[(*count)++] = &a->krisp;
	for (i = 0; i < a->bot_count; i++) {
		if (&a->bots[i] == self) continue;
		actors[(*count)++] = &a->bots[i];
	}
	/* include self? targets are others; we pass all actors for projectile collision */
	w->level = &a->level;
	w->actor_count = 0;
	for (i = 0; i < *count; i++) w->actors[w->actor_count++] = actors[i];
	if (self) {
		bool has_self = false;
		for (i = 0; i < w->actor_count; i++) if (w->actors[i] == self) has_self = true;
		if (!has_self && w->actor_count < MAX_ACTORS) w->actors[w->actor_count++] = self;
	}
	w->projectiles = &a->projectiles;
	w->on_explosion = on_explosion_cb;
	w->fx_ud = a;
}
static struct actor *find_player_grab_target(struct app *a, const struct actor *attacker, vec3 forward)
{
	struct actor *best = NULL;
	float best_d2 = 1e9f;
	vec3 hit_pos;
	int bi;

	hit_pos[0] = attacker->body.pos[0] + forward[0] * GRAB_RANGE;
	hit_pos[1] = attacker->body.pos[1] + attacker->body.height * 0.6f;
	hit_pos[2] = attacker->body.pos[2] + forward[2] * GRAB_RANGE;
	for (bi = 0; bi < a->bot_count; bi++) {
		struct actor *bot = &a->bots[bi];
		vec3 tc, d;
		float r, d2;
		if (!bot->alive || bot == attacker) continue;
		if (bot->combat.grabbed || bot->combat.grab_immunity > 0.0f) continue;
		if (combat_is_intangible(&bot->combat)) continue;
		tc[0] = bot->body.pos[0]; tc[1] = bot->body.pos[1] + bot->body.height * 0.6f; tc[2] = bot->body.pos[2];
		glm_vec3_sub(tc, hit_pos, d);
		d2 = glm_vec3_dot(d, d);
		r = GRAB_RADIUS + bot->body.radius + 0.35f;
		if (d2 <= r * r && d2 < best_d2) { best_d2 = d2; best = bot; }
	}
	return best;
}

static void actor_tick_common(struct actor *ac, float dt)
{
	if (ac->hit_flash > 0.0f) { ac->hit_flash -= dt; if (ac->hit_flash < 0.0f) ac->hit_flash = 0.0f; }
}

static void camera_follow_ex(struct app *a, float dt, const vec3 offset)
{
	vec3 target, back;
	float k = 1.0f - expf(-CAM_SMOOTH * dt);
	float want = CAM_DISTANCE - a->ko_zoom;
	float rate, kd;

	if (want < CAM_MIN_DIST) want = CAM_MIN_DIST;
	target[0] = a->krisp.body.pos[0] + (offset ? offset[0] : 0.0f);
	target[1] = a->krisp.body.pos[1] + (offset ? offset[1] : 0.0f) + CAM_TARGET_HEIGHT + a->cam_lean;
	target[2] = a->krisp.body.pos[2] + (offset ? offset[2] : 0.0f);
	for (int i = 0; i < 3; i++) a->cam_target[i] += (target[i] - a->cam_target[i]) * k;

	glm_vec3_negate_to(a->camera.forward, back);
	{
		float hit = level_ray_distance(&a->level, a->cam_target, back, CAM_DISTANCE, CAM_COLLIDE_PAD);
		if (hit < CAM_DISTANCE) {
			float clipped = hit - CAM_COLLIDE_PAD * 0.5f;
			if (clipped < want) want = clipped;
		}
		if (want < CAM_MIN_DIST) want = CAM_MIN_DIST;
	}
	rate = want < a->cam_dist ? CAM_ZOOM_IN_SPEED : CAM_ZOOM_OUT_SPEED;
	kd = 1.0f - expf(-rate * dt);
	a->cam_dist += (want - a->cam_dist) * kd;
	glm_vec3_scale(back, a->cam_dist, back);
	glm_vec3_add(a->cam_target, back, a->camera.pos);
}

static void camera_follow(struct app *a, float dt)
{
	camera_follow_ex(a, dt, NULL);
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
		if (max_t < 0.0f) max_t = 0.0f;
		*anim_time = (local < max_t) ? local : max_t;
	} else {
		*anim_time = fmodf((float)a->sim_time, 1.0f);
	}
	if (*anim < 0) *anim = a->player_anim_idle;
}

static void app_respawn_actor(struct app *a, struct actor *ac, bool is_player, int bot_idx)
{
	vec3 spawn;
	float facing;
	enum char_kind kind = ac->kind;
	int ai = ac->ai_level;
	struct actor *others[MAX_ACTORS];
	int n = 0;

	if (is_player)
		level_player_spawn(&a->level, spawn, &facing);
	else
		level_bot_spawn(&a->level, bot_idx, spawn, &facing);
	actor_init(ac, kind, spawn, facing);
	ac->ai_level = ai;
	ac->alive = true;
	ac->combat.respawn_invuln = HOP_RESPAWN_INVULN;
	if (!is_player)
		bot_brain_reset(&ac->brain, (unsigned int)(bot_idx * 101 + ai * 13 + 7), ai);
	{
		struct explosion_fx *fx = &a->respawn_fx[is_player ? 0 : 1];
		fx->active = true;
		glm_vec3_copy(spawn, fx->pos);
		fx->pos[1] += ac->body.height * 0.5f;
		fx->timer = HOP_RESPAWN_FX_TIME;
		fx->radius = HOP_RESPAWN_FX_RADIUS;
	}
	{
		vec3 pos = { spawn[0], spawn[1] + ac->body.height * 0.6f, spawn[2] };
		vec3 tint = { 0.45f, 0.95f, 1.0f };
		spawn_hit_sparks(a, pos, tint, 10, 0.8f);
		audio_play(&a->audio, SFX_RESPAWN);
	}
	/* Clear stale grab references to this actor. */
	others[n++] = &a->krisp;
	for (int i = 0; i < a->bot_count && n < MAX_ACTORS; i++)
		others[n++] = &a->bots[i];
	for (int i = 0; i < n; i++) {
		if (others[i] == ac)
			continue;
		if (others[i]->grab_target == ac)
			actor_cancel_grab(others[i]);
	}
}

static void app_finish_round(struct app *a, bool player_won)
{
	match_end_round(&a->match, player_won);
}

static void app_handle_kos(struct app *a)
{
	bool player_out;
	bool opp_out;

	if (a->match.screen != SCREEN_PLAYING)
		return;

	player_out = !a->krisp.alive;
	opp_out = false;
	for (int i = 0; i < a->bot_count; i++) {
		if (!a->bots[i].alive) {
			opp_out = true;
			break;
		}
	}
	if (!player_out && !opp_out)
		return;

	/* Simultaneous KO: both lose a stock. */
	if (player_out && opp_out) {
		if (a->match.player_stocks > 0) a->match.player_stocks--;
		if (a->match.opponent_stocks > 0) a->match.opponent_stocks--;
		if (a->match.player_stocks <= 0 && a->match.opponent_stocks <= 0) {
			/* sudden-death style: draw goes to replay round; treat as player loss to keep deterministic */
			a->match.player_stocks = 0;
			a->match.opponent_stocks = 0;
			app_finish_round(a, false);
			return;
		}
		if (a->match.player_stocks <= 0) {
			app_finish_round(a, false);
			return;
		}
		if (a->match.opponent_stocks <= 0) {
			app_finish_round(a, true);
			return;
		}
		app_respawn_actor(a, &a->krisp, true, 0);
		for (int i = 0; i < a->bot_count; i++)
			app_respawn_actor(a, &a->bots[i], false, i);
		return;
	}

	if (player_out) {
		if (a->match.player_stocks > 0) a->match.player_stocks--;
		if (a->match.player_stocks <= 0) {
			app_finish_round(a, false);
			return;
		}
		app_respawn_actor(a, &a->krisp, true, 0);
		return;
	}

	if (opp_out) {
		if (a->match.opponent_stocks > 0) a->match.opponent_stocks--;
		if (a->match.opponent_stocks <= 0) {
			app_finish_round(a, true);
			return;
		}
		for (int i = 0; i < a->bot_count; i++) {
			if (!a->bots[i].alive)
				app_respawn_actor(a, &a->bots[i], false, i);
		}
		return;
	}
}

static void app_start_round(struct app *a)
{
	int i;
	match_begin_round(&a->match);
	match_reset_round(a);
	for (i = 0; i < HOP_HITSPARK_MAX; i++)
		a->hit_sparks[i].active = false;
	for (i = 0; i < 2; i++)
		a->respawn_fx[i].active = false;
	a->ko_zoom = 0.0f;
	a->cam_shake_time = 0.0f;
	a->cam_shake_strength = 0.0f;
	glm_vec3_zero(a->cam_shake_offset);
}

static void update_explosions(struct app *a, float dt)
{
	int i;
	for (i = 0; i < EXPLOSION_FX_SLOTS; i++) {
		struct explosion_fx *e = &a->explosions[i];
		if (!e->active) continue;
		e->timer -= dt;
		if (e->timer <= 0.0f) e->active = false;
	}
}
static void bot_ai_update_one(struct app *a, struct actor *bot, int bi, float dt)
{
	struct actor *target = &a->krisp;
	struct bot_cmd cmd;
	struct input synth;
	struct action_intent intent;
	struct move_world mw;
	struct actor *actors[MAX_ACTORS];
	int acount = 0;
	bool skip_move, can_act;

	if (!bot->alive) {
		if (bot->grab_target || bot->combat.grab_startup > 0.0f || bot->combat.grab_recovery > 0.0f || bot->combat.grab_hold > 0.0f)
			actor_cancel_grab(bot);
		return;
	}

	actor_tick_common(bot, dt);

	bot_brain_update(&bot->brain, bot, target, &a->level, dt, bot->ai_level, bi);
	bot_brain_build_cmd(&bot->brain, bot, target, &a->level, dt, bot->ai_level, &cmd);
	bot_cmd_to_input(&cmd, &synth);
	bot_cmd_to_intent(&cmd, &intent);

	{
		skip_move = combat_pre_update(&bot->combat, &bot->body, &synth, cmd.look_yaw, dt);
		if (!skip_move)
			player_update(&bot->body, &a->level, &synth, cmd.jump_pressed, cmd.look_yaw, dt);
		combat_post_update(&bot->combat, &bot->body, &a->level, dt);
	}
	can_act = (combat_can_act(&bot->combat) && !moves_is_busy(bot));

	build_world(a, bot, &mw, actors, &acount);

	/* Grab / throw. */
	if (bot->grab_target && bot->combat.grab_hold > 0.0f) {
		if (cmd.throw_dir != GRAB_THROW_NONE) {
			actor_throw(bot, cmd.throw_dir);
			can_act = false;
		}
	} else if (cmd.grab_pressed && bot->body.grounded && (can_act || bot->combat.shielding)) {
		vec3 gforward; moves_aim_dir(cmd.look_yaw, cmd.look_pitch, gforward); gforward[1] = 0.0f;
		if (glm_vec3_norm2(gforward) < 1e-6f) { gforward[0] = -sinf(cmd.look_yaw); gforward[2] = -cosf(cmd.look_yaw); }
		glm_vec3_normalize(gforward);
		if (actor_try_grab(bot, target, gforward))
			bot->brain.shield_timer = 0.0f;
		can_act = false;
	}
	actor_update_grab(bot, dt);
	if (bot->grab_target || bot->combat.grab_startup > 0.0f || bot->combat.grab_recovery > 0.0f || bot->combat.grab_hold > 0.0f)
		can_act = false;

	/* Moves (shared action intent). */
	if (can_act)
		moves_handle_intent(&mw, bot, &intent, can_act);
	{
		vec3 steer = { 0,0,0 };
		bot_cmd_to_intent(&cmd, &intent);
		glm_vec3_copy(intent.move_dir, steer);
		moves_advance(&mw, bot, steer, dt);
	}

	/* Facing. */
	{
		float spd2 = sqrtf(bot->body.vel[0]*bot->body.vel[0] + bot->body.vel[2]*bot->body.vel[2]);
		if (moves_is_busy(bot)) {
			/* keep move facing */
		} else if (bot->body.ledge_hanging || bot->body.ledge_climbing) {
			bot->facing = atan2f(-bot->body.ledge_normal[0], -bot->body.ledge_normal[2]);
		} else if (spd2 > 0.2f) {
			bot->facing = atan2f(bot->body.vel[0], bot->body.vel[2]);
		} else {
			bot->facing = cmd.look_yaw + 3.14159265f;
		}
	}

	if (actor_is_out(bot)) bot->alive = false;
}
static void app_actor_sfx(struct app *a, const struct actor *ac, int idx, vec3 hit_tint)
{
	if (!a || !ac || idx < 0 || idx >= MAX_ACTORS)
		return;
	if (ac->hit_flash > a->prev_hit_flash[idx] + 0.01f) {
		vec3 pos = { ac->body.pos[0], ac->body.pos[1] + ac->body.height * 0.6f, ac->body.pos[2] };
		audio_play(&a->audio, SFX_HIT);
		spawn_hit_sparks(a, pos, hit_tint, HOP_HITSPARK_HIT_COUNT, 1.0f);
		app_add_shake(a, HOP_SHAKE_HIT_BASE + ac->damage_pct * HOP_SHAKE_HIT_PER_DAMAGE);
	}
	if (a->prev_alive[idx] && !ac->alive) {
		vec3 pos = { ac->body.pos[0], ac->body.pos[1] + ac->body.height * 0.5f, ac->body.pos[2] };
		vec3 tint = { 1.0f, 0.4f, 0.25f };
		audio_play(&a->audio, SFX_KO);
		spawn_hit_sparks(a, pos, tint, HOP_HITSPARK_KO_COUNT, 1.4f);
		app_add_shake(a, HOP_SHAKE_KO);
		a->ko_zoom = HOP_KO_ZOOM_AMOUNT;
	}
	if (!a->prev_shielding[idx] && ac->combat.shielding)
		audio_play_cooldown(&a->audio, SFX_SHIELD, 0.08f);
	if (ac->combat.shield_flash > a->prev_shield_flash[idx] + 0.01f)
		audio_play_cooldown(&a->audio, SFX_SHIELD, 0.05f);
	if (a->prev_dodge_timer[idx] <= 0.0f && ac->combat.dodge_timer > 0.0f)
		audio_play_cooldown(&a->audio, SFX_DODGE, 0.08f);
	if (a->prev_grab_hold[idx] <= 0.0f && ac->combat.grab_hold > 0.0f)
		audio_play_cooldown(&a->audio, SFX_GRAB, 0.08f);
	if (ac->combat.grab_throw_anim > a->prev_grab_throw_anim[idx] + 0.01f)
		audio_play_cooldown(&a->audio, SFX_THROW, 0.08f);
	if (a->prev_respawn_invuln[idx] <= 0.0f && ac->combat.respawn_invuln > 0.0f)
		audio_play_cooldown(&a->audio, SFX_RESPAWN, 0.1f);

	a->prev_hit_flash[idx] = ac->hit_flash;
	a->prev_alive[idx] = ac->alive;
	a->prev_shielding[idx] = ac->combat.shielding;
	a->prev_dodge_timer[idx] = ac->combat.dodge_timer;
	a->prev_shield_flash[idx] = ac->combat.shield_flash;
	a->prev_grab_hold[idx] = ac->combat.grab_hold;
	a->prev_grab_throw_anim[idx] = ac->combat.grab_throw_anim;
	a->prev_respawn_invuln[idx] = ac->combat.respawn_invuln;
}
static void app_update(struct app *a, float dt, bool jump)
{
	float speed;
	bool can_act = false;
	struct move_world mw;
	struct actor *actors[MAX_ACTORS];
	int acount = 0;

	if (a->match.screen == SCREEN_MENU) { camera_follow(a, dt); return; }
	if (a->match.screen == SCREEN_ROUND_OVER || a->match.screen == SCREEN_MATCH_OVER) { camera_follow(a, dt); return; }

	/* Player */
	{
		bool skip_move;
		skip_move = combat_pre_update(&a->krisp.combat, &a->krisp.body, &a->input, a->camera.yaw, dt);
		if (!skip_move)
			player_update(&a->krisp.body, &a->level, &a->input, jump, a->camera.yaw, dt);
		combat_post_update(&a->krisp.combat, &a->krisp.body, &a->level, dt);
	}

	can_act = (combat_can_act(&a->krisp.combat) && !moves_is_busy(&a->krisp));
	build_world(a, &a->krisp, &mw, actors, &acount);

	/* Grab / throw (C + LMB). */
	{
		struct actor *self = &a->krisp;
		vec3 gforward; moves_aim_dir(a->camera.yaw, a->camera.pitch, gforward); gforward[1] = 0.0f;
		bool grab_attempted = false;
		if (glm_vec3_norm2(gforward) < 1e-6f) { gforward[0] = -sinf(a->camera.yaw); gforward[2] = -cosf(a->camera.yaw); }
		glm_vec3_normalize(gforward);
		if (a->input.captured && self->alive && self->body.grounded) {
			if (self->grab_target && self->combat.grab_hold > 0.0f) {
				enum grab_throw_dir td = GRAB_THROW_NONE;
				if (input_pressed(&a->input, KEY_W)) td = GRAB_THROW_UP;
				else if (input_pressed(&a->input, KEY_S)) td = GRAB_THROW_DOWN;
				else if (input_pressed(&a->input, KEY_A)) td = GRAB_THROW_BACK;
				else if (input_pressed(&a->input, KEY_D)) td = GRAB_THROW_FORWARD;
				else if (input_mouse_pressed(&a->input, MOUSE_LEFT)) td = GRAB_THROW_FORWARD;
				if (td != GRAB_THROW_NONE) { actor_throw(self, td); grab_attempted = true; }
			} else if (!self->grab_target && self->combat.grab_startup <= 0.0f &&
				   self->combat.grab_recovery <= 0.0f && self->combat.grab_hold <= 0.0f &&
				   input_down(&a->input, KEY_F) && input_mouse_pressed(&a->input, MOUSE_LEFT)) {
				if (can_act || self->combat.shielding) {
					struct actor *gt = find_player_grab_target(a, self, gforward);
					actor_try_grab(self, gt, gforward);
					grab_attempted = true;
				}
			}
		}
		actor_update_grab(self, dt);
		if (grab_attempted || self->grab_target || self->combat.grab_startup > 0.0f || self->combat.grab_recovery > 0.0f || self->combat.grab_hold > 0.0f)
			can_act = false;
	}

	/* Action intents (LMB/RMB/E/Q). */
	if (a->input.captured && a->krisp.alive && can_act) {
		struct action_intent intent;
		vec3 aim; moves_aim_dir(a->camera.yaw, a->camera.pitch, aim);
		moves_intent_from_input(&a->input, a->camera.yaw, aim, &intent);
		/* F+LMB is grab, not normal attack. */
		if (input_down(&a->input, KEY_F)) intent.normal_pressed = false;
		moves_handle_intent(&mw, &a->krisp, &intent, can_act);
	}
	{
		vec3 steer = {0,0,0};
		moves_move_dir_from_input(&a->input, a->camera.yaw, steer);
		moves_advance(&mw, &a->krisp, steer, dt);
	}

	/* Ring out */
	if (actor_is_out(&a->krisp)) a->krisp.alive = false;

	/* Camera / facing / anim */
	a->cam_lean += (((a->krisp.body.pos[1] - a->cam_target[1]) * 0.5f) - a->cam_lean) * (1.0f - expf(-8.0f * dt));
	camera_follow(a, dt);
	camera_update(&a->camera);
	update_hit_fx(a, dt);
	glm_vec3_add(a->camera.pos, a->cam_shake_offset, a->camera.pos);
	camera_update(&a->camera);

	speed = sqrtf(a->krisp.body.vel[0] * a->krisp.body.vel[0] + a->krisp.body.vel[2] * a->krisp.body.vel[2]);
	if (moves_is_busy(&a->krisp)) {
		/* facing locked by move */
	} else if (a->krisp.body.ledge_hanging || a->krisp.body.ledge_climbing) {
		a->krisp.facing = atan2f(-a->krisp.body.ledge_normal[0], -a->krisp.body.ledge_normal[2]);
	} else if (speed > 0.2f) {
		a->krisp.facing = atan2f(a->krisp.body.vel[0], a->krisp.body.vel[2]);
	}
	{
		float anim_rate;
		if (a->krisp.body.grounded && speed > 0.3f) anim_rate = PLAYER_ANIM_RUN_SPEED * (speed / RUN_SPEED);
		else anim_rate = PLAYER_ANIM_IDLE_SPEED;
		if (anim_rate < 0.05f) anim_rate = 0.05f;
		if (anim_rate > PLAYER_ANIM_MAX_RATE) anim_rate = PLAYER_ANIM_MAX_RATE;
		a->krisp.anim_time += dt * anim_rate;
	}

	actor_tick_common(&a->krisp, dt);

	/* Projectiles / explosions */
	{
		struct actor *all[MAX_ACTORS];
		int n = 0;
		all[n++] = &a->krisp;
		for (int i = 0; i < a->bot_count; i++) all[n++] = &a->bots[i];
		projectiles_update(&a->projectiles, &a->level, all, n, dt, on_explosion_cb, a);
	}
	update_explosions(a, dt);

	/* SFX / hit FX triggers */
	{
		int proj_count = 0;
		int i;
		for (i = 0; i < MAX_PROJECTILES; i++) if (a->projectiles.items[i].active) proj_count++;
		if (proj_count > a->prev_proj_count) audio_play(&a->audio, SFX_SHOOT);
		a->prev_proj_count = proj_count;

		if (a->prev_grounded && !a->krisp.body.grounded && a->krisp.body.vel[1] > 1.0f) audio_play(&a->audio, SFX_JUMP);
		if (!a->prev_grounded && a->krisp.body.grounded) audio_play(&a->audio, SFX_LAND);
		a->prev_grounded = a->krisp.body.grounded;

		{
			vec3 t0 = { 1.0f, 0.65f, 0.35f };
			app_actor_sfx(a, &a->krisp, 0, t0);
		}
		for (i = 0; i < a->bot_count; i++) {
			vec3 t1 = { 1.0f, 0.85f, 0.35f };
			app_actor_sfx(a, &a->bots[i], 1 + i, t1);
		}
	}

	/* Bots */
	{
		int bi;
		for (bi = 0; bi < a->bot_count; bi++)
			bot_ai_update_one(a, &a->bots[bi], bi, dt);
		app_handle_kos(a);
	}
}

/* ------------------------------------------------------------------ */
/* LAN 1v1 shared simulation and session glue                         */
/* ------------------------------------------------------------------ */

static void lan_build_world(struct app *a, struct actor *self,
			    struct actor *other, struct move_world *w)
{
	memset(w, 0, sizeof(*w));
	w->level = &a->level;
	w->actor_count = 0;
	w->actors[w->actor_count++] = self;
	if (other && other != self)
		w->actors[w->actor_count++] = other;
	w->projectiles = &a->projectiles;
	w->on_explosion = on_explosion_cb;
	w->fx_ud = a;
}

static struct actor *lan_find_grab_target(struct actor *attacker,
					  struct actor *other, vec3 forward)
{
	vec3 hit_pos, tc, d;
	float r, d2;

	if (!attacker || !other || other == attacker)
		return NULL;
	if (!other->alive || other->combat.grabbed || other->combat.grab_immunity > 0.0f)
		return NULL;
	if (combat_is_intangible(&other->combat))
		return NULL;
	hit_pos[0] = attacker->body.pos[0] + forward[0] * GRAB_RANGE;
	hit_pos[1] = attacker->body.pos[1] + attacker->body.height * 0.6f;
	hit_pos[2] = attacker->body.pos[2] + forward[2] * GRAB_RANGE;
	tc[0] = other->body.pos[0];
	tc[1] = other->body.pos[1] + other->body.height * 0.6f;
	tc[2] = other->body.pos[2];
	glm_vec3_sub(tc, hit_pos, d);
	d2 = glm_vec3_dot(d, d);
	r = GRAB_RADIUS + other->body.radius + 0.35f;
	if (d2 <= r * r)
		return other;
	return NULL;
}

/* Advance one fighter through the shared player/combat/move pipeline using a
 * canonical input state. `jump` is the one-frame jump edge. */
static void lan_step_fighter(struct app *a, struct actor *self, struct actor *other,
			     const struct input *in, float cam_yaw, float cam_pitch,
			     bool jump, float dt)
{
	struct move_world mw;
	vec3 aim, steer;
	bool can_act = false;
	bool grab_attempted = false;

	if (!self)
		return;
	actor_tick_common(self, dt);
	if (!self->alive) {
		if (self->grab_target || self->combat.grab_startup > 0.0f ||
		    self->combat.grab_recovery > 0.0f || self->combat.grab_hold > 0.0f)
			actor_cancel_grab(self);
		return;
	}

	{
		bool skip_move = combat_pre_update(&self->combat, &self->body, in,
						   cam_yaw, dt);
		if (!skip_move)
			player_update(&self->body, &a->level, in, jump, cam_yaw, dt);
		combat_post_update(&self->combat, &self->body, &a->level, dt);
	}
	can_act = combat_can_act(&self->combat) && !moves_is_busy(self);
	lan_build_world(a, self, other, &mw);
	moves_aim_dir(cam_yaw, cam_pitch, aim);

	/* Grab / throw. */
	{
		vec3 gforward;

		moves_aim_dir(cam_yaw, 0.0f, gforward);
		if (glm_vec3_norm2(gforward) < 1e-6f) {
			gforward[0] = -sinf(cam_yaw);
			gforward[1] = 0.0f;
			gforward[2] = -cosf(cam_yaw);
		}
		if (glm_vec3_norm2(gforward) > 1e-6f)
			glm_vec3_normalize(gforward);
		if (in->captured && self->alive && self->body.grounded) {
			if (self->grab_target && self->combat.grab_hold > 0.0f) {
				enum grab_throw_dir td = GRAB_THROW_NONE;

				if (input_pressed(in, KEY_W)) td = GRAB_THROW_UP;
				else if (input_pressed(in, KEY_S)) td = GRAB_THROW_DOWN;
				else if (input_pressed(in, KEY_A)) td = GRAB_THROW_BACK;
				else if (input_pressed(in, KEY_D)) td = GRAB_THROW_FORWARD;
				else if (input_mouse_pressed(in, MOUSE_LEFT)) td = GRAB_THROW_FORWARD;
				if (td != GRAB_THROW_NONE) {
					actor_throw(self, td);
					grab_attempted = true;
				}
			} else if (!self->grab_target &&
				   self->combat.grab_startup <= 0.0f &&
				   self->combat.grab_recovery <= 0.0f &&
				   self->combat.grab_hold <= 0.0f &&
				   input_down(in, KEY_F) &&
				   input_mouse_pressed(in, MOUSE_LEFT)) {
				if (can_act || self->combat.shielding) {
					struct actor *gt = lan_find_grab_target(self, other, gforward);

					actor_try_grab(self, gt, gforward);
					grab_attempted = true;
				}
			}
		}
	}
	actor_update_grab(self, dt);
	if (grab_attempted || self->grab_target ||
	    self->combat.grab_startup > 0.0f ||
	    self->combat.grab_recovery > 0.0f ||
	    self->combat.grab_hold > 0.0f)
		can_act = false;

	if (in->captured && self->alive && can_act) {
		struct action_intent intent;

		moves_intent_from_input(in, cam_yaw, aim, &intent);
		if (input_down(in, KEY_F))
			intent.normal_pressed = false;
		moves_handle_intent(&mw, self, &intent, can_act);
	}
	moves_move_dir_from_input(in, cam_yaw, steer);
	moves_advance(&mw, self, steer, dt);

	/* Facing + model animation phase. */
	{
		float speed = sqrtf(self->body.vel[0] * self->body.vel[0] +
				    self->body.vel[2] * self->body.vel[2]);

		if (moves_is_busy(self)) {
			/* facing locked by move */
		} else if (self->body.ledge_hanging || self->body.ledge_climbing) {
			self->facing = atan2f(-self->body.ledge_normal[0],
					      -self->body.ledge_normal[2]);
		} else if (speed > 0.2f) {
			self->facing = atan2f(self->body.vel[0], self->body.vel[2]);
		}
		{
			float anim_rate;

			if (self->body.grounded && speed > 0.3f)
				anim_rate = PLAYER_ANIM_RUN_SPEED * (speed / RUN_SPEED);
			else
				anim_rate = PLAYER_ANIM_IDLE_SPEED;
			if (anim_rate < 0.05f)
				anim_rate = 0.05f;
			if (anim_rate > PLAYER_ANIM_MAX_RATE)
				anim_rate = PLAYER_ANIM_MAX_RATE;
			self->anim_time += dt * anim_rate;
		}
	}
	if (actor_is_out(self))
		self->alive = false;
}


static void lan_sfx_update(struct app *a)
{
	int proj_count = 0;

	for (int i = 0; i < MAX_PROJECTILES; i++)
		if (a->projectiles.items[i].active)
			proj_count++;
	if (proj_count > a->prev_proj_count)
		audio_play(&a->audio, SFX_SHOOT);
	a->prev_proj_count = proj_count;

	if (a->prev_grounded && !a->krisp.body.grounded && a->krisp.body.vel[1] > 1.0f)
		audio_play(&a->audio, SFX_JUMP);
	if (!a->prev_grounded && a->krisp.body.grounded)
		audio_play(&a->audio, SFX_LAND);
	a->prev_grounded = a->krisp.body.grounded;

	{
		vec3 t0 = { 1.0f, 0.65f, 0.35f };
		app_actor_sfx(a, &a->krisp, 0, t0);
	}
	if (a->bot_count > 0) {
		vec3 t1 = { 1.0f, 0.85f, 0.35f };
		app_actor_sfx(a, &a->bots[0], 1, t1);
	}
}

static void app_lan_discovery_close(struct app *a)
{
	if (!a)
		return;
	net_socket_close(&a->lan_disc_sock);
	a->lan_disc_sock.fd = -1;
}

static void app_lan_discovery_reset(struct app *a)
{
	if (!a)
		return;
	a->lan_host_count = 0;
	a->lan_host_sel = 0;
	a->lan_disc_timer = 0.0f;
	memset(a->lan_hosts, 0, sizeof(a->lan_hosts));
}

static void app_lan_discovery_open(struct app *a)
{
	struct net_addr bcast;
	uint8_t pkt[12];

	if (!a)
		return;
	app_lan_discovery_reset(a);
	app_lan_discovery_close(a);
	if (!net_socket_open(&a->lan_disc_sock, 0))
		return;
	net_enable_broadcast(&a->lan_disc_sock);
	/* Send an initial DISCOVER probe. */
	memset(pkt, 0, sizeof(pkt));
	pkt[0] = (uint8_t)(HOP_LAN_MAGIC & 0xffu);
	pkt[1] = (uint8_t)((HOP_LAN_MAGIC >> 8) & 0xffu);
	pkt[2] = (uint8_t)((HOP_LAN_MAGIC >> 16) & 0xffu);
	pkt[3] = (uint8_t)((HOP_LAN_MAGIC >> 24) & 0xffu);
	pkt[4] = (uint8_t)(HOP_LAN_VERSION & 0xffu);
	pkt[5] = (uint8_t)((HOP_LAN_VERSION >> 8) & 0xffu);
	pkt[6] = (uint8_t)LAN_MSG_DISCOVER;
	if (net_addr_broadcast(&bcast, HOP_LAN_PORT))
		net_send(&a->lan_disc_sock, &bcast, pkt, sizeof(pkt));
	a->lan_disc_timer = (float)HOP_LAN_DISCOVERY_INTERVAL;
}

static void app_lan_discovery_push(struct app *a, const char *ip,
				   const char *name, bool joinable)
{
	int idx = -1;

	if (!a || !ip || !ip[0])
		return;
	for (int i = 0; i < a->lan_host_count; i++) {
		if (a->lan_hosts[i].valid && strcmp(a->lan_hosts[i].ip, ip) == 0) {
			idx = i;
			break;
		}
	}
	if (idx < 0) {
		if (a->lan_host_count < HOP_LAN_DISCOVERY_MAX)
			idx = a->lan_host_count++;
		else
			idx = 0; /* overwrite oldest slot */
	}
	snprintf(a->lan_hosts[idx].ip, sizeof(a->lan_hosts[idx].ip), "%s", ip);
	snprintf(a->lan_hosts[idx].name, sizeof(a->lan_hosts[idx].name), "%s",
		 (name && name[0]) ? name : "HOP Host");
	a->lan_hosts[idx].joinable = joinable;
	a->lan_hosts[idx].valid = true;
	a->lan_hosts[idx].age = 0.0f;

	/* Auto-fill first discovered host when IP field is empty. */
	if (a->lan_host_count == 1 && a->lan_ip_len == 0) {
		a->lan_host_sel = 0;
		snprintf(a->lan_ip, sizeof(a->lan_ip), "%s", ip);
		a->lan_ip_len = (int)strlen(a->lan_ip);
	}
}

static void app_lan_discovery_poll(struct app *a, float dt)
{
	uint8_t buf[HOP_LAN_MAX_PACKET];

	if (!a)
		return;
	for (int i = 0; i < a->lan_host_count; i++) {
		if (!a->lan_hosts[i].valid)
			continue;
		a->lan_hosts[i].age += dt;
		if (a->lan_hosts[i].age > HOP_LAN_DISCOVERY_TIMEOUT)
			a->lan_hosts[i].valid = false;
	}
	/* Compact. */
	{
		int w = 0;
		for (int i = 0; i < a->lan_host_count; i++) {
			if (a->lan_hosts[i].valid) {
				if (w != i)
					a->lan_hosts[w] = a->lan_hosts[i];
				w++;
			}
		}
		a->lan_host_count = w;
	}
	if (a->lan_host_sel >= a->lan_host_count)
		a->lan_host_sel = a->lan_host_count > 0 ? a->lan_host_count - 1 : 0;

	if (!net_socket_valid(&a->lan_disc_sock))
		return;

	a->lan_disc_timer -= dt;
	if (a->lan_disc_timer <= 0.0f) {
		struct net_addr bcast;
		uint8_t pkt[12];
		memset(pkt, 0, sizeof(pkt));
		pkt[0] = (uint8_t)(HOP_LAN_MAGIC & 0xffu);
		pkt[1] = (uint8_t)((HOP_LAN_MAGIC >> 8) & 0xffu);
		pkt[2] = (uint8_t)((HOP_LAN_MAGIC >> 16) & 0xffu);
		pkt[3] = (uint8_t)((HOP_LAN_MAGIC >> 24) & 0xffu);
		pkt[4] = (uint8_t)(HOP_LAN_VERSION & 0xffu);
		pkt[5] = (uint8_t)((HOP_LAN_VERSION >> 8) & 0xffu);
		pkt[6] = (uint8_t)LAN_MSG_DISCOVER;
		if (net_addr_broadcast(&bcast, HOP_LAN_PORT))
			net_send(&a->lan_disc_sock, &bcast, pkt, sizeof(pkt));
		a->lan_disc_timer = (float)HOP_LAN_DISCOVERY_INTERVAL;
	}

	for (int guard = 0; guard < 32; guard++) {
		struct net_addr from;
		char ip[HOP_LAN_IP_TEXT_MAX];
		char name[32];
		int n;
		bool joinable;

		n = net_recv(&a->lan_disc_sock, &from, buf, sizeof(buf));
		if (n <= 0)
			break;
		if (n < 12)
			continue;
		{
			uint32_t magic = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
				((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
			if (magic != (uint32_t)HOP_LAN_MAGIC)
				continue;
		}
		if (((uint16_t)buf[4] | ((uint16_t)buf[5] << 8)) != (uint16_t)HOP_LAN_VERSION)
			continue;
		if (buf[6] != (uint8_t)LAN_MSG_OFFER)
			continue;
		if (!net_addr_to_string(&from, ip, sizeof(ip)))
			continue;
		joinable = (n >= 12 + 6) ? (buf[12 + 5] != 0) : true;
		memset(name, 0, sizeof(name));
		if (n >= 12 + 24)
			memcpy(name, buf + 12 + 8, 15);
		else
			snprintf(name, sizeof(name), "HOP Host");
		name[15] = '\0';
		if (name[0] == '\0')
			snprintf(name, sizeof(name), "HOP Host");
		app_lan_discovery_push(a, ip, name, joinable);
	}
}

static void app_lan_send_snapshot(struct app *a)
{
	struct lan_snapshot snap;

	lan_snapshot_capture(&snap, a->lan_tick, a->lan.input_ack,
			     &a->krisp, &a->bots[0], &a->projectiles, &a->match);
	snap.explosion_count = 0;
	for (int i = 0; i < EXPLOSION_FX_SLOTS; i++) {
		struct explosion_fx *e = &a->explosions[i];

		if (!e->active)
			continue;
		if (snap.explosion_count >= EXPLOSION_FX_SLOTS)
			break;
		snap.explosions[snap.explosion_count].pos[0] = e->pos[0];
		snap.explosions[snap.explosion_count].pos[1] = e->pos[1];
		snap.explosions[snap.explosion_count].pos[2] = e->pos[2];
		snap.explosions[snap.explosion_count].radius = e->radius;
		snap.explosions[snap.explosion_count].timer = e->timer;
		snap.explosion_count++;
	}
	lan_host_send_snapshot(&a->lan, &snap);
}

static void app_lan_reset_match(struct app *a, int map_id, int local_char,
				int remote_char, int rounds_to_win)
{
	a->map_id = map_id;
	a->player_char = local_char;
	a->bot_char = remote_char;
	a->bot_count = 1;
	a->match.rounds_to_win = rounds_to_win;
	app_load_map(a);
	match_start(&a->match);
	match_reset_round(a);
	if (a->lan.role == LAN_ROLE_CLIENT) {
		/* Host spawns as player 0 and the guest at bot slot 0. Mirror the
		 * authoritative spawn so client prediction starts in sync. */
		actor_spawn_bot(a, &a->krisp, (enum char_kind)local_char, 0);
		a->krisp.ai_level = 0;
		actor_spawn_player(a, &a->bots[0], (enum char_kind)remote_char);
		bot_brain_reset(&a->bots[0].brain, 7, a->bot_ai_level);
		a->prev_grounded = a->krisp.body.grounded;
		a->prev_alive[0] = a->krisp.alive;
		a->prev_hit_flash[0] = a->krisp.hit_flash;
		a->prev_alive[1] = a->bots[0].alive;
		a->prev_hit_flash[1] = a->bots[0].hit_flash;
		a->cam_target[0] = a->krisp.body.pos[0];
		a->cam_target[1] = a->krisp.body.pos[1] + CAM_TARGET_HEIGHT;
		a->cam_target[2] = a->krisp.body.pos[2];
		a->cam_lean = 0.0f;
		a->cam_dist = CAM_DISTANCE;
	}
	a->lan_tick = 1;
	a->lan_last_snapshot_tick = 0;
	a->lan_had_snapshot = false;
	a->lan_snap_timer = 0.0f;
	a->lan_accum = 0.0f;
	a->jump_pending = false;
	glm_vec3_zero(a->lan_corr_pos);
	a->lan_remote_render = false;
}

static void app_lan_host_begin(struct app *a)
{
	if (!a || a->lan.role != LAN_ROLE_HOST || a->lan.phase != LAN_PHASE_LOBBY)
		return;
	app_lan_reset_match(a, a->lan.map_id, a->lan.host_char,
			    a->lan.client_char, a->lan.rounds_to_win);
	lan_host_begin_match(&a->lan);
	a->lan_screen = LAN_SCREEN_LOBBY;
	a->menu_index = 0;
	if (!a->headless)
		window_capture(&a->window, true);
}

static void app_lan_client_begin(struct app *a)
{
	if (!a || a->lan.role != LAN_ROLE_CLIENT)
		return;
	app_lan_reset_match(a, a->lan.map_id, a->lan.client_char,
			    a->lan.host_char, a->lan.rounds_to_win);
	a->lan_screen = LAN_SCREEN_LOBBY;
	a->menu_index = 0;
	if (!a->headless)
		window_capture(&a->window, true);
}

static void app_lan_enter_lobby_screen(struct app *a)
{
	a->match.screen = SCREEN_MENU;
	a->menu_page = MENU_LAN;
	a->lan_screen = LAN_SCREEN_LOBBY;
	a->menu_index = 0;
	a->lan_accum = 0.0f;
	a->jump_pending = false;
	a->lan_remote_render = false;
	glm_vec3_zero(a->lan_corr_pos);
	if (!a->headless)
		window_capture(&a->window, false);
}

static void app_lan_host_enter_lobby(struct app *a)
{
	lan_host_return_to_lobby(&a->lan);
	app_lan_enter_lobby_screen(a);
}

static void app_lan_host_fixed_step(struct app *a, float dt, bool jump_edge)
{
	struct lan_input_cmd gcmd;

	if (a->lan.phase != LAN_PHASE_PLAYING)
		return;
	lan_host_next_input(&a->lan, &gcmd);

	if (a->lan.pending_next_round) {
		if (a->match.screen == SCREEN_ROUND_OVER)
			app_start_round(a);
		a->lan.pending_next_round = false;
		lan_host_ack_action(&a->lan);
	}
	if (a->lan.pending_return_lobby) {
		a->lan.pending_return_lobby = false;
		if (a->match.screen == SCREEN_MATCH_OVER) {
			lan_host_ack_action(&a->lan);
			app_lan_host_enter_lobby(a);
			return;
		}
		lan_host_ack_action(&a->lan);
	}

	if (a->match.screen == SCREEN_PLAYING) {
		struct input gin;
		struct actor *all[2];

		a->lan_tick++;
		lan_cmd_to_input(&gcmd, &gin);
		lan_step_fighter(a, &a->krisp, &a->bots[0], &a->input,
				 a->camera.yaw, a->camera.pitch, jump_edge, dt);
		lan_step_fighter(a, &a->bots[0], &a->krisp, &gin,
				 lan_cmd_yaw(&gcmd), lan_cmd_pitch(&gcmd),
				 (gcmd.pressed & LAN_PRESS_JUMP) != 0, dt);
		all[0] = &a->krisp;
		all[1] = &a->bots[0];
		projectiles_update(&a->projectiles, &a->level, all, 2, dt,
				   on_explosion_cb, a);
		update_explosions(a, dt);
		if (a->match.screen == SCREEN_PLAYING &&
		    (!a->krisp.alive || !a->bots[0].alive)) {
			app_handle_kos(a);
			if (a->match.screen != SCREEN_PLAYING)
				a->lan_snap_timer = 0.0f;
		}
		lan_sfx_update(a);
		a->cam_lean += (((a->krisp.body.pos[1] - a->cam_target[1]) * 0.5f) - a->cam_lean) *
			       (1.0f - expf(-8.0f * dt));
		camera_follow_ex(a, dt, NULL);
		camera_update(&a->camera);
		update_hit_fx(a, dt);
		glm_vec3_add(a->camera.pos, a->cam_shake_offset, a->camera.pos);
		camera_update(&a->camera);
		app_lan_send_snapshot(a);
	} else {
		/* Round/match over: keep the guest fed with authoritative state
		 * while draining its input stream so it stays in sync. */
		a->lan_snap_timer -= dt;
		if (a->lan_snap_timer <= 0.0f) {
			a->lan_tick++;
			app_lan_send_snapshot(a);
			a->lan_snap_timer = 0.1f;
		}
		a->cam_lean += (((a->krisp.body.pos[1] - a->cam_target[1]) * 0.5f) - a->cam_lean) *
				       (1.0f - expf(-8.0f * dt));
		camera_follow_ex(a, dt, NULL);
		camera_update(&a->camera);
		update_hit_fx(a, dt);
		glm_vec3_add(a->camera.pos, a->cam_shake_offset, a->camera.pos);
		camera_update(&a->camera);
	}
}

static void lan_sync_sfx_state(struct app *a)
{
	int proj_count = 0;

	for (int i = 0; i < MAX_PROJECTILES; i++)
		if (a->projectiles.items[i].active)
			proj_count++;
	a->prev_proj_count = proj_count;
	a->prev_grounded = a->krisp.body.grounded;
	a->prev_alive[0] = a->krisp.alive;
	a->prev_hit_flash[0] = a->krisp.hit_flash;
	a->prev_alive[1] = a->bots[0].alive;
	a->prev_hit_flash[1] = a->bots[0].hit_flash;
}

static void app_lan_client_reconcile(struct app *a, const struct lan_snapshot *snap,
				     float dt)
{
	vec3 prev, diff, corr;
	uint32_t ack;
	bool was_playing = a->match.screen == SCREEN_PLAYING;

	glm_vec3_copy(a->krisp.body.pos, prev);
	lan_snapshot_apply(snap, &a->bots[0], &a->krisp, &a->projectiles,
			   &a->match, true);
	for (int i = 0; i < EXPLOSION_FX_SLOTS; i++) {
		if (i < snap->explosion_count) {
			a->explosions[i].active = true;
			a->explosions[i].pos[0] = snap->explosions[i].pos[0];
			a->explosions[i].pos[1] = snap->explosions[i].pos[1];
			a->explosions[i].pos[2] = snap->explosions[i].pos[2];
			a->explosions[i].radius = snap->explosions[i].radius;
			a->explosions[i].timer = snap->explosions[i].timer;
		} else {
			a->explosions[i].active = false;
		}
	}
	if (was_playing && a->match.screen == SCREEN_PLAYING) {
		ack = snap->ack_input;
		if (ack < a->lan.input_seq) {
			uint32_t seq;
			uint32_t start = ack + 1u;

			/* History ring is finite; if host ack is stale/missing, only
			 * replay commands we still have instead of locking movement. */
			if (a->lan.input_seq - start >= (uint32_t)HOP_LAN_INPUT_HISTORY)
				start = a->lan.input_seq - (uint32_t)HOP_LAN_INPUT_HISTORY + 1u;
			for (seq = start; seq <= a->lan.input_seq; seq++) {
				const struct lan_input_cmd *cmd =
					lan_client_pending_cmd(&a->lan, seq);
				struct input in;

				if (!cmd)
					continue;
				lan_cmd_to_input(cmd, &in);
				lan_step_fighter(a, &a->krisp, &a->bots[0], &in,
						 lan_cmd_yaw(cmd),
						 lan_cmd_pitch(cmd),
						 (cmd->pressed & LAN_PRESS_JUMP) != 0,
						 dt);
			}
		}
		if (a->lan.pending_action == LAN_ACTION_NEXT_ROUND)
			lan_client_clear_action(&a->lan);
	}
	/* Avoid spurious SFX from authoritative corrections/replayed state. */
	lan_sync_sfx_state(a);
	/* Smooth visual correction toward the fresh authoritative pose. */
	glm_vec3_sub(prev, a->krisp.body.pos, diff);
	if (glm_vec3_norm(diff) > HOP_LAN_CORRECTION_SNAP) {
		glm_vec3_zero(a->lan_corr_pos);
	} else {
		glm_vec3_add(a->lan_corr_pos, diff, corr);
		glm_vec3_copy(corr, a->lan_corr_pos);
	}
}

static void app_lan_client_fixed_step(struct app *a, float dt, bool jump_edge)
{
	const struct lan_snapshot *snap =
		lan_client_latest_snapshot(&a->lan);
	struct lan_input_cmd cmd;

	/* If we missed START but are already in the play screen, keep nudging. */
	if (a->lan.role == LAN_ROLE_CLIENT && a->lan.phase == LAN_PHASE_LOBBY &&
	    a->match.screen != SCREEN_MENU) {
		lan_client_set_ready(&a->lan, a->lan.client_ready, a->lan.client_char);
	}

	if (snap && (!a->lan_had_snapshot ||
		     snap->tick > a->lan_last_snapshot_tick)) {
		app_lan_client_reconcile(a, snap, dt);
		a->lan_last_snapshot_tick = snap->tick;
		a->lan_had_snapshot = true;
	}
	if (a->match.screen == SCREEN_PLAYING) {
		lan_input_to_cmd(&a->input, a->camera.yaw, a->camera.pitch, 0,
				 jump_edge, &cmd);
	} else {
		/* Keep the command stream flowing with neutral inputs between
		 * rounds so stale presses never replay into the next round. */
		lan_input_to_cmd(NULL, a->camera.yaw, a->camera.pitch, 0,
				 false, &cmd);
	}
	lan_client_submit_input(&a->lan, &cmd);

	if (a->match.screen == SCREEN_PLAYING) {
		struct input in;

		lan_cmd_to_input(&cmd, &in);
		lan_step_fighter(a, &a->krisp, &a->bots[0], &in,
				 a->camera.yaw, a->camera.pitch, jump_edge, dt);
	}
	lan_sfx_update(a);
	{
		float k = expf(-HOP_LAN_CORRECTION_SMOOTH * dt);

		glm_vec3_scale(a->lan_corr_pos, k, a->lan_corr_pos);
		if (glm_vec3_norm2(a->lan_corr_pos) < 1e-8f)
			glm_vec3_zero(a->lan_corr_pos);
	}
	a->cam_lean += (((a->krisp.body.pos[1] - a->cam_target[1]) * 0.5f) - a->cam_lean) *
		       (1.0f - expf(-8.0f * dt));
	camera_follow_ex(a, dt, a->lan_corr_pos);
	camera_update(&a->camera);
	update_hit_fx(a, dt);
	glm_vec3_add(a->camera.pos, a->cam_shake_offset, a->camera.pos);
	camera_update(&a->camera);
}

static void app_lan_process_events(struct app *a)
{
	if (a->lan.event_start) {
		a->lan.event_start = false;
		if (a->lan.role == LAN_ROLE_CLIENT && a->lan.phase == LAN_PHASE_PLAYING)
			app_lan_client_begin(a);
	}
	if (a->lan.event_return_lobby) {
		a->lan.event_return_lobby = false;
		if (a->lan.role == LAN_ROLE_CLIENT)
			app_lan_enter_lobby_screen(a);
	}
	if (a->lan.event_disconnected || a->lan.event_rejected) {
		bool was_in_lan = a->lan.role != LAN_ROLE_NONE ||
				  a->menu_page == MENU_LAN;

		a->lan.event_disconnected = false;
		a->lan.event_rejected = false;
		if (was_in_lan) {
			/* Stop any further traffic from the dead session while keeping
			 * the phase/status so the LAN menu shows the error colour. */
			net_socket_close(&a->lan.sock);
			app_lan_discovery_close(a);
			a->match.screen = SCREEN_MENU;
			a->menu_page = MENU_LAN;
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
			a->lan_accum = 0.0f;
			a->jump_pending = false;
			a->lan_remote_render = false;
			glm_vec3_zero(a->lan_corr_pos);
			if (!a->headless)
				window_capture(&a->window, false);
		}
	}
	if (a->lan.event_connected) {
		a->lan.event_connected = false;
		audio_play(&a->audio, SFX_MENU_SELECT);
	}
}

static void app_lan_menu_update(struct app *a)
{
	bool up = input_pressed(&a->input, KEY_W) ||
		  input_pressed(&a->input, KEY_UP) ||
		  input_pad_pressed(&a->input, PAD_BUTTON_DPAD_UP);
	bool down = input_pressed(&a->input, KEY_S) ||
		    input_pressed(&a->input, KEY_DOWN) ||
		    input_pad_pressed(&a->input, PAD_BUTTON_DPAD_DOWN);
	bool left = input_pressed(&a->input, KEY_A) ||
		    input_pressed(&a->input, KEY_LEFT) ||
		    input_pad_pressed(&a->input, PAD_BUTTON_DPAD_LEFT);
	bool right = input_pressed(&a->input, KEY_D) ||
		     input_pressed(&a->input, KEY_RIGHT) ||
		     input_pad_pressed(&a->input, PAD_BUTTON_DPAD_RIGHT);
	bool confirm = input_pressed(&a->input, KEY_ENTER) ||
		       input_pressed(&a->input, KEY_SPACE) ||
		       input_pad_pressed(&a->input, PAD_BUTTON_A);
	bool back = input_pressed(&a->input, KEY_ESCAPE) ||
		    input_pad_pressed(&a->input, PAD_BUTTON_B);
	int prev = a->menu_index;

	if (a->lan_screen == LAN_SCREEN_MENU) {
		int count = 3;

		input_text_clear(&a->input);
		if (up) a->menu_index = (a->menu_index + count - 1) % count;
		if (down) a->menu_index = (a->menu_index + 1) % count;
		if (a->menu_index != prev)
			audio_play(&a->audio, SFX_MENU_MOVE);
		if (back || (confirm && a->menu_index == 2)) {
			a->menu_page = MENU_HOME;
			a->menu_index = 0;
			audio_play(&a->audio, SFX_MENU_SELECT);
			return;
		}
		if (confirm) {
			if (a->menu_index == 0) {
				if (lan_host_start(&a->lan, HOP_LAN_PORT)) {
					a->lan_screen = LAN_SCREEN_LOBBY;
					a->menu_index = 0;
					audio_play(&a->audio, SFX_MENU_SELECT);
				} else {
					audio_play(&a->audio, SFX_MENU_MOVE);
				}
			} else if (a->menu_index == 1) {
				if (a->lan_ip_len == 0) {
					snprintf(a->lan_ip, sizeof(a->lan_ip), "%s",
						 HOP_LAN_DEFAULT_IP);
					a->lan_ip_len = (int)strlen(a->lan_ip);
				}
				a->lan_screen = LAN_SCREEN_JOIN;
				a->menu_index = 0;
				app_lan_discovery_open(a);
				input_text_clear(&a->input);
				audio_play(&a->audio, SFX_MENU_SELECT);
			}
		}
		return;
	}

	if (a->lan_screen == LAN_SCREEN_JOIN) {
		bool list_up = input_pressed(&a->input, KEY_UP) ||
			       input_pad_pressed(&a->input, PAD_BUTTON_DPAD_UP);
		bool list_down = input_pressed(&a->input, KEY_DOWN) ||
				 input_pad_pressed(&a->input, PAD_BUTTON_DPAD_DOWN);

		/* Auto-select discovered host IP when list moves. */
		if (a->lan_host_count > 0) {
			if (list_up) {
				a->lan_host_sel = (a->lan_host_sel + a->lan_host_count - 1) % a->lan_host_count;
				snprintf(a->lan_ip, sizeof(a->lan_ip), "%s", a->lan_hosts[a->lan_host_sel].ip);
				a->lan_ip_len = (int)strlen(a->lan_ip);
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
			if (list_down) {
				a->lan_host_sel = (a->lan_host_sel + 1) % a->lan_host_count;
				snprintf(a->lan_ip, sizeof(a->lan_ip), "%s", a->lan_hosts[a->lan_host_sel].ip);
				a->lan_ip_len = (int)strlen(a->lan_ip);
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		}
		if (a->input.text_len > 0) {
			for (int i = 0; i < a->input.text_len; i++) {
				char ch = a->input.text[i];

				if (ch < 33 || ch > 126)
					continue;
				if (!((ch >= '0' && ch <= '9') ||
				      (ch >= 'a' && ch <= 'z') ||
				      (ch >= 'A' && ch <= 'Z') ||
				      ch == '.' || ch == '-' || ch == ':' ||
				      ch == '_'))
					continue;
				if (a->lan_ip_len < HOP_LAN_IP_TEXT_MAX - 1) {
					a->lan_ip[a->lan_ip_len++] = ch;
					a->lan_ip[a->lan_ip_len] = '\0';
				}
			}
		}
		input_text_clear(&a->input);
		if (input_pressed(&a->input, KEY_BACKSPACE) ||
		    input_pad_pressed(&a->input, PAD_BUTTON_BACK)) {
			if (a->lan_ip_len > 0) {
				a->lan_ip[--a->lan_ip_len] = '\0';
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		}
		if (back) {
			app_lan_discovery_close(a);
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
			audio_play(&a->audio, SFX_MENU_SELECT);
			return;
		}
		if ((input_pressed(&a->input, KEY_ENTER) ||
		     input_pad_pressed(&a->input, PAD_BUTTON_A)) &&
		    a->lan_ip_len > 0) {
			if (lan_client_start(&a->lan, a->lan_ip, HOP_LAN_PORT)) {
				app_lan_discovery_close(a);
				a->lan_screen = LAN_SCREEN_LOBBY;
				a->menu_index = 0;
				audio_play(&a->audio, SFX_MENU_SELECT);
			} else {
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		}
		return;
	}

	/* Lobby / connecting screen. */
	input_text_clear(&a->input);
	if (a->lan.phase == LAN_PHASE_DISCONNECTED || a->lan.phase == LAN_PHASE_IDLE ||
	    a->lan.role == LAN_ROLE_NONE) {
		if (confirm || back) {
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
		}
		return;
	}
	if (a->lan.phase == LAN_PHASE_HOSTING || a->lan.phase == LAN_PHASE_CONNECTING) {
		a->menu_index = 0;
		if (back || confirm) {
			lan_session_leave(&a->lan);
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
			audio_play(&a->audio, SFX_MENU_SELECT);
		}
		return;
	}
	if (a->lan.phase != LAN_PHASE_LOBBY) {
		if (back) {
			lan_session_leave(&a->lan);
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
		}
		return;
	}

	if (a->lan.role == LAN_ROLE_HOST) {
		int count = 6;

		if (up) a->menu_index = (a->menu_index + count - 1) % count;
		if (down) a->menu_index = (a->menu_index + 1) % count;
		if (a->menu_index != prev)
			audio_play(&a->audio, SFX_MENU_MOVE);
		if (back) {
			lan_session_leave(&a->lan);
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
			audio_play(&a->audio, SFX_MENU_SELECT);
			return;
		}
		if (a->menu_index == 0) {
			if (left || right) {
				a->lan.host_char = (a->lan.host_char +
					(right ? 1 : CHAR_COUNT - 1)) % CHAR_COUNT;
				lan_host_set_lobby(&a->lan, a->lan.map_id,
						   a->lan.rounds_to_win,
						   a->lan.host_char);
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		} else if (a->menu_index == 1) {
			if (left || right) {
				int n = level_map_count();

				a->lan.map_id = (a->lan.map_id +
					(right ? 1 : n - 1)) % n;
				lan_host_set_lobby(&a->lan, a->lan.map_id,
						   a->lan.rounds_to_win,
						   a->lan.host_char);
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		} else if (a->menu_index == 2) {
			if (left || right) {
				int r = a->lan.rounds_to_win + (right ? 1 : -1);

				if (r < 1) r = 9;
				if (r > 9) r = 1;
				lan_host_set_lobby(&a->lan, a->lan.map_id, r,
						   a->lan.host_char);
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		} else if (a->menu_index == 3) {
			if (confirm || left || right) {
				lan_host_set_ready(&a->lan, !a->lan.host_ready,
						   a->lan.host_char);
				audio_play(&a->audio, SFX_MENU_SELECT);
			}
		} else if (a->menu_index == 4) {
			if (confirm && lan_host_can_start(&a->lan)) {
				audio_play(&a->audio, SFX_MENU_SELECT);
				app_lan_host_begin(a);
			}
		} else if (a->menu_index == 5) {
			if (confirm) {
				lan_session_leave(&a->lan);
				a->lan_screen = LAN_SCREEN_MENU;
				a->menu_index = 0;
				audio_play(&a->audio, SFX_MENU_SELECT);
			}
		}
	} else {
		int count = 3;

		if (up) a->menu_index = (a->menu_index + count - 1) % count;
		if (down) a->menu_index = (a->menu_index + 1) % count;
		if (a->menu_index != prev)
			audio_play(&a->audio, SFX_MENU_MOVE);
		if (back) {
			lan_session_leave(&a->lan);
			a->lan_screen = LAN_SCREEN_MENU;
			a->menu_index = 0;
			audio_play(&a->audio, SFX_MENU_SELECT);
			return;
		}
		if (a->menu_index == 0) {
			if (left || right) {
				a->lan.client_char = (a->lan.client_char +
					(right ? 1 : CHAR_COUNT - 1)) % CHAR_COUNT;
				lan_client_set_ready(&a->lan, a->lan.client_ready,
						     a->lan.client_char);
				audio_play(&a->audio, SFX_MENU_MOVE);
			}
		} else if (a->menu_index == 1) {
			if (confirm || left || right) {
				lan_client_set_ready(&a->lan, !a->lan.client_ready,
						     a->lan.client_char);
				audio_play(&a->audio, SFX_MENU_SELECT);
			}
		} else if (a->menu_index == 2) {
			if (confirm) {
				lan_session_leave(&a->lan);
				a->lan_screen = LAN_SCREEN_MENU;
				a->menu_index = 0;
				audio_play(&a->audio, SFX_MENU_SELECT);
			}
		}
	}
}

static int menu_items_count(const struct app *a)
{
	if (a->menu_page == MENU_HOME) return 4;
	if (a->menu_page == MENU_OPTIONS) return 3;
	return 8;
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
	const struct character_def *def = character_get((enum char_kind)char_id);
	const char *name = def->name;
	float nw = debug_text_measure(&a->text, 30.0f * ui, name);
	debug_text_rect(&a->text, x, y, w, h, selected?0.22f:0.12f, selected?0.20f:0.12f, selected?0.14f:0.14f, 0.95f);
	debug_text_add_color(&a->text, x + 14.0f*ui, y + 10.0f*ui, 20.0f*ui, 0.85f,0.85f,0.9f,0.95f, "%s", label);
	debug_text_add_color(&a->text, x + 18.0f*ui, y + 62.0f*ui, 30.0f*ui, 1,0.9f,0.5f,1, "<");
	debug_text_add_color(&a->text, x + w - 34.0f*ui, y + 62.0f*ui, 30.0f*ui, 1,0.9f,0.5f,1, ">");
	debug_text_add_color(&a->text, x + (w-nw)*0.5f, y + 52.0f*ui, 30.0f*ui, def->tint[0], def->tint[1], def->tint[2], 1, "%s", name);
	debug_text_add_color(&a->text, x + 14.0f*ui, y + 96.0f*ui, 16.0f*ui, 0.75f,0.8f,0.85f,0.95f, "%s", def->tagline);
}

static void app_menu_apply(struct app *a)
{
	if (a->menu_page == MENU_HOME) {
		if (a->menu_index == 0) { a->menu_page = MENU_OFFLINE_SETUP; a->menu_index = 0; }
		else if (a->menu_index == 1) { a->menu_page = MENU_LAN; a->lan_screen = LAN_SCREEN_MENU; a->menu_index = 0; }
		else if (a->menu_index == 2) { a->menu_page = MENU_OPTIONS; a->menu_index = 0; }
		else a->quit_requested = true;
		return;
	}
	if (a->menu_page == MENU_OPTIONS) {
		if (a->menu_index == 0) {
			a->crt_effect = !a->crt_effect;
		} else if (a->menu_index == 1) {
			a->crt_curvature += CRT_CURVATURE_STEP;
			if (a->crt_curvature > CRT_CURVATURE_MAX)
				a->crt_curvature = CRT_CURVATURE_MIN;
		} else {
			a->menu_page = MENU_HOME;
			a->menu_index = 0;
		}
		return;
	}
	if (a->menu_index == 0) a->player_char = (a->player_char + 1) % CHAR_COUNT;
	else if (a->menu_index == 1) a->bot_char = (a->bot_char + 1) % CHAR_COUNT;
	else if (a->menu_index == 2) a->map_id = (a->map_id + 1) % level_map_count();
	else if (a->menu_index == 3) { a->bot_count++; if (a->bot_count > MAX_BOTS) a->bot_count = 1; }
	else if (a->menu_index == 4) { a->bot_ai_level++; if (a->bot_ai_level > 5) a->bot_ai_level = 1; }
	else if (a->menu_index == 5) { a->match.rounds_to_win++; if (a->match.rounds_to_win > 9) a->match.rounds_to_win = 1; }
	else if (a->menu_index == 6) {
		match_start_game(a);
		if (!a->headless) window_capture(&a->window, true);
	} else if (a->menu_index == 7) { a->menu_page = MENU_HOME; a->menu_index = 0; }
}

static void app_menu_update(struct app *a)
{
	int count = menu_items_count(a);
	int prev = a->menu_index;

	if (a->menu_page == MENU_LAN) {
		app_lan_menu_update(a);
		return;
	}
	if (input_pressed(&a->input, KEY_ESCAPE) || input_pad_pressed(&a->input, PAD_BUTTON_B)) { a->menu_page = MENU_HOME; a->menu_index = 0; audio_play(&a->audio, SFX_MENU_SELECT); return; }
	if (input_pressed(&a->input, KEY_W) || input_pressed(&a->input, KEY_UP)) a->menu_index = (a->menu_index + count - 1) % count;
	if (input_pressed(&a->input, KEY_S) || input_pressed(&a->input, KEY_DOWN)) a->menu_index = (a->menu_index + 1) % count;
	if (a->menu_index != prev) audio_play(&a->audio, SFX_MENU_MOVE);
	if (a->menu_page == MENU_OPTIONS) {
		bool dec = input_pressed(&a->input, KEY_A) || input_pressed(&a->input, KEY_LEFT);
		bool inc = input_pressed(&a->input, KEY_D) || input_pressed(&a->input, KEY_RIGHT);
		if (a->menu_index == 0 && (dec || inc)) {
			a->crt_effect = !a->crt_effect;
			audio_play(&a->audio, SFX_MENU_SELECT);
		} else if (a->menu_index == 1 && (dec || inc)) {
			if (inc)
				a->crt_curvature += CRT_CURVATURE_STEP;
			else
				a->crt_curvature -= CRT_CURVATURE_STEP;
			if (a->crt_curvature < CRT_CURVATURE_MIN)
				a->crt_curvature = CRT_CURVATURE_MIN;
			if (a->crt_curvature > CRT_CURVATURE_MAX)
				a->crt_curvature = CRT_CURVATURE_MAX;
			audio_play(&a->audio, SFX_MENU_MOVE);
		}
	}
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
			if (input_pressed(&a->input, KEY_A)||input_pressed(&a->input, KEY_LEFT)) a->map_id = (a->map_id + level_map_count() - 1) % level_map_count();
			if (input_pressed(&a->input, KEY_D)||input_pressed(&a->input, KEY_RIGHT)) a->map_id = (a->map_id + 1) % level_map_count();
		}
		if (a->menu_index == 3) {
			if (input_pressed(&a->input, KEY_A)||input_pressed(&a->input, KEY_LEFT)) { a->bot_count--; if (a->bot_count < 1) a->bot_count = MAX_BOTS; }
			if (input_pressed(&a->input, KEY_D)||input_pressed(&a->input, KEY_RIGHT)) { a->bot_count++; if (a->bot_count > MAX_BOTS) a->bot_count = 1; }
		}
		if (a->menu_index == 4) {
			if (input_pressed(&a->input, KEY_A)||input_pressed(&a->input, KEY_LEFT)) { a->bot_ai_level--; if (a->bot_ai_level < 1) a->bot_ai_level = 5; }
			if (input_pressed(&a->input, KEY_D)||input_pressed(&a->input, KEY_RIGHT)) { a->bot_ai_level++; if (a->bot_ai_level > 5) a->bot_ai_level = 1; }
		}
		if (a->menu_index == 5) {
			if (input_pressed(&a->input, KEY_A)||input_pressed(&a->input, KEY_LEFT)) { a->match.rounds_to_win--; if (a->match.rounds_to_win < 1) a->match.rounds_to_win = 9; }
			if (input_pressed(&a->input, KEY_D)||input_pressed(&a->input, KEY_RIGHT)) { a->match.rounds_to_win++; if (a->match.rounds_to_win > 9) a->match.rounds_to_win = 1; }
		}
	}
	if (input_pressed(&a->input, KEY_ENTER) || input_pressed(&a->input, KEY_SPACE)) { audio_play(&a->audio, SFX_MENU_SELECT); app_menu_apply(a); }
}

static void draw_hop_logo(struct app *a, float cx, float logo_y, float logo_scale,
			  float t, bool sparkles);

static void draw_lan_menu(struct app *a, float cx, float ui, float panel_x,
			  float panel_w, float y0, float item_h)
{
	const char *heading = "LAN 1v1";

	(void)item_h;
	float hy = 205.0f * ui;

	debug_text_add_color(&a->text, cx - debug_text_measure(&a->text, 36.0f * ui, heading) * 0.5f,
			     hy, 36.0f * ui, 0.55f, 0.85f, 1.0f, 1.0f, "%s", heading);

	if (a->lan_screen == LAN_SCREEN_MENU) {
		const char *labels[3] = { "Host game", "Join game", "Back" };
		float bw = 420.0f * ui, bx = cx - bw * 0.5f, by = 250.0f * ui;

		for (int i = 0; i < 3; i++) {
			float y = by + (float)i * 56.0f * ui;
			bool sel = (a->menu_index == i);

			debug_text_rect(&a->text, bx, y, bw, 44.0f * ui,
					sel ? 0.22f : 0.12f, sel ? 0.30f : 0.14f,
					sel ? 0.34f : 0.18f, 0.95f);
			debug_text_add_color(&a->text, bx + 24.0f * ui, y + 10.0f * ui,
					     24.0f * ui, 1, 0.95f, 0.7f, 1, "%s", labels[i]);
		}
		if (a->lan.status[0]) {
			float sy = by + 3.0f * 56.0f * ui + 22.0f * ui;
			bool err = a->lan.phase == LAN_PHASE_DISCONNECTED;

			debug_text_add_color(&a->text, cx -
					     debug_text_measure(&a->text, 20.0f * ui, a->lan.status) * 0.5f,
					     sy, 20.0f * ui,
					     err ? 1.0f : 0.78f,
					     err ? 0.55f : 0.86f,
					     err ? 0.35f : 0.95f, 0.95f,
					     "%s", a->lan.status);
		}
		{
			char ip[64];
			char buf[128];
			float sy = 474.0f * ui;

			net_local_ipv4(ip, sizeof(ip));
			snprintf(buf, sizeof(buf), "Local IP: %s   UDP port: %d", ip, HOP_LAN_PORT);
			debug_text_add_color(&a->text, cx -
					     debug_text_measure(&a->text, 18.0f * ui, buf) * 0.5f,
					     sy, 18.0f * ui, 0.72f, 0.80f, 0.88f, 0.9f, "%s", buf);
			debug_text_add_color(&a->text, cx -
					     debug_text_measure(&a->text, 16.0f * ui,
								"Strict 1v1 - one host, one joiner. No bots.") * 0.5f,
					     sy + 26.0f * ui, 16.0f * ui, 0.62f, 0.68f, 0.76f, 0.9f,
					     "Strict 1v1 - one host, one joiner. No bots.");
		}
		debug_text_add_color(&a->text, cx - debug_text_measure(&a->text, 16.0f * ui,
					"W/S move  Enter select  Esc back") * 0.5f,
				     544.0f * ui, 16.0f * ui,
				     0.70f, 0.76f, 0.82f, 0.9f,
				     "W/S move  Enter select  Esc back");
		return;
	}

	if (a->lan_screen == LAN_SCREEN_JOIN) {
		const char *label = "Host IP address";
		float fy = 286.0f * ui;
		char shown[HOP_LAN_IP_TEXT_MAX + 2];
		float tw;

		debug_text_add_color(&a->text, panel_x + 20.0f * ui, 245.0f * ui,
				     22.0f * ui, 0.85f, 0.90f, 0.96f, 0.95f, "%s", label);
		debug_text_rect(&a->text, panel_x, fy, panel_w, 58.0f * ui,
				0.06f, 0.08f, 0.12f, 0.95f);
		debug_text_rect(&a->text, panel_x, fy, panel_w, 2.0f * ui,
				0.35f, 0.65f, 0.85f, 0.9f);
		snprintf(shown, sizeof(shown), "%s", a->lan_ip_len > 0 ? a->lan_ip : "");
		tw = debug_text_measure(&a->text, 30.0f * ui, shown);
		debug_text_add_color(&a->text, panel_x + 18.0f * ui, fy + 12.0f * ui,
				     30.0f * ui, 1.0f, 0.96f, 0.78f, 1.0f, "%s", shown);
		if (fmodf(a->menu_time, 1.0f) < 0.55f) {
			debug_text_rect(&a->text, panel_x + 20.0f * ui + tw,
					fy + 12.0f * ui, 3.0f * ui, 34.0f * ui,
					1.0f, 0.96f, 0.78f, 0.95f);
		}
		debug_text_add_color(&a->text, panel_x + 20.0f * ui, fy + 74.0f * ui,
				     18.0f * ui, 0.78f, 0.84f, 0.90f, 0.95f,
				     "Type IP or pick a discovered host. Enter connects  Backspace deletes",
				     HOP_LAN_PORT);
		/* Discovered hosts */
		{
			float ly = fy + 112.0f * ui;
			debug_text_add_color(&a->text, panel_x + 20.0f * ui, ly,
					     18.0f * ui, 0.62f, 0.88f, 1.0f, 0.95f,
					     "Discovered hosts (auto-scan):");
			if (a->lan_host_count == 0) {
				debug_text_add_color(&a->text, panel_x + 28.0f * ui, ly + 28.0f * ui,
						     17.0f * ui, 0.72f, 0.76f, 0.82f, 0.85f,
						     "Searching on LAN... (you can still type an IP)");
			}
			for (int i = 0; i < a->lan_host_count && i < HOP_LAN_DISCOVERY_MAX; i++) {
				const struct lan_host_entry *he = &a->lan_hosts[i];
				char line[160];
				float y = ly + 28.0f * ui + (float)i * 30.0f * ui;
				bool sel = (i == a->lan_host_sel);

				if (!he->valid)
					continue;
				snprintf(line, sizeof(line), "%s  %s  [%s]",
					 sel ? ">" : " ", he->ip, he->joinable ? "open" : "busy");
				debug_text_rect(&a->text, panel_x + 14.0f * ui, y - 4.0f * ui,
						panel_w - 28.0f * ui, 26.0f * ui,
						sel ? 0.18f : 0.10f, sel ? 0.24f : 0.12f,
						sel ? 0.28f : 0.15f, sel ? 0.9f : 0.55f);
				debug_text_add_color(&a->text, panel_x + 24.0f * ui, y,
						     18.0f * ui,
						     sel ? 1.0f : 0.82f,
						     sel ? 0.95f : 0.86f,
						     sel ? 0.72f : 0.90f, 0.95f,
						     "%s", line);
			}
		}
		debug_text_add_color(&a->text, panel_x + 20.0f * ui, fy + 250.0f * ui,
				     16.0f * ui, 0.68f, 0.74f, 0.82f, 0.9f,
				     "Up/Down picks discovered host   Enter connects   Esc back");
		if (a->lan.status[0]) {
			debug_text_add_color(&a->text, panel_x + 20.0f * ui, fy + 276.0f * ui,
					     19.0f * ui, 1.0f, 0.62f, 0.42f, 0.95f,
					     "%s", a->lan.status);
		}
		return;
	}

	/* Lobby / connecting screen. */
	{
		bool host = a->lan.role == LAN_ROLE_HOST;
		float ry = 306.0f * ui;
		float rstep = 40.0f * ui;
		char line[160];

		snprintf(line, sizeof(line), "Role: %s   Ping: %.0f ms",
			 host ? "HOST" : "CLIENT", a->lan.ping_ms);
		debug_text_add_color(&a->text, panel_x + 12.0f * ui, 254.0f * ui,
				     19.0f * ui, 0.78f, 0.88f, 0.96f, 0.95f, "%s", line);
		if (a->lan.status[0]) {
			bool warn = a->lan.phase == LAN_PHASE_DISCONNECTED ||
				    a->lan.phase == LAN_PHASE_HOSTING ||
				    a->lan.phase == LAN_PHASE_CONNECTING;

			debug_text_add_color(&a->text, panel_x + 12.0f * ui,
					     274.0f * ui, 18.0f * ui,
					     warn ? 0.95f : 0.68f,
					     warn ? 0.78f : 0.90f,
					     warn ? 0.40f : 0.92f, 0.95f,
					     "%s", a->lan.status);
		}
		if (a->lan.phase == LAN_PHASE_HOSTING || a->lan.phase == LAN_PHASE_CONNECTING) {
			const char *hint = a->lan.phase == LAN_PHASE_HOSTING ?
				"Waiting for a challenger on this machine's LAN IP..." :
				"Contacting host...";
			char ip[64];

			debug_text_rect(&a->text, panel_x, 310.0f * ui, panel_w, 96.0f * ui,
					0.10f, 0.12f, 0.16f, 0.92f);
			debug_text_add_color(&a->text, panel_x + 22.0f * ui, 326.0f * ui,
					     22.0f * ui, 0.95f, 0.92f, 0.82f, 0.98f, "%s", hint);
			if (a->lan.phase == LAN_PHASE_HOSTING) {
				net_local_ipv4(ip, sizeof(ip));
				snprintf(line, sizeof(line), "Share this address: %s:%d",
					 ip, HOP_LAN_PORT);
				debug_text_add_color(&a->text, panel_x + 22.0f * ui, 360.0f * ui,
						     22.0f * ui, 0.62f, 0.90f, 1.0f, 1.0f, "%s", line);
			}
			debug_text_add_color(&a->text, panel_x + 22.0f * ui,
					     430.0f * ui, 19.0f * ui,
					     0.86f, 0.88f, 0.92f, 0.95f,
					     "Press Enter or Esc to cancel");
			return;
		}
		if (a->lan.phase == LAN_PHASE_DISCONNECTED || a->lan.phase == LAN_PHASE_IDLE) {
			debug_text_add_color(&a->text, panel_x + 22.0f * ui,
					     330.0f * ui, 20.0f * ui,
					     0.95f, 0.72f, 0.45f, 0.95f,
					     "Press Enter or Esc to return to LAN menu");
			return;
		}

		if (host) {
			const char *labels[6] = {
				"Your fighter", "Map", "Rounds to win",
				"Ready", "Start match", "Leave lobby"
			};
			char vals[6][96];

			snprintf(vals[0], sizeof(vals[0]), "%s", character_name((enum char_kind)a->lan.host_char));
			snprintf(vals[1], sizeof(vals[1]), "%s", level_map_name(a->lan.map_id));
			snprintf(vals[2], sizeof(vals[2]), "%d", a->lan.rounds_to_win);
			snprintf(vals[3], sizeof(vals[3]), "%s  (Guest: %s)",
				 a->lan.host_ready ? "READY" : "NOT READY",
				 a->lan.client_ready ? "READY" : "NOT READY");
			snprintf(vals[4], sizeof(vals[4]), "%s",
				 lan_host_can_start(&a->lan) ? "ENTER TO START" : "Waiting for both ready");
			snprintf(vals[5], sizeof(vals[5]), "%s", "Enter or Esc leaves");
			for (int i = 0; i < 6; i++) {
				float y = ry + (float)i * rstep;
				bool sel = (a->menu_index == i);

				debug_text_rect(&a->text, panel_x, y, panel_w, 36.0f * ui,
						sel ? 0.20f : 0.11f,
						sel ? 0.28f : 0.13f,
						sel ? 0.34f : 0.17f, 0.95f);
				debug_text_add_color(&a->text, panel_x + 18.0f * ui, y + 7.0f * ui,
						     21.0f * ui, 0.90f, 0.92f, 0.96f, 0.95f,
						     "%s", labels[i]);
				if (vals[i][0]) {
					float vw = debug_text_measure(&a->text, 21.0f * ui, vals[i]);

					debug_text_add_color(&a->text, panel_x + panel_w - 18.0f * ui - vw,
							     y + 7.0f * ui, 21.0f * ui,
							     (i == 3 && a->lan.host_ready) ? 0.55f : 0.95f,
							     (i == 3 && a->lan.host_ready) ? 0.95f : 0.88f,
							     (i == 3 && a->lan.host_ready) ? 0.62f : 0.65f,
							     1.0f, "%s", vals[i]);
				}
			}
			{
				char info[128];

				snprintf(info, sizeof(info), "Guest is playing: %s",
					 character_name((enum char_kind)a->lan.client_char));
				debug_text_add_color(&a->text, panel_x + 18.0f * ui,
						     ry + 6.0f * rstep + 8.0f * ui,
						     18.0f * ui, 0.70f, 0.80f, 0.90f, 0.9f,
						     "%s", info);
			}
		} else {
			const char *labels[3];
			char vals[3][96];

			labels[0] = "Your fighter";
			snprintf(vals[0], sizeof(vals[0]), "%s",
				 character_name((enum char_kind)a->lan.client_char));
			labels[1] = "Ready";
			snprintf(vals[1], sizeof(vals[1]), "%s  (Host: %s)",
				 a->lan.client_ready ? "READY" : "NOT READY",
				 a->lan.host_ready ? "READY" : "NOT READY");
			labels[2] = "Leave lobby";
			snprintf(vals[2], sizeof(vals[2]), "%s",
				 a->lan.pending_action == LAN_ACTION_RETURN_LOBBY ? "Leaving..." : "");
			for (int i = 0; i < 3; i++) {
				float y = ry + (float)i * rstep;
				bool sel = (a->menu_index == i);

				debug_text_rect(&a->text, panel_x, y, panel_w, 36.0f * ui,
						sel ? 0.20f : 0.11f,
						sel ? 0.28f : 0.13f,
						sel ? 0.34f : 0.17f, 0.95f);
				debug_text_add_color(&a->text, panel_x + 18.0f * ui, y + 7.0f * ui,
						     21.0f * ui, 0.90f, 0.92f, 0.96f, 0.95f,
						     "%s", labels[i]);
				if (vals[i][0]) {
					float vw = debug_text_measure(&a->text, 21.0f * ui, vals[i]);

					debug_text_add_color(&a->text, panel_x + panel_w - 18.0f * ui - vw,
							     y + 7.0f * ui, 21.0f * ui,
							     i == 1 && a->lan.client_ready ? 0.55f : 0.95f,
							     i == 1 && a->lan.client_ready ? 0.95f : 0.88f,
							     i == 1 && a->lan.client_ready ? 0.62f : 0.65f,
							     1.0f, "%s", vals[i]);
				}
			}
			snprintf(line, sizeof(line), "Host settings: %s - %d rounds",
				 level_map_name(a->lan.map_id), a->lan.rounds_to_win);
			debug_text_add_color(&a->text, panel_x + 18.0f * ui,
					     ry + 3.0f * rstep + 8.0f * ui, 18.0f * ui,
					     0.72f, 0.80f, 0.88f, 0.9f, "%s", line);
		}
		debug_text_add_color(&a->text, panel_x + 14.0f * ui,
				     592.0f * ui, 16.0f * ui,
				     0.70f, 0.76f, 0.82f, 0.9f,
				     "W/S select  A/D or Left/Right adjust  Enter toggle/confirm  Esc leave");
		(void)y0;
	}
}

static void draw_menu(struct app *a)
{
	float cx = (float)a->renderer.width * 0.5f;
	float ui = UI_SCALE;
	float panel_x,panel_w,y0,item_h;
	const char *subtitle = "Melee-inspired 3D platform fighter";
	float logo_anim, logo_dy;
	app_menu_layout(a, &panel_x, &panel_w, &y0, &item_h);
	intro_logo_motion(a->menu_time, &logo_anim, &logo_dy);
	draw_hop_logo(a, cx, 44.0f * ui + logo_dy * 0.55f * ui,
		      100.0f * ui * logo_anim, a->menu_time, true);
	debug_text_add_color(&a->text, cx - debug_text_measure(&a->text,24.0f*ui,subtitle)*0.5f,
			     175.0f*ui, 24.0f*ui, 0.85f,0.88f,0.92f,0.95f, "%s", subtitle);
	if (a->menu_page == MENU_LAN) {
		draw_lan_menu(a, cx, ui, panel_x, panel_w, y0, item_h);
		return;
	}
	if (a->menu_page == MENU_HOME) {
		const char *labels[4] = { "Play with bots", "LAN 1v1", "Options", "Leave" };
		float bw=420.0f*ui, bx=cx-bw*0.5f, by=300.0f*ui;
		for (int i = 0; i < 4; i++) {
			float y = by + (float)i * 56.0f*ui;
			bool sel = (a->menu_index == i);
			debug_text_rect(&a->text, bx, y, bw, 44.0f*ui, sel?0.28f:0.14f, sel?0.24f:0.12f, sel?0.12f:0.16f, 0.95f);
			debug_text_add_color(&a->text, bx+24.0f*ui, y+10.0f*ui, 24.0f*ui, 1,0.95f,0.7f,1, "%s", labels[i]);
		}
		return;
	}
	if (a->menu_page == MENU_OPTIONS) {
		float oy = 290.0f*ui;
		float row_step = 66.0f*ui;
		const char *heading = "OPTIONS";
		debug_text_add_color(&a->text, cx - debug_text_measure(&a->text, 36.0f*ui, heading)*0.5f,
				     205.0f*ui, 36.0f*ui, 0.95f, 0.85f, 0.25f, 1.0f, "%s", heading);
		for (int i = 0; i < 3; i++) {
			float y = oy + (float)i * row_step;
			bool sel = (a->menu_index == i);
			debug_text_rect(&a->text, panel_x, y, panel_w, 56.0f*ui,
					sel?0.28f:0.14f, sel?0.24f:0.12f, sel?0.12f:0.16f, 0.95f);
			if (i == 0) {
				const char *val = a->crt_effect ? "ON" : "OFF";
				float vw = debug_text_measure(&a->text, 24.0f*ui, val);
				debug_text_add_color(&a->text, panel_x+24.0f*ui, y+14.0f*ui, 24.0f*ui,
						     1, 0.95f, 0.7f, 1, "Old monitor effect");
				debug_text_add_color(&a->text, panel_x+panel_w-24.0f*ui-vw, y+14.0f*ui, 24.0f*ui,
						     a->crt_effect?0.55f:0.75f,
						     a->crt_effect?0.95f:0.75f,
						     a->crt_effect?0.65f:0.75f, 1, "%s", val);
			} else if (i == 1) {
				float span = CRT_CURVATURE_MAX - CRT_CURVATURE_MIN;
				float t = span > 0.0001f ? (a->crt_curvature - CRT_CURVATURE_MIN) / span : 0.0f;
				char pct[16];
				float bar_x = panel_x + 24.0f*ui;
				float bar_w = panel_w - 48.0f*ui;
				float bar_y = y + 34.0f*ui;
				float bar_h = 10.0f*ui;
				if (t < 0.0f) t = 0.0f;
				if (t > 1.0f) t = 1.0f;
				snprintf(pct, sizeof(pct), "%.0f%%", t * 100.0f);
				debug_text_add_color(&a->text, panel_x+24.0f*ui, y+6.0f*ui, 21.0f*ui,
						     1, 0.95f, 0.7f, 1, "Screen curvature");
				{
					float vw = debug_text_measure(&a->text, 21.0f*ui, pct);
					debug_text_add_color(&a->text, panel_x+panel_w-24.0f*ui-vw, y+6.0f*ui, 21.0f*ui,
							     0.85f, 0.92f, 1.0f, 1, "%s", pct);
				}
				debug_text_rect(&a->text, bar_x, bar_y, bar_w, bar_h, 0.10f, 0.11f, 0.14f, 0.95f);
				debug_text_rect(&a->text, bar_x, bar_y, bar_w * t, bar_h,
						sel?0.95f:0.55f, sel?0.78f:0.68f, sel?0.25f:0.90f, 0.98f);
				debug_text_rect(&a->text, bar_x + bar_w * t - 3.0f*ui, bar_y - 3.0f*ui,
						6.0f*ui, bar_h + 6.0f*ui, 1.0f, 0.96f, 0.82f, 1.0f);
			} else {
				debug_text_add_color(&a->text, panel_x+24.0f*ui, y+14.0f*ui, 24.0f*ui,
						     1, 0.95f, 0.7f, 1, "Back");
			}
		}
		debug_text_add_color(&a->text, panel_x+14.0f*ui, oy+row_step*3.0f + 6.0f*ui, 17.0f*ui,
				     0.78f, 0.82f, 0.86f, 0.95f,
				     "Scanlines, curved tube, vignette, phosphor tint and analog grain.");
		debug_text_add_color(&a->text, panel_x+14.0f*ui, oy+row_step*3.0f + 30.0f*ui, 16.0f*ui,
				     0.70f, 0.74f, 0.78f, 0.9f,
				     "Left/Right adjusts  Enter toggles/advances  Esc/B goes back");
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
	}
}
static void draw_space_background(const struct app *a)
{
	int i;

	for (i = 0; i < 320; i++) {
		float fi = (float)i;
		float x = sinf(fi * 12.9898f) * 85.0f;
		float y = -2.0f + fabsf(sinf(fi * 78.233f + 0.5f)) * 55.0f;
		float z = cosf(fi * 37.719f) * 85.0f;
		float ssz = 0.03f + 0.03f * (float)(i % 4);
		float tw = 0.55f + 0.45f * (0.5f + 0.5f * sinf(a->menu_time * (0.6f + 0.10f * (float)(i % 7)) + fi * 0.9f));
		vec3 pos = { x, y, z };
		vec3 half = { ssz, ssz, ssz };
		vec3 tint = { 0.82f * tw, 0.90f * tw, 1.0f * tw };

		if (fabsf(x) < 14.0f && fabsf(z) < 14.0f && y < 20.0f)
			continue;
		if ((i % 17) == 0) { tint[0] = 1.0f * tw; tint[1] = 0.86f * tw; tint[2] = 0.55f * tw; }
		else if ((i % 19) == 0) { tint[0] = 0.72f * tw; tint[1] = 0.82f * tw; tint[2] = 1.0f * tw; }
		else if ((i % 23) == 0) { tint[0] = 1.0f * tw; tint[1] = 0.72f * tw; tint[2] = 0.78f * tw; }
		if ((i % 29) == 0) { half[0] *= 1.8f; half[1] *= 1.8f; half[2] *= 1.8f; }
		renderer_box(&a->renderer, pos, half, tint);
	}
	/* distant star clusters */
	for (i = 0; i < 40; i++) {
		float fi = (float)i;
		float cx = sinf(fi * 4.1f) * 55.0f;
		float cy = 18.0f + cosf(fi * 2.7f) * 18.0f;
		float cz = cosf(fi * 4.1f) * 55.0f;
		float jx = sinf(fi * 33.1f) * 2.2f;
		float jy = cosf(fi * 21.7f) * 1.4f;
		float jz = sinf(fi * 19.3f) * 2.2f;
		vec3 pos = { cx + jx, cy + jy, cz + jz };
		vec3 half = { 0.04f, 0.04f, 0.04f };
		vec3 tint = { 0.95f, 0.95f, 1.0f };
		if (fabsf(pos[0]) < 14.0f && fabsf(pos[2]) < 14.0f && pos[1] < 20.0f)
			continue;
		renderer_box(&a->renderer, pos, half, tint);
	}
	{
		vec3 p = { -30.0f, 20.0f, -52.0f }; vec3 h = { 2.8f, 2.8f, 2.8f }; vec3 t = { 0.34f, 0.20f, 0.56f };
		renderer_box(&a->renderer, p, h, t);
	}
	{
		vec3 p = { 38.0f, 26.0f, -44.0f }; vec3 h = { 1.4f, 1.4f, 1.4f }; vec3 t = { 0.20f, 0.46f, 0.78f };
		renderer_box(&a->renderer, p, h, t);
	}
	{
		vec3 p = { 6.0f, 34.0f, -58.0f }; vec3 h = { 0.9f, 0.9f, 0.9f }; vec3 t = { 0.75f, 0.35f, 0.45f };
		renderer_box(&a->renderer, p, h, t);
	}
}

static void app_draw_level(const struct app *a)
{
	vec3 tint;
	for (int i = 0; i < a->level.count; i++) {
		const struct box *b = &a->level.boxes[i];
		vec3 center, half;
		center[0] = (b->min[0] + b->max[0]) * 0.5f;
		center[1] = (b->min[1] + b->max[1]) * 0.5f;
		center[2] = (b->min[2] + b->max[2]) * 0.5f;
		half[0] = (b->max[0] - b->min[0]) * 0.5f;
		half[1] = (b->max[1] - b->min[1]) * 0.5f;
		half[2] = (b->max[2] - b->min[2]) * 0.5f;
		{
			/* Battlefield Space palette */
			if (b->min[1] >= 1.8f) {
				tint[0] = 0.72f; tint[1] = 0.78f; tint[2] = 0.92f;
			} else if (b->min[1] >= 0.5f) {
				tint[0] = 0.56f; tint[1] = 0.64f; tint[2] = 0.84f;
			} else if (b->max[1] >= -0.05f && b->min[1] <= 0.05f) {
				tint[0] = 0.36f; tint[1] = 0.45f; tint[2] = 0.64f;
			} else if (b->max[1] > -1.0f) {
				tint[0] = 0.24f; tint[1] = 0.30f; tint[2] = 0.48f;
			} else {
				tint[0] = 0.16f; tint[1] = 0.20f; tint[2] = 0.36f;
			}
			/* subtle neon edge tint by index */
			tint[0] += 0.01f * (float)(i % 2);
			tint[2] += 0.02f * (float)((i / 2) % 2);
		}
		renderer_box(&a->renderer, center, half, tint);
	}
}

static void draw_actor_model(struct app *a, const struct actor *ac, vec3 tint)
{
	if (a->player_model_loaded) {
		vec3 mpos;
		int anim = a->player_anim_idle;
		float anim_time = ac->anim_time;
		float facing = ac->facing;
		float speed = sqrtf(ac->body.vel[0] * ac->body.vel[0] + ac->body.vel[2] * ac->body.vel[2]);
		float scale = a->player_model_scale * character_get(ac->kind)->scale;

		if (ac->combat.grab_throw_anim > 0.0f) {
			float dur;
			anim = a->player_anim_grab_throw;
			anim_time = GRAB_THROW_ANIM_TIME - ac->combat.grab_throw_anim;
			dur = model_anim_duration(&a->player_model, anim);
			if (dur > 0.02f) {
				float max_t = dur - 0.02f;
				if (anim_time > max_t) anim_time = max_t;
				if (anim_time < 0.0f) anim_time = 0.0f;
			}
		} else if (ac->combat.grab_startup > 0.0f) {
			float dur;
			anim = a->player_anim_grab_startup;
			anim_time = GRAB_STARTUP - ac->combat.grab_startup;
			dur = model_anim_duration(&a->player_model, anim);
			if (dur > 0.02f) {
				float max_t = dur - 0.02f;
				if (anim_time > max_t) anim_time = max_t;
				if (anim_time < 0.0f) anim_time = 0.0f;
			}
		} else if (ac->combat.grab_hold > 0.0f || ac->grab_target) {
			float dur;
			anim = a->player_anim_grab_hold;
			anim_time = GRAB_HOLD_TIME - ac->combat.grab_hold;
			dur = model_anim_duration(&a->player_model, anim);
			if (dur > 0.02f) {
				float max_t = dur - 0.02f;
				if (anim_time > max_t) anim_time = max_t;
				if (anim_time < 0.0f) anim_time = 0.0f;
			}
		} else if (ac->combat.grab_recovery > 0.0f) {
			float dur;
			anim = a->player_anim_grab_startup;
			anim_time = ac->anim_time;
			dur = model_anim_duration(&a->player_model, anim);
			if (dur > 0.02f) {
				float max_t = dur - 0.02f;
				if (anim_time > max_t) anim_time = max_t;
				if (anim_time < 0.0f) anim_time = 0.0f;
			}
		} else if (ac->moves.anim_timer > 0.0f && ac->moves.move) {
			float dur;
			int step = ac->moves.chain_index;
			if (step < 0) step = 0;
			anim = (step == 0) ? a->player_anim_punch1 : (step == 1 ? a->player_anim_punch2 : a->player_anim_punch3);
			anim_time = ac->moves.elapsed;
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
		if (a->lan_remote_render && ac == &a->bots[0]) {
			glm_vec3_copy(a->lan_remote_pos, mpos);
			facing = a->lan_remote_facing;
		} else {
			glm_vec3_copy((float *)ac->body.pos, mpos);
			if (ac == &a->krisp && a->lan.role == LAN_ROLE_CLIENT &&
			    a->lan.phase == LAN_PHASE_PLAYING)
				glm_vec3_add(mpos, a->lan_corr_pos, mpos);
		}
		mpos[1] += PLAYER_MODEL_Y_OFFSET;
		model_draw_animated(&a->renderer, &a->player_model, mpos,
				    facing + PLAYER_MODEL_YAW_OFFSET, scale,
				    anim, anim_time, tint);
	} else {
		vec3 center;
		vec3 half = { ac->body.radius, ac->body.height * 0.5f, ac->body.radius };

		if (a->lan_remote_render && ac == &a->bots[0]) {
			center[0] = a->lan_remote_pos[0];
			center[1] = a->lan_remote_pos[1] + ac->body.height * 0.5f;
			center[2] = a->lan_remote_pos[2];
		} else {
			center[0] = ac->body.pos[0];
			center[1] = ac->body.pos[1] + ac->body.height * 0.5f;
			center[2] = ac->body.pos[2];
			if (ac == &a->krisp && a->lan.role == LAN_ROLE_CLIENT &&
			    a->lan.phase == LAN_PHASE_PLAYING)
				glm_vec3_add(center, a->lan_corr_pos, center);
		}
		renderer_box(&a->renderer, center, half, tint);
	}
}

static void draw_actor(struct app *a, const struct actor *ac)
{
	vec3 tint;
	if (!ac->alive) return;
	if (ac->combat.respawn_invuln > 0.0f &&
	    fmodf(ac->combat.respawn_invuln, HOP_RESPAWN_FLASH_PERIOD * 2.0f) > HOP_RESPAWN_FLASH_PERIOD)
		return;
	glm_vec3_copy((float *)ac->tint, tint);
	if (ac->hit_flash > 0.0f) { tint[0]=1.0f; tint[1]=0.25f; tint[2]=0.25f; }
	draw_actor_model(a, ac, tint);
}

static void draw_combat_fx(struct app *a, const struct camera *cam)
{
	int i;
	for (i = -1; i < a->bot_count; i++) {
		const struct actor *ac = (i < 0) ? &a->krisp : &a->bots[i];
		vec3 center;
		if (!ac->alive) continue;
		if (!ac->combat.shielding && ac->combat.tech_intangible <= 0.0f && ac->combat.l_cancel_flash_timer <= 0.0f && ac->combat.dodge_intangible <= 0.0f)
			continue;
		renderer_fx_begin(&a->renderer, cam);
		center[0] = ac->body.pos[0]; center[1] = ac->body.pos[1] + ac->body.height * 0.5f; center[2] = ac->body.pos[2];
		if (ac->combat.shielding) {
			float ratio = combat_shield_ratio(&ac->combat);
			float size = SHIELD_SIZE_MIN + (1.0f - SHIELD_SIZE_MIN) * ratio;
			float r = (ac->body.radius + 0.28f) * size;
			vec3 half = { r, ac->body.height * (0.55f * size), r };
			vec4 col = { 0.85f, 0.95f, 1.0f, 0.28f };
			if (ac->combat.shield_flash > 0.0f) { col[0]=1.0f; col[1]=0.92f; col[2]=0.55f; col[3]=0.62f; }
			else if (ratio < 0.35f) { col[0]=1.0f; col[1]=0.45f; col[2]=0.35f; col[3]=0.34f; }
			renderer_fx_box(&a->renderer, center, half, col);
		} else {
			vec3 half = { ac->body.radius * 1.15f, ac->body.height * 0.55f, ac->body.radius * 1.15f };
			vec4 col = { 1.0f, 1.0f, 1.0f, 0.26f };
			if (ac->combat.l_cancel_flash_timer > 0.0f) { col[0]=0.45f; col[1]=1.0f; col[2]=0.6f; col[3]=0.42f; }
			renderer_fx_box(&a->renderer, center, half, col);
		}
		renderer_fx_end(&a->renderer);
	}
}

static void draw_projectiles(struct app *a, const struct camera *cam)
{
	int i;
	renderer_fx_begin(&a->renderer, cam);
	for (i = 0; i < MAX_PROJECTILES; i++) {
		const struct projectile *p = &a->projectiles.items[i];
		vec4 core, glow;
		if (!p->active) continue;
		if (p->kind == PROJECTILE_ORB) {
			core[0]=0.35f; core[1]=0.9f; core[2]=1.0f; core[3]=0.9f;
			glow[0]=0.2f; glow[1]=0.55f; glow[2]=0.9f; glow[3]=0.35f;
		} else {
			core[0]=1.0f; core[1]=0.55f; core[2]=0.9f; core[3]=0.9f;
			glow[0]=0.8f; glow[1]=0.25f; glow[2]=0.65f; glow[3]=0.35f;
		}
		renderer_fx_box(&a->renderer, (float *)p->pos, (vec3){p->radius*1.2f,p->radius*1.2f,p->radius*1.2f}, glow);
		renderer_fx_box(&a->renderer, (float *)p->pos, (vec3){p->radius*0.5f,p->radius*0.5f,p->radius*0.5f}, core);
	}
	for (i = 0; i < EXPLOSION_FX_SLOTS; i++) {
		struct explosion_fx *e = &a->explosions[i];
		float k, r;
		vec4 c = {1.0f, 0.75f, 0.35f, 0.28f};
		if (!e->active) continue;
		k = 1.0f - (e->timer / EXPLOSION_FX_TIME);
		if (k < 0.0f) k = 0.0f;
		r = e->radius * (0.35f + 0.65f * k);
		c[3] *= (1.0f - k);
		renderer_fx_box(&a->renderer, e->pos, (vec3){r,r*0.35f,r}, c);
	}
	for (i = 0; i < 2; i++) {
		struct explosion_fx *e = &a->respawn_fx[i];
		float k, r;
		vec4 c = {0.35f, 0.95f, 1.0f, 0.35f};
		vec3 half;
		if (!e->active) continue;
		k = 1.0f - (e->timer / HOP_RESPAWN_FX_TIME);
		if (k < 0.0f) k = 0.0f;
		r = e->radius * (0.25f + 0.95f * k);
		c[3] *= (1.0f - k);
		half[0] = r; half[1] = 0.05f + r * 0.15f; half[2] = r;
		renderer_fx_box(&a->renderer, e->pos, half, c);
		half[0] = r * 0.35f; half[1] = r * 0.9f; half[2] = r * 0.35f;
		c[3] *= 0.8f;
		renderer_fx_box(&a->renderer, e->pos, half, c);
	}
	renderer_fx_end(&a->renderer);
}
static void draw_world_cam(struct app *a, const struct camera *cam)
{
	renderer_begin(&a->renderer, cam);
	draw_space_background(a);
	app_draw_level(a);

	/* Shadow */
	{
		float best_y = -1000.0f; bool found = false;
		for (int i = 0; i < a->level.count; i++) {
			const struct box *b = &a->level.boxes[i];
			if (a->krisp.body.pos[0] >= b->min[0] && a->krisp.body.pos[0] <= b->max[0] &&
			    a->krisp.body.pos[2] >= b->min[2] && a->krisp.body.pos[2] <= b->max[2] &&
			    b->max[1] <= a->krisp.body.pos[1] + 0.2f) {
				if (!found || b->max[1] > best_y) { best_y = b->max[1]; found = true; }
			}
		}
		if (found) {
			float d = a->krisp.body.pos[1] - best_y;
			float s = 1.0f - d * 0.08f; if (s < 0.35f) s = 0.35f;
			{ vec3 sc = { a->krisp.body.pos[0], best_y + 0.02f, a->krisp.body.pos[2] }; renderer_disc(&a->renderer, sc, a->krisp.body.radius * s, (vec3){0.15f,0.15f,0.15f}); }
		}
	}

	draw_actor(a, &a->krisp);
	for (int i = 0; i < a->bot_count; i++) draw_actor(a, &a->bots[i]);
	draw_combat_fx(a, cam);
	draw_projectiles(a, cam);
	draw_hit_fx(a, cam);
}

static void draw_world(struct app *a)
{
	draw_world_cam(a, &a->camera);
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
	const struct character_def *def = character_get(a->krisp.kind);
	pct_color(pct, &pr, &pg, &pb);
	debug_text_rect(&a->text, x - 6.0f*ui, y - 6.0f*ui, 340.0f*ui, 132.0f*ui, 0.08f, 0.08f, 0.08f, 0.55f);
	debug_text_rect(&a->text, x, y, HUD_AVATAR_SIZE*ui, HUD_AVATAR_SIZE*ui, 0.08f, 0.10f, 0.14f, 0.85f);
	debug_text_rect(&a->text, x + 4*ui, y + 4*ui, (HUD_AVATAR_SIZE - 8)*ui, (HUD_AVATAR_SIZE - 8)*ui, def->tint[0]*0.25f, def->tint[1]*0.25f, def->tint[2]*0.25f, 0.9f);
	{
		char initial[2] = { a->krisp.name && a->krisp.name[0] ? a->krisp.name[0] : '?', 0 };
		debug_text_add_color(&a->text, x + 18.0f*ui, y + 18.0f*ui, 40.0f*ui, a->krisp.tint[0], a->krisp.tint[1], a->krisp.tint[2], 1.0f, "%s", initial);
	}
	debug_text_add_color(&a->text, x + 4.0f*ui, y + (HUD_AVATAR_SIZE + 6.0f)*ui, 20.0f*ui, 0.9f, 0.95f, 1.0f, 0.95f, "%s", a->krisp.name);
	{
		float bx = x + (HUD_AVATAR_SIZE + 12.0f)*ui;
		float by = y + 8.0f*ui;
		debug_text_add_color(&a->text, bx, by - 4.0f*ui, 18.0f*ui, 0.95f, 0.85f, 0.85f, 0.95f, "DMG");
		debug_text_add_color(&a->text, bx, by + 14.0f*ui, 44.0f*ui, pr, pg, pb, 1.0f, "%.0f%%", pct);
		{
			float sr = combat_shield_ratio(&a->krisp.combat);
			float sx = bx, sy = by + 66.0f*ui, sw = 120.0f*ui;
			debug_text_add_color(&a->text, sx, sy - 14.0f*ui, 15.0f*ui, 0.75f, 0.9f, 1.0f, 0.95f, "SHIELD");
			debug_text_rect(&a->text, sx, sy, sw, 10.0f*ui, 0.14f, 0.14f, 0.18f, 0.9f);
			debug_text_rect(&a->text, sx, sy, sw * sr, 10.0f*ui, sr < 0.35f ? 1.0f : 0.55f, sr < 0.35f ? 0.4f : 0.85f, sr < 0.35f ? 0.3f : 1.0f, 0.95f);
		}
	}
	debug_text_rect(&a->text, (float)a->renderer.width * 0.5f - 140.0f*ui, 10.0f*ui, 300.0f*ui, 56.0f*ui, 0.08f, 0.08f, 0.08f, 0.55f);
	debug_text_add_color(&a->text, (float)a->renderer.width * 0.5f - 120.0f*ui, 16.0f*ui, 20.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f,
			     "ROUNDS %d : %d  (to %d)", a->match.krisp_rounds, a->match.dummy_rounds, a->match.rounds_to_win);
	debug_text_add_color(&a->text, (float)a->renderer.width * 0.5f - 120.0f*ui, 40.0f*ui, 18.0f*ui, 0.75f, 0.95f, 1.0f, 0.95f,
			     "STOCKS %d : %d", a->match.player_stocks, a->match.opponent_stocks);

	/* Opponent percents / LAN opponent status */
	{
		int bi; int alive = 0;
		bool lan_match = a->bot_count > 0 &&
				 a->match.screen != SCREEN_MENU &&
				 a->lan.phase == LAN_PHASE_PLAYING;
		for (bi = 0; bi < a->bot_count; bi++) if (a->bots[bi].alive) alive++;
		if (lan_match) {
			uint32_t ack = a->lan.input_ack;
			if (a->lan.role == LAN_ROLE_CLIENT) {
				const struct lan_snapshot *ls = lan_client_latest_snapshot(&a->lan);
				ack = ls ? ls->ack_input : 0;
			}
			{
				const char *quality = "good";
				float qr = 0.55f, qg = 1.0f, qb = 0.65f;
				if (a->lan.loss_hint > 0.5f || a->lan.ping_ms > HOP_LAN_LINK_OK_MS || a->lan.jitter_ms > 80.0f) {
					quality = "poor"; qr = 1.0f; qg = 0.45f; qb = 0.35f;
				} else if (a->lan.ping_ms > HOP_LAN_LINK_GOOD_MS || a->lan.jitter_ms > 35.0f) {
					quality = "ok"; qr = 1.0f; qg = 0.86f; qb = 0.35f;
				}
				debug_text_add_color(&a->text, HUD_MARGIN*ui, y + (HUD_AVATAR_SIZE + 30.0f)*ui, 18.0f*ui, 0.7f, 0.9f, 1.0f, 0.95f, "Opponent: %s  Ping %.0fms  Jit %.0fms  ack:%u tx:%u", a->bots[0].name, a->lan.ping_ms, a->lan.jitter_ms, ack, a->lan.input_seq);
				debug_text_add_color(&a->text, HUD_MARGIN*ui, y + (HUD_AVATAR_SIZE + 52.0f)*ui, 18.0f*ui, qr, qg, qb, 0.95f, "Link: %s%s", quality, a->lan.loss_hint > 0.5f ? " (packet loss)" : "");
			}
		} else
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

	/* Move cooldown bar */
	{
		static const char *labels[MOVE_SLOT_COUNT] = { "LMB", "RMB", "E", "Q" };
		static const char *names[MOVE_SLOT_COUNT] = { "NORMAL", "STRONG", "SPECIAL", "RECOVERY" };
		int slots = MOVE_SLOT_COUNT;
		float slot_w = 96.0f*ui, slot_h = 64.0f*ui, gap = 8.0f*ui;
		float total_w = slots * slot_w + (slots - 1) * gap;
		float bar_x = ((float)a->renderer.width - total_w) * 0.5f;
		float bar_y = (float)a->renderer.height - slot_h - 20.0f*ui;
		for (int i = 0; i < slots; i++) {
			float sx = bar_x + i * (slot_w + gap);
			float sy = bar_y;
			float cd = moves_slot_cooldown(&a->krisp, (enum move_slot)i);
			const struct move_def *m = character_slot_move(def, (enum move_slot)i, 0);
			float maxcd = m ? m->cooldown : 1.0f;
			float ratio = (maxcd > 0.0f) ? (1.0f - (cd / maxcd)) : 1.0f;
			if (ratio < 0.0f) ratio = 0.0f;
			if (ratio > 1.0f) ratio = 1.0f;
			debug_text_rect(&a->text, sx, sy, slot_w, slot_h, 0.10f, 0.10f, 0.12f, 0.82f);
			debug_text_rect(&a->text, sx, sy, slot_w, 2.0f*ui, def->tint[0], def->tint[1], def->tint[2], 0.9f);
			debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 6.0f*ui, 16.0f*ui, 0.85f, 0.9f, 1.0f, 0.95f, "%s", labels[i]);
			debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 24.0f*ui, 15.0f*ui, 1.0f, 1.0f, 1.0f, 0.95f, "%s", names[i]);
			debug_text_add_color(&a->text, sx + 8.0f*ui, sy + 44.0f*ui, 14.0f*ui, 0.9f, 0.9f, 0.9f, 0.95f, cd > 0.0f ? "%.1f" : "RDY", cd);
			debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui, 6.0f*ui, 0.15f, 0.15f, 0.18f, 0.9f);
			debug_text_rect(&a->text, sx + 44.0f*ui, sy + 46.0f*ui, 42.0f*ui * ratio, 6.0f*ui, def->tint[0], def->tint[1], def->tint[2], 0.95f);
		}
	}

	debug_text_rect(&a->text, HUD_MARGIN*ui - 6.0f*ui, (float)a->renderer.height - 136.0f*ui, 1080.0f*ui, 42.0f*ui, 0.08f, 0.08f, 0.08f, 0.45f);
	debug_text_add(&a->text, HUD_MARGIN*ui, (float)a->renderer.height - 132.0f*ui, 16.0f*ui,
		       "WASD move  Space jump  F shield/roll/dodge  LMB attack  F+LMB grab  RMB strong  E special  Q recovery  R restart  Esc menu");
	debug_text_add(&a->text, HUD_MARGIN*ui, (float)a->renderer.height - 110.0f*ui, 16.0f*ui,
		       "Pad: Stick move/look  A jump  X attack  Y strong  B/LT/RT shield  X+B grab  RB special  LB recovery  Start pause  Back reset");
	/* Aim point: turns amber when a melee/dash target is in range. */
	if (a->match.screen == SCREEN_PLAYING) {
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.5f;
		bool melee_ready = false;
		if (a->krisp.alive) {
			struct move_world rw;
			struct actor *ractors[MAX_ACTORS];
			int rcount;
			vec3 aim;
			build_world(a, &a->krisp, &rw, ractors, &rcount);
			moves_aim_dir(a->camera.yaw, a->camera.pitch, aim);
			melee_ready = moves_melee_target_in_range(&rw, &a->krisp, aim);
		}
		{
			float cr = 1.0f;
			float cg = melee_ready ? 0.78f : 1.0f;
			float cb = melee_ready ? 0.22f : 1.0f;
			float ta = melee_ready ? 0.95f : 0.55f;
			debug_text_rect(&a->text, cx - 2.0f*ui, cy - 2.0f*ui, 4.0f*ui, 4.0f*ui, cr, cg, cb, 0.95f);
			debug_text_rect(&a->text, cx - 10.0f*ui, cy - 0.5f*ui, 7.0f*ui, 1.0f*ui, cr, cg, cb, ta);
			debug_text_rect(&a->text, cx + 3.0f*ui,  cy - 0.5f*ui, 7.0f*ui, 1.0f*ui, cr, cg, cb, ta);
			debug_text_rect(&a->text, cx - 0.5f*ui,  cy - 10.0f*ui, 1.0f*ui, 7.0f*ui, cr, cg, cb, ta);
			debug_text_rect(&a->text, cx - 0.5f*ui,  cy + 3.0f*ui,  1.0f*ui, 7.0f*ui, cr, cg, cb, ta);
		}
	}

	if (a->match.screen == SCREEN_ROUND_OVER) {
		const char *title = a->match.player_won_round ? "ROUND WON" : "ROUND LOST";
		const char *sub = "Press R for next round";
		char subbuf[96];
		bool lan = a->lan.phase == LAN_PHASE_PLAYING && a->bot_count > 0;
		float tw = debug_text_measure(&a->text, 36.0f*ui, title);
		float sw;
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.42f;
		if (lan && a->lan.role == LAN_ROLE_CLIENT) {
			snprintf(subbuf, sizeof(subbuf), "%s", a->lan.pending_action == LAN_ACTION_NEXT_ROUND ?
				 "Waiting for host..." : "Press R for next round");
			sub = subbuf;
		}
		sw = debug_text_measure(&a->text, 22.0f*ui, sub);
		debug_text_rect(&a->text, cx - 260.0f*ui, cy - 30.0f*ui, 520.0f*ui, 110.0f*ui, 0.0f, 0.0f, 0.0f, 0.65f);
		debug_text_add_color(&a->text, cx - tw * 0.5f, cy, 36.0f*ui, a->match.player_won_round ? 0.3f : 1.0f, a->match.player_won_round ? 1.0f : 0.35f, 0.35f, 1.0f, "%s", title);
		debug_text_add_color(&a->text, cx - sw * 0.5f, cy + 44.0f*ui, 22.0f*ui, 0.95f, 0.95f, 0.95f, 0.95f, "%s", sub);
	} else if (a->match.screen == SCREEN_MATCH_OVER) {
		const char *title = a->match.player_won_match ? "MATCH WON" : "MATCH LOST";
		const char *sub = "Press R to return to menu";
		char subbuf[128];
		bool lan = a->lan.phase == LAN_PHASE_PLAYING && a->bot_count > 0;
		float tw = debug_text_measure(&a->text, 36.0f*ui, title);
		float sw;
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.42f;
		if (lan) {
			if (a->lan.role == LAN_ROLE_CLIENT)
				snprintf(subbuf, sizeof(subbuf), "%s", a->lan.pending_action == LAN_ACTION_RETURN_LOBBY ?
					 "Waiting for host to return to lobby..." : "Press R to return to lobby (rematch)");
			else
				snprintf(subbuf, sizeof(subbuf), "Press R to return to lobby (rematch)");
			sub = subbuf;
		}
		sw = debug_text_measure(&a->text, 22.0f*ui, sub);
		debug_text_rect(&a->text, cx - 300.0f*ui, cy - 30.0f*ui, 600.0f*ui, 110.0f*ui, 0.0f, 0.0f, 0.0f, 0.7f);
		debug_text_add_color(&a->text, cx - tw * 0.5f, cy, 36.0f*ui, a->match.player_won_match ? 0.3f : 1.0f, a->match.player_won_match ? 1.0f : 0.35f, 0.35f, 1.0f, "%s", title);
		debug_text_add_color(&a->text, cx - sw * 0.5f, cy + 44.0f*ui, 22.0f*ui, 0.95f, 0.95f, 0.95f, 0.95f, "%s", sub);
	}
}


/* ------------------------------------------------------------------ */
/* Super Mario 64-style intro: letter -> camera tour -> title screen. */
/* ------------------------------------------------------------------ */

static bool input_any_pressed(const struct input *in)
{
	for (int i = 1; i < KEY_COUNT; i++)
		if (input_pressed(in, (enum key)i)) return true;
	for (int i = 0; i < MOUSE_COUNT; i++)
		if (input_mouse_pressed(in, (enum mouse_button)i)) return true;
	for (int i = 0; i < PAD_BUTTON_COUNT; i++)
		if (input_pad_pressed(in, (enum pad_button)i)) return true;
	return false;
}

static float intro_clamp(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static float intro_hash(float n)
{
	float v = sinf(n * 12.9898f + 4.1414f) * 43758.5453f;
	return v - floorf(v);
}

static void intro_text(struct app *a, float x, float y, float scale,
		       float r, float g, float b, float alpha, const char *text)
{
	if (!text || !text[0] || alpha <= 0.0f) return;
	debug_text_add_color(&a->text, x, y, scale, r, g, b, alpha, "%s", text);
}

static void intro_star_icon(struct app *a, float cx, float cy, float size,
			    float r, float g, float b, float alpha, float spin)
{
	float half, arm, ext;
	if (alpha <= 0.0f) return;
	half = size * 0.5f;
	arm = size * (0.34f + 0.04f * sinf(spin));
	ext = arm * 1.35f;
	/* Four-fold symmetric pixel star: center square + four equal arms. */
	debug_text_rect(&a->text, cx - half, cy - half, size, size, r, g, b, alpha);
	debug_text_rect(&a->text, cx - arm * 0.5f, cy - half - ext, arm, ext, r, g, b, alpha);
	debug_text_rect(&a->text, cx - arm * 0.5f, cy + half, arm, ext, r, g, b, alpha);
	debug_text_rect(&a->text, cx - half - ext, cy - arm * 0.5f, ext, arm, r, g, b, alpha);
	debug_text_rect(&a->text, cx + half, cy - arm * 0.5f, ext, arm, r, g, b, alpha);
}

static void intro_type_line(struct app *a, float x, float y, float scale,
			    float r, float g, float b, const char *line,
			    float t, float start, float cps)
{
	char buf[192];
	int len, n;
	if (!line || !line[0] || t <= start) return;
	len = (int)strlen(line);
	n = (int)((t - start) * cps);
	if (n <= 0) return;
	if (n > len) n = len;
	if (n >= (int)sizeof(buf)) n = (int)sizeof(buf) - 1;
	memcpy(buf, line, (size_t)n);
	buf[n] = '\0';
	intro_text(a, x, y, scale, r, g, b, 1.0f, buf);
	if (n < len) {
		float w = debug_text_measure(&a->text, scale, buf);
		float ui = UI_SCALE;
		debug_text_rect(&a->text, x + w + 2.0f * ui, y + 2.0f * ui,
				3.0f * ui, scale * 0.78f, r, g, b, 0.85f);
	}
}

static void intro_draw_starfield(struct app *a, float t)
{
	float w = (float)a->renderer.width;
	float h = (float)a->renderer.height;
	float ui = UI_SCALE;
	int i;
	debug_text_rect(&a->text, 0.0f, 0.0f, w, h, 0.012f, 0.018f, 0.045f, 1.0f);
	/* Soft sky band near the bottom for depth. */
	debug_text_rect(&a->text, 0.0f, h * 0.62f, w, h * 0.38f, 0.03f, 0.045f, 0.10f, 0.75f);
	for (i = 0; i < INTRO_STARS; i++) {
		float x = intro_hash((float)i * 3.1f + 0.7f) * w;
		float y = intro_hash((float)i * 5.7f + 2.3f) * h * 0.82f;
		float sz = (1.4f + intro_hash((float)i * 9.3f + 4.1f) * 2.2f) * ui;
		float tw = 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * (0.7f + intro_hash((float)i) * 2.2f) + (float)i));
		float col = 0.76f + 0.24f * intro_hash((float)i * 7.7f + 1.1f);
		if ((i % 9) == 0) {
			intro_star_icon(a, x, y, sz * 2.8f, 0.85f, 0.92f, 1.0f, tw * 0.85f, t + (float)i);
		} else {
			debug_text_rect(&a->text, x, y, sz, sz, col, col, 1.0f, tw * 0.9f);
		}
	}
}

static void draw_intro_letter(struct app *a)
{
	float w = (float)a->renderer.width;
	float h = (float)a->renderer.height;
	float cx = w * 0.5f;
	float ui = UI_SCALE;
	float t = a->intro.time;
	float card_w = 780.0f * ui;
	float card_h = 500.0f * ui;
	float x = cx - card_w * 0.5f;
	float y = (h - card_h) * 0.5f + 10.0f * ui;
	float line_y = y + 132.0f * ui;
	static const char *lines[] = {
		"Dear Challenger,",
		"",
		"The stars have tumbled out of the sky",
		"and scattered across our little arena.",
		"Pick a fighter, bring a friend,",
		"and hop your way to victory!",
		"",
		"Wish you luck,",
		"The Star Council"
	};
	float chars_before = 0.0f;
	float cps = INTRO_TYPE_SPEED;
	float sy = y + 60.0f * ui + sinf(t * 2.4f) * 4.0f * ui;

	intro_draw_starfield(a, a->intro.total_time);

	/* Card drop shadow + parchment + warm border. */
	debug_text_rect(&a->text, x + 10.0f * ui, y + 12.0f * ui, card_w, card_h, 0.0f, 0.0f, 0.0f, 0.45f);
	debug_text_rect(&a->text, x, y, card_w, card_h, 0.955f, 0.895f, 0.735f, 1.0f);
	debug_text_rect(&a->text, x, y, card_w, 7.0f * ui, 0.70f, 0.52f, 0.27f, 1.0f);
	debug_text_rect(&a->text, x, y + card_h - 7.0f * ui, card_w, 7.0f * ui, 0.70f, 0.52f, 0.27f, 1.0f);
	debug_text_rect(&a->text, x, y, 7.0f * ui, card_h, 0.70f, 0.52f, 0.27f, 1.0f);
	debug_text_rect(&a->text, x + card_w - 7.0f * ui, y, 7.0f * ui, card_h, 0.70f, 0.52f, 0.27f, 1.0f);
	debug_text_rect(&a->text, x + 14.0f * ui, y + 14.0f * ui, card_w - 28.0f * ui, 2.0f * ui, 1.0f, 0.98f, 0.88f, 0.8f);

	/* Wobbling star seal. */
	intro_star_icon(a, cx, sy, 30.0f * ui + 2.0f * ui * sinf(t * 3.1f), 1.0f, 0.80f, 0.16f, 1.0f, t * 3.0f);
	intro_star_icon(a, cx, sy, 15.0f * ui, 1.0f, 0.94f, 0.55f, 1.0f, t * 3.0f);

	/* Multicolored typewriter letter. */
	for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
		const char *ln = lines[i];
		float ly = line_y + (float)i * 35.0f * ui;
		float lx = x + 74.0f * ui;
		float r = 0.26f, g = 0.18f, b = 0.10f;
		if (i == 0) { r = 0.74f; g = 0.16f; b = 0.10f; lx += 12.0f * ui; }
		else if (i >= 7 && i <= 8) { r = 0.13f; g = 0.27f; b = 0.52f; lx = (i == 8) ? x + card_w - 290.0f * ui : x + card_w - 230.0f * ui; }
		if (ln[0]) {
			float start = 0.45f + chars_before / cps;
			intro_type_line(a, lx, ly, 23.0f * ui, r, g, b, ln, t, start, cps);
		}
		chars_before += (float)strlen(ln) + 4.0f;
	}

	/* Blinking skip prompt appears once the letter is readable. */
	if (t > 2.4f) {
		const char *prompt = "Press any button to skip";
		float ps = 17.0f * ui;
		float pw = debug_text_measure(&a->text, ps, prompt);
		float blink = 0.55f + 0.45f * sinf(t * 4.0f);
		intro_text(a, cx - pw * 0.5f, y + card_h - 42.0f * ui, ps,
			   0.34f, 0.25f, 0.14f, blink, prompt);
	}
}

static void draw_intro_tour(struct app *a)
{
	float w = (float)a->renderer.width;
	float h = (float)a->renderer.height;
	float cx = w * 0.5f;
	float ui = UI_SCALE;
	float t = a->intro.time;
	struct camera cam;
	float aspect = w / (h > 1.0f ? h : 1.0f);
	const char *map = level_map_name(a->map_id);
	const char *cap1, *cap2;

	intro_camera(&a->intro, a->intro_center, a->intro_radius, aspect, &cam);
	draw_world_cam(a, &cam);
	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);

	/* Cinematic fade in from the letter card. */
	{
		float k = intro_clamp(t / INTRO_FADE_TIME, 0.0f, 1.0f);
		if (k < 1.0f)
			debug_text_rect(&a->text, 0.0f, 0.0f, w, h, 0.0f, 0.0f, 0.0f, 1.0f - k);
	}
	/* Widescreen letterbox bars slide in. */
	{
		float bar = 72.0f * ui * intro_clamp(t / 0.6f, 0.0f, 1.0f);
		debug_text_rect(&a->text, 0.0f, 0.0f, w, bar, 0.0f, 0.0f, 0.0f, 0.96f);
		debug_text_rect(&a->text, 0.0f, h - bar, w, bar, 0.0f, 0.0f, 0.0f, 0.96f);
		if (bar > 60.0f * ui) {
			const char *hint = "PRESS ANY BUTTON TO CONTINUE";
			float hs = 15.0f * ui;
			float hw = debug_text_measure(&a->text, hs, hint);
			float blink = 0.45f + 0.35f * (0.5f + 0.5f * sinf(t * 4.2f));
			intro_text(a, cx - hw * 0.5f, h - bar * 0.5f - 9.0f * ui, hs,
				   0.80f, 0.86f, 0.94f, blink, hint);
			intro_text(a, 34.0f * ui, bar * 0.5f - 10.0f * ui, 19.0f * ui,
				   0.95f, 0.82f, 0.28f, 0.9f, "HOP");
			const char *chapter = "OPENING CINEMATIC";
			float cw = debug_text_measure(&a->text, hs, chapter);
			intro_text(a, w - cw - 34.0f * ui, bar * 0.5f - 9.0f * ui, hs,
				   0.62f, 0.70f, 0.80f, 0.8f, chapter);
		}
	}

	if (a->map_id == 0) {
		cap1 = "A quiet forest clearing hides a towering stage.";
		cap2 = "Climb the trees, claim the high ground, and don't fall!";
	} else if (a->map_id == 1) {
		cap1 = "A compact training ground built for aerial duels.";
		cap2 = "Test your hops, combos and recovery.";
	} else {
		cap1 = "A floating stage forged for legends.";
		cap2 = "Hold center stage. Rack up damage. Launch them skyward!";
	}

	/* Caption card lower third, fading in after the camera settles. */
	{
		float ca = intro_clamp((t - 0.8f) / 0.7f, 0.0f, 1.0f);
		float cy = h * 0.70f;
		if (ca > 0.0f) {
			const char *kicker = "NOW ENTERING";
			float ks = 16.0f * ui;
			float kw = debug_text_measure(&a->text, ks, kicker);
			float ms = 42.0f * ui;
			float mw = debug_text_measure(&a->text, ms, map);
			float cs = 21.0f * ui;
			float c1w = debug_text_measure(&a->text, cs, cap1);
			float c2w = debug_text_measure(&a->text, cs, cap2);
			float bw = mw > c1w ? mw : c1w;
			if (c2w > bw) bw = c2w;
			bw += 90.0f * ui;
			debug_text_rect(&a->text, cx - bw * 0.5f, cy - 16.0f * ui, bw, 162.0f * ui,
					0.02f, 0.03f, 0.06f, 0.70f * ca);
			debug_text_rect(&a->text, cx - bw * 0.5f, cy - 16.0f * ui, bw, 3.0f * ui,
					0.95f, 0.80f, 0.28f, 0.90f * ca);
			intro_text(a, cx - kw * 0.5f, cy + 2.0f * ui, ks,
				   0.95f, 0.80f, 0.28f, 0.95f * ca, kicker);
			intro_text(a, cx - mw * 0.5f, cy + 24.0f * ui, ms,
				   1.0f, 0.97f, 0.90f, 1.0f * ca, map);
			intro_text(a, cx - c1w * 0.5f, cy + 80.0f * ui, cs,
				   0.86f, 0.91f, 0.97f, 0.95f * ca, cap1);
			intro_text(a, cx - c2w * 0.5f, cy + 108.0f * ui, cs,
				   0.72f, 0.80f, 0.90f, 0.90f * ca, cap2);
		}
	}

	/* Fade out into the title screen. */
	{
		float left = INTRO_TOUR_TIME - t;
		float k = intro_clamp(left / INTRO_FADE_TIME, 0.0f, 1.0f);
		if (k < 1.0f)
			debug_text_rect(&a->text, 0.0f, 0.0f, w, h, 0.0f, 0.0f, 0.0f, 1.0f - k);
	}
	debug_text_end(&a->text);
}

static void draw_hop_logo(struct app *a, float cx, float logo_y, float logo_scale,
			  float t, bool sparkles)
{
	const char *logo = "HOP";
	float ui = UI_SCALE;
	float dir_scale = logo_scale / (138.0f * ui);
	float logo_w = debug_text_measure(&a->text, logo_scale, logo);
	float logo_x = cx - logo_w * 0.5f;
	float outline = 3.5f * ui * dir_scale;
	float depth = 6.0f * ui * dir_scale;

	for (int oy = -1; oy <= 1; oy++) {
		for (int ox = -1; ox <= 1; ox++) {
			if (ox == 0 && oy == 0) continue;
			intro_text(a, logo_x + (float)ox * outline, logo_y + (float)oy * outline,
				   logo_scale, 0.24f, 0.05f, 0.03f, 0.95f, logo);
		}
	}
	for (int d = 5; d >= 1; d--) {
		float k = (float)d;
		float r = 0.78f - 0.055f * k;
		float g = 0.24f - 0.025f * k;
		float b = 0.06f;
		intro_text(a, logo_x + k * depth, logo_y + k * depth,
			   logo_scale, r, g, b, 1.0f, logo);
	}
	intro_text(a, logo_x, logo_y, logo_scale, 1.0f, 0.83f, 0.20f, 1.0f, logo);

	if (sparkles) {
		float lcy = logo_y + logo_scale * 0.38f;
		float rx = logo_w * 0.60f + 32.0f * ui * dir_scale;
		float ry = logo_scale * 0.46f + 14.0f * ui * dir_scale;
		for (int i = 0; i < 14; i++) {
			float ang = t * (0.9f + 0.12f * (float)(i % 3)) + (float)i * 6.2831853f / 14.0f;
			float sx = cx + cosf(ang) * rx;
			float sy = lcy + sinf(ang) * ry;
			float tw = 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 5.0f + (float)i * 1.7f));
			float sz = (7.0f + 5.0f * (0.5f + 0.5f * sinf(t * 3.0f + (float)i))) * ui * dir_scale;
			float back = 0.5f + 0.5f * sinf(ang);
			intro_star_icon(a, sx, sy, sz * (back > 0.2f ? 1.0f : 0.75f),
					1.0f, 0.90f + 0.08f * back, 0.45f + 0.45f * back,
					0.55f + 0.42f * tw, t * 2.0f + (float)i);
		}
	}
}

static void draw_intro_title(struct app *a)
{
	float w = (float)a->renderer.width;
	float h = (float)a->renderer.height;
	float cx = w * 0.5f;
	float ui = UI_SCALE;
	float t = a->intro.time;
	struct camera cam;
	float aspect = w / (h > 1.0f ? h : 1.0f);
	float logo_scale_anim, logo_dy;
	float logo_scale, logo_y;

	intro_camera(&a->intro, a->intro_center, a->intro_radius, aspect, &cam);
	draw_world_cam(a, &cam);
	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);

	/* Gently darken the world so the logo pops while the stage still reads. */
	debug_text_rect(&a->text, 0.0f, 0.0f, w, h, 0.02f, 0.03f, 0.07f, 0.24f);
	debug_text_rect(&a->text, 0.0f, 0.0f, w, 78.0f * ui, 0.0f, 0.0f, 0.0f, 0.35f);
	debug_text_rect(&a->text, 0.0f, h - 78.0f * ui, w, 78.0f * ui, 0.0f, 0.0f, 0.0f, 0.35f);

	/* Fade in from the tour. */
	{
		float k = intro_clamp(t / INTRO_FADE_TIME, 0.0f, 1.0f);
		if (k < 1.0f)
			debug_text_rect(&a->text, 0.0f, 0.0f, w, h, 0.0f, 0.0f, 0.0f, 1.0f - k);
	}

	/* Title logo: elastic drop, extruded 3D shadow layers, gold face. */
	intro_logo_motion(t, &logo_scale_anim, &logo_dy);
	logo_scale = 138.0f * ui * logo_scale_anim;
	logo_y = 128.0f * ui + logo_dy * ui;
	draw_hop_logo(a, cx, logo_y, logo_scale, t, true);

	/* Subtitle ribbon. */
	{
		float sa = intro_clamp((t - 0.35f) / 0.45f, 0.0f, 1.0f);
		const char *sub = "3D PLATFORM FIGHTER";
		float ss = 27.0f * ui;
		float sw = debug_text_measure(&a->text, ss, sub);
		float sy = 320.0f * ui;
		if (sa > 0.0f) {
			debug_text_rect(&a->text, cx - sw * 0.5f - 26.0f * ui, sy - 3.0f * ui,
					sw + 52.0f * ui, 38.0f * ui, 0.05f, 0.03f, 0.04f, 0.72f * sa);
			debug_text_rect(&a->text, cx - sw * 0.5f - 26.0f * ui, sy - 3.0f * ui,
			      2.0f * ui, 38.0f * ui, 0.95f, 0.80f, 0.28f, 0.9f * sa);
			debug_text_rect(&a->text, cx + sw * 0.5f + 24.0f * ui, sy - 3.0f * ui,
			      2.0f * ui, 38.0f * ui, 0.95f, 0.80f, 0.28f, 0.9f * sa);
			intro_text(a, cx - sw * 0.5f, sy, ss,
				   1.0f, 0.93f, 0.68f, sa, sub);
		}
	}

	/* Press-any-button prompt. */
	if (t > 0.95f) {
		const char *prompt = "PRESS ANY BUTTON";
		float ps = 28.0f * ui;
		float pw = debug_text_measure(&a->text, ps, prompt);
		float blink = 0.58f + 0.42f * sinf(t * 4.2f);
		float py = h - 152.0f * ui;
		debug_text_rect(&a->text, cx - pw * 0.5f - 24.0f * ui, py - 8.0f * ui,
				pw + 48.0f * ui, 44.0f * ui, 0.02f, 0.03f, 0.06f, 0.62f);
		intro_text(a, cx - pw * 0.5f, py, ps, 1.0f, 0.96f, 0.82f, blink, prompt);
		const char *hint = "ENTER / SPACE / GAMEPAD A";
		float hs = 15.0f * ui;
		float hw = debug_text_measure(&a->text, hs, hint);
		intro_text(a, cx - hw * 0.5f, py + 46.0f * ui, hs,
			   0.68f, 0.76f, 0.86f, 0.85f, hint);
	}

	/* Footer production line. */
	{
		const char *foot = "A HOP PRODUCTION  -  STARRING THE HOP ROSTER";
		float fs = 14.0f * ui;
		float fw = debug_text_measure(&a->text, fs, foot);
		intro_text(a, cx - fw * 0.5f, h - 34.0f * ui, fs,
			   0.62f, 0.68f, 0.76f, 0.75f, foot);
	}
	debug_text_end(&a->text);
}

static void draw_intro(struct app *a)
{
	if (a->intro.phase == INTRO_LETTER) {
		renderer_begin(&a->renderer, &a->camera);
		debug_text_begin(&a->text, a->renderer.width, a->renderer.height);
		draw_intro_letter(a);
		debug_text_end(&a->text);
	} else if (a->intro.phase == INTRO_TOUR) {
		draw_intro_tour(a);
	} else {
		draw_intro_title(a);
	}
}

static void app_draw(struct app *a)
{
	if (a->intro_active) {
		draw_intro(a);
		renderer_present(&a->renderer, a->crt_effect, a->crt_curvature, (float)a->sim_time);
		return;
	}
	if (a->match.screen != SCREEN_MENU) draw_world(a);
	else renderer_begin(&a->renderer, &a->camera);
	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);
	if (a->match.screen == SCREEN_MENU) {
		debug_text_rect(&a->text, 0.0f, 0.0f, (float)a->renderer.width, (float)a->renderer.height, 0.06f, 0.07f, 0.09f, 1.0f);
		draw_menu(a);
	} else {
		draw_hud(a);
	}
	{
		float ui = UI_SCALE;
		debug_text_rect(&a->text, (float)a->renderer.width - 116.0f*ui, HUD_MARGIN*ui - 2.0f*ui, 96.0f*ui, 22.0f*ui, 0.08f, 0.08f, 0.08f, 0.45f);
		debug_text_add_color(&a->text, (float)a->renderer.width - 110.0f*ui, HUD_MARGIN*ui, 18.0f*ui, 0.8f, 0.85f, 0.9f, 0.7f, "%.0f fps", a->fps);
	}
	debug_text_end(&a->text);
	renderer_present(&a->renderer, a->crt_effect, a->crt_curvature, (float)a->sim_time);
}
int app_init(struct app *a, bool headless)
{
	memset(a, 0, sizeof(*a));
	a->headless = headless;
	a->bot_count = BOT_DEFAULT_COUNT;
	a->bot_ai_level = BOT_DEFAULT_AI_LEVEL;
	a->player_char = CHAR_ROOK;
	a->bot_char = CHAR_ROOK;
	a->map_id = 0;
	a->cam_dist = CAM_DISTANCE;
	app_load_map(a);
	intro_init(&a->intro);
	intro_scene_bounds(&a->level, a->intro_center, &a->intro_radius);
	a->intro_active = false;
	actor_spawn_player(a, &a->krisp, (enum char_kind)a->player_char);
	for (int i = 0; i < MAX_BOTS; i++) {
		actor_spawn_bot(a, &a->bots[i], (enum char_kind)a->bot_char, i);
		a->bots[i].ai_level = a->bot_ai_level;
		a->bots[i].alive = (i < a->bot_count);
	}
	/* Let the intro cast fall onto the stage before the first frame so the
	 * background scene never shows fighters hovering at their spawn height. */
	if (!headless) {
		struct input idle;
		memset(&idle, 0, sizeof(idle));
		for (int i = -1; i < a->bot_count; i++) {
			struct actor *ac = (i < 0) ? &a->krisp : &a->bots[i];
			for (int step = 0; step < 240; step++) {
				player_update(&ac->body, &a->level, &idle, false, 0.0f, (float)FIXED_DT);
				if (ac->body.grounded && fabsf(ac->body.vel[1]) < 1e-4f) break;
			}
			ac->body.vel[1] = 0.0f;
		}
	}
	match_init(&a->match);
	a->menu_page = MENU_HOME;
	a->menu_index = 0;
	a->crt_effect = true;
	a->crt_curvature = CRT_CURVATURE_DEFAULT;
	lan_session_init(&a->lan);
	a->lan_screen = LAN_SCREEN_MENU;
	snprintf(a->lan_ip, sizeof(a->lan_ip), "%s", HOP_LAN_DEFAULT_IP);
	a->lan_ip_len = (int)strlen(a->lan_ip);
	a->lan_disc_sock.fd = -1;
	app_lan_discovery_reset(a);
	projectiles_reset(&a->projectiles);
	audio_init(&a->audio, !headless);

	camera_init(&a->camera, (vec3){ SPAWN_X, SPAWN_Y + CAM_TARGET_HEIGHT, SPAWN_Z + CAM_DISTANCE }, 16.0f / 9.0f);
	a->camera.pitch = -0.18f;
	a->camera.pitch_min = THIRD_PITCH_MIN;
	a->camera.pitch_max = THIRD_PITCH_MAX;
	camera_update(&a->camera);
	a->cam_target[0] = a->krisp.body.pos[0];
	a->cam_target[1] = a->krisp.body.pos[1] + CAM_TARGET_HEIGHT;
	a->cam_target[2] = a->krisp.body.pos[2];

	if (headless) {
		log_info("headless mode");
		a->match.rounds_to_win = 1;
		match_start_game(a);
		return 0;
	}

	if (!window_init(&a->window, &a->input, WINDOW_WIDTH, WINDOW_HEIGHT))
		return -1;
	a->camera.aspect = (float)a->window.fb_width / (float)a->window.fb_height;
	if (!renderer_init(&a->renderer, a->window.fb_width, a->window.fb_height))
		return -1;
	if (!debug_text_init(&a->text)) { window_shutdown(&a->window); return -1; }
	a->player_model_loaded = model_load(&a->player_model, PLAYER_MODEL);
	if (!a->player_model_loaded) {
		log_warn("player model not loaded: %s", PLAYER_MODEL);
	} else {
		model_set_orientation(&a->player_model, PLAYER_MODEL_ROT_X, PLAYER_MODEL_ROT_Y, PLAYER_MODEL_ROT_Z);
		a->player_anim_idle = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_NAME);
		if (a->player_anim_idle < 0) a->player_anim_idle = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_FALLBACK);
		a->player_anim_idle_left = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_LEFT_NAME);
		a->player_anim_idle_right = model_find_anim(&a->player_model, PLAYER_ANIM_IDLE_RIGHT_NAME);
		if (a->player_anim_idle_left < 0) a->player_anim_idle_left = a->player_anim_idle;
		if (a->player_anim_idle_right < 0) a->player_anim_idle_right = a->player_anim_idle;
		a->player_anim_run = model_find_anim(&a->player_model, PLAYER_ANIM_RUN_NAME);
		if (a->player_anim_run < 0) a->player_anim_run = model_find_anim(&a->player_model, PLAYER_ANIM_WALK_NAME);
		if (a->player_anim_run < 0) a->player_anim_run = a->player_anim_idle;
		a->player_anim_jump = model_find_anim(&a->player_model, PLAYER_ANIM_JUMP_NAME);
		if (a->player_anim_jump < 0) a->player_anim_jump = a->player_anim_idle;
		a->player_anim_ledge_grab = model_find_anim(&a->player_model, PLAYER_ANIM_LEDGE_GRAB_NAME);
		a->player_anim_ledge_idle = model_find_anim(&a->player_model, PLAYER_ANIM_LEDGE_IDLE_NAME);
		a->player_anim_ledge_climb = model_find_anim(&a->player_model, PLAYER_ANIM_LEDGE_CLIMB_NAME);
		a->player_anim_punch1 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH1_NAME);
		if (a->player_anim_punch1 < 0) a->player_anim_punch1 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH1_FALLBACK);
		a->player_anim_punch2 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH2_NAME);
		if (a->player_anim_punch2 < 0) a->player_anim_punch2 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH2_FALLBACK);
		a->player_anim_punch3 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH3_NAME);
		if (a->player_anim_punch3 < 0) a->player_anim_punch3 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH3_FALLBACK);
		a->player_anim_grab_startup = model_find_anim(&a->player_model, PLAYER_ANIM_GRAB_STARTUP_NAME);
		if (a->player_anim_grab_startup < 0) a->player_anim_grab_startup = model_find_anim(&a->player_model, PLAYER_ANIM_GRAB_STARTUP_FALLBACK);
		a->player_anim_grab_hold = model_find_anim(&a->player_model, PLAYER_ANIM_GRAB_HOLD_NAME);
		if (a->player_anim_grab_hold < 0) a->player_anim_grab_hold = model_find_anim(&a->player_model, PLAYER_ANIM_GRAB_HOLD_FALLBACK);
		a->player_anim_grab_throw = model_find_anim(&a->player_model, PLAYER_ANIM_GRAB_THROW_NAME);
		if (a->player_anim_grab_throw < 0) a->player_anim_grab_throw = model_find_anim(&a->player_model, PLAYER_ANIM_GRAB_THROW_FALLBACK);
		if (a->player_anim_ledge_idle < 0) a->player_anim_ledge_idle = a->player_anim_idle;
		if (a->player_anim_ledge_grab < 0) a->player_anim_ledge_grab = a->player_anim_ledge_idle;
		if (a->player_anim_ledge_climb < 0) a->player_anim_ledge_climb = a->player_anim_run;
		if (a->player_anim_punch1 < 0) a->player_anim_punch1 = a->player_anim_idle;
		if (a->player_anim_punch2 < 0) a->player_anim_punch2 = a->player_anim_punch1;
		if (a->player_anim_punch3 < 0) a->player_anim_punch3 = a->player_anim_punch2;
		if (a->player_anim_grab_startup < 0) a->player_anim_grab_startup = a->player_anim_punch1;
		if (a->player_anim_grab_hold < 0) a->player_anim_grab_hold = a->player_anim_grab_startup;
		if (a->player_anim_grab_throw < 0) a->player_anim_grab_throw = a->player_anim_punch2;
		if (a->player_anim_idle >= 0) model_use_pose(&a->player_model, a->player_anim_idle);
		a->player_model_scale = (a->player_model.height > 0.0001f) ? (PLAYER_HEIGHT / a->player_model.height) : PLAYER_MODEL_SCALE;
		log_info("player model scale: %.3f (height %.4f)", a->player_model_scale, a->player_model.height);
	}

	a->match.screen = SCREEN_MENU;
	intro_init(&a->intro);
	a->intro_active = true;
	return 0;
}

static void app_lan_play_tick(struct app *a, float dt)
{
	bool client = a->lan.role == LAN_ROLE_CLIENT;

	if (input_pressed(&a->input, KEY_TAB) && !a->headless)
		window_capture(&a->window, !a->input.captured);
	if (a->input.captured && a->match.screen == SCREEN_PLAYING) {
		a->camera.yaw -= a->input.mouse_dx * MOUSE_SENS;
		a->camera.pitch -= a->input.mouse_dy * MOUSE_SENS;
		camera_update(&a->camera);
	}
	if (input_pressed(&a->input, KEY_ESCAPE)) {
		lan_session_leave(&a->lan);
		a->match.screen = SCREEN_MENU;
		a->menu_page = MENU_LAN;
		a->lan_screen = LAN_SCREEN_MENU;
		a->menu_index = 0;
		a->menu_time = 0.0f;
		a->lan_accum = 0.0f;
		a->jump_pending = false;
		a->lan_remote_render = false;
		if (!a->headless)
			window_capture(&a->window, false);
	} else if (input_pressed(&a->input, KEY_R)) {
		if (client) {
			if (a->match.screen == SCREEN_ROUND_OVER)
				lan_client_request_action(&a->lan, LAN_ACTION_NEXT_ROUND);
			else if (a->match.screen == SCREEN_MATCH_OVER)
				lan_client_request_action(&a->lan, LAN_ACTION_RETURN_LOBBY);
		} else {
			if (a->match.screen == SCREEN_ROUND_OVER) {
				app_start_round(a);
				a->jump_pending = false;
			} else if (a->match.screen == SCREEN_MATCH_OVER) {
				app_lan_host_enter_lobby(a);
			}
		}
	}

	if (a->match.screen != SCREEN_MENU && a->lan.phase == LAN_PHASE_PLAYING) {
		bool jump_edge;
		int steps = 0;

		if (input_pressed(&a->input, KEY_SPACE) &&
		    a->match.screen == SCREEN_PLAYING)
			a->jump_pending = true;
		a->lan_accum += dt;
		if (a->lan_accum > (float)FIXED_DT * 8.0f)
			a->lan_accum = (float)FIXED_DT;
		jump_edge = a->jump_pending;
		while (a->lan_accum >= (float)FIXED_DT && steps < 6 &&
		       a->lan.phase == LAN_PHASE_PLAYING &&
		       a->match.screen != SCREEN_MENU) {
			if (client)
				app_lan_client_fixed_step(a, (float)FIXED_DT, jump_edge);
			else
				app_lan_host_fixed_step(a, (float)FIXED_DT, jump_edge);
			jump_edge = false;
			a->lan_accum -= (float)FIXED_DT;
			steps++;
			input_end_frame(&a->input);
		}
		if (steps > 0)
			a->jump_pending = false;
		if (steps == 0 && a->match.screen != SCREEN_MENU) {
			if (client) {
				float k = expf(-HOP_LAN_CORRECTION_SMOOTH * dt);

				glm_vec3_scale(a->lan_corr_pos, k, a->lan_corr_pos);
				camera_follow_ex(a, dt, a->lan_corr_pos);
			} else {
				camera_follow_ex(a, dt, NULL);
			}
			camera_update(&a->camera);
			update_hit_fx(a, dt);
			glm_vec3_add(a->camera.pos, a->cam_shake_offset, a->camera.pos);
			camera_update(&a->camera);
		}
	}

	if (client && a->match.screen != SCREEN_MENU &&
	    a->lan.phase == LAN_PHASE_PLAYING) {
		vec3 pos;
		float facing;

		if (lan_client_sample_actor(&a->lan, 0,
					    HOP_LAN_INTERP_TIME / (float)FIXED_DT,
					    pos, &facing)) {
			if (a->lan_remote_render) {
				float k = 1.0f - expf(-HOP_LAN_REMOTE_SMOOTH * dt);
				vec3 d;

				glm_vec3_sub(pos, a->lan_remote_pos, d);
				if (glm_vec3_norm(d) > HOP_LAN_CORRECTION_SNAP) {
					glm_vec3_copy(pos, a->lan_remote_pos);
					a->lan_remote_facing = facing;
				} else {
					glm_vec3_scale(d, k, d);
					glm_vec3_add(a->lan_remote_pos, d, a->lan_remote_pos);
					{
						float df = facing - a->lan_remote_facing;
						while (df > 3.14159265f) df -= 6.28318530718f;
						while (df < -3.14159265f) df += 6.28318530718f;
						a->lan_remote_facing += df * k;
					}
				}
			} else {
				glm_vec3_copy(pos, a->lan_remote_pos);
				a->lan_remote_facing = facing;
			}
			a->lan_remote_render = true;
		} else {
			a->lan_remote_render = false;
		}
	} else {
		a->lan_remote_render = false;
	}

	a->sim_time += dt;
	app_draw(a);
	if (!a->headless)
		window_swap(&a->window);
	input_end_frame(&a->input);
}

static void app_tick(struct app *a, float dt)
{
	window_poll(&a->window, dt);
	if (a->window.fb_width != a->renderer.width || a->window.fb_height != a->renderer.height) {
		renderer_resize(&a->renderer, a->window.fb_width, a->window.fb_height);
		a->camera.aspect = (float)a->window.fb_width / (float)a->window.fb_height;
	}

	if (a->intro_active) {
		if (a->input.captured) window_capture(&a->window, false);
		intro_tick(&a->intro, dt);
		if (input_any_pressed(&a->input)) {
			audio_play(&a->audio, SFX_MENU_SELECT);
			if (intro_skip(&a->intro)) {
				a->intro_active = false;
				a->match.screen = SCREEN_MENU;
				a->menu_page = MENU_HOME;
				a->menu_index = 0;
				a->menu_time = 0.0f;
			}
		}
		a->sim_time += dt;
		app_draw(a);
		if (!a->headless)
			window_swap(&a->window);
		input_end_frame(&a->input);
		return;
	}

	lan_session_poll(&a->lan, dt);
	app_lan_process_events(a);
	if (a->match.screen != SCREEN_MENU && a->lan.phase == LAN_PHASE_PLAYING) {
		app_lan_play_tick(a, dt);
		return;
	}

	if (a->match.screen == SCREEN_MENU) {
		if (a->input.captured) window_capture(&a->window, false);
		a->menu_time += dt;
		if (a->menu_page == MENU_LAN && a->lan_screen == LAN_SCREEN_JOIN)
			app_lan_discovery_poll(a, dt);
		app_menu_update(a);
		lan_session_poll(&a->lan, 0.0f);
		app_lan_process_events(a);
		if (a->match.screen != SCREEN_MENU && a->lan.phase == LAN_PHASE_PLAYING) {
			app_lan_discovery_close(a);
			app_lan_play_tick(a, dt);
			return;
		}
		app_update(a, dt, false);
		a->sim_time += dt;
		app_draw(a);
		window_swap(&a->window);
		input_end_frame(&a->input);
		return;
	}

	if (input_pressed(&a->input, KEY_TAB)) window_capture(&a->window, !a->input.captured);
	if (a->input.captured && a->match.screen == SCREEN_PLAYING) {
		a->camera.yaw -= a->input.mouse_dx * MOUSE_SENS;
		a->camera.pitch -= a->input.mouse_dy * MOUSE_SENS;
		camera_update(&a->camera);
	}
	if (input_pressed(&a->input, KEY_ESCAPE)) {
		a->match.screen = SCREEN_MENU; a->menu_page = MENU_HOME; a->menu_index = 0;
		a->menu_time = 0.0f;
		window_capture(&a->window, false);
	}
	if (input_pressed(&a->input, KEY_R)) {
		if (a->match.screen == SCREEN_ROUND_OVER) app_start_round(a);
		else if (a->match.screen == SCREEN_MATCH_OVER) {
			match_init(&a->match);
			actor_spawn_player(a, &a->krisp, (enum char_kind)a->player_char);
			for (int i = 0; i < MAX_BOTS; i++) { actor_spawn_bot(a, &a->bots[i], (enum char_kind)a->bot_char, i); a->bots[i].ai_level = a->bot_ai_level; a->bots[i].alive = (i < a->bot_count); }
			a->match.screen = SCREEN_MENU; a->menu_page = MENU_HOME; a->menu_index = 0;
			a->menu_time = 0.0f; window_capture(&a->window, false);
		} else if (a->match.screen == SCREEN_PLAYING) {
			match_reset_round(a);
		}
	}
	if (input_pressed(&a->input, KEY_SPACE)) a->jump_pending = true;
	{
		bool jump = a->jump_pending; a->jump_pending = false; app_update(a, dt, jump);
	}
	a->sim_time += dt;
	app_draw(a);
	window_swap(&a->window);
	input_end_frame(&a->input);
}

static void app_audio_sync(struct app *a)
{
	enum music_id want = MUSIC_MENU;
	if (!a || !a->audio.enabled)
		return;
	if (a->match.screen == SCREEN_PLAYING || a->match.screen == SCREEN_ROUND_OVER || a->match.screen == SCREEN_MATCH_OVER)
		want = MUSIC_FIGHT;
	else
		want = MUSIC_MENU;
	audio_music_set(&a->audio, want);

	if (a->prev_screen != a->match.screen) {
		if (a->match.screen == SCREEN_ROUND_OVER)
			audio_play(&a->audio, a->match.player_won_round ? SFX_ROUND_WIN : SFX_ROUND_LOSE);
		else if (a->match.screen == SCREEN_MATCH_OVER)
			audio_play(&a->audio, a->match.player_won_match ? SFX_ROUND_WIN : SFX_ROUND_LOSE);
		else if (a->match.screen == SCREEN_PLAYING && a->prev_screen != SCREEN_PLAYING)
			audio_play_cooldown(&a->audio, SFX_MENU_SELECT, 0.1f);
		a->prev_screen = a->match.screen;
	}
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
		if (dt > (float)MAX_FRAME_DT) dt = (float)MAX_FRAME_DT;
		fps_accum += now - frame_start; frame_start = now; fps_frames++;
		if (fps_accum >= 0.25) { a->fps = (float)((double)fps_frames / fps_accum); fps_accum = 0.0; fps_frames = 0; }
		app_audio_sync(a);
		audio_update(&a->audio, dt);
		a->accum += dt;
		while (a->accum >= FIXED_DT && steps < MAX_STEPS) {
			app_tick(a, (float)FIXED_DT);
			a->accum -= FIXED_DT; a->frame++; steps++;
			if (max_frames > 0 && a->frame >= max_frames) return;
		}
		if (steps == 0) { app_tick(a, dt); a->frame++; if (max_frames > 0 && a->frame >= max_frames) return; }
	}
}

static void app_run_headless(struct app *a, long max_frames)
{
	long limit = max_frames > 0 ? max_frames : 600;
	for (long i = 0; i < limit; i++) { app_update(a, (float)FIXED_DT, false); a->sim_time += FIXED_DT; a->frame = i + 1; }
	log_info("headless: %ld frames, %.3f s simulated", limit, a->sim_time);
}

void app_run(struct app *a, long max_frames)
{
	if (a->headless) app_run_headless(a, max_frames);
	else app_run_window(a, max_frames);
}

void app_shutdown(struct app *a)
{
	app_lan_discovery_close(a);
	lan_session_shutdown(&a->lan);
	audio_shutdown(&a->audio);
	model_free(&a->player_model);
	debug_text_shutdown(&a->text);
	if (!a->headless) { renderer_shutdown(&a->renderer); window_shutdown(&a->window); }
}
