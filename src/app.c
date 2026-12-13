#include <math.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"
#include "core/time.h"

static void dummy_init(struct app *a)
{
	a->dummy.pos[0] = DUMMY_POS_X;
	a->dummy.pos[1] = DUMMY_POS_Y;
	a->dummy.pos[2] = DUMMY_POS_Z;
	glm_vec3_zero(a->dummy.vel);
	a->dummy.facing = DUMMY_FACING;
	a->dummy.health = DUMMY_MAX_HEALTH;
	a->dummy.max_health = DUMMY_MAX_HEALTH;
	a->dummy.alive = true;
	a->dummy.hit_flash = 0.0f;
	a->dummy.respawn_timer = 0.0f;
	a->dummy.anim_time = 0.0f;
}

static void app_respawn(struct app *a)
{
	player_init(&a->player, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z });
	a->cam_target[0] = a->player.pos[0];
	a->cam_target[1] = a->player.pos[1] + CAM_TARGET_HEIGHT;
	a->cam_target[2] = a->player.pos[2];
	a->cam_lean = 0.0f;
	a->goal_reached = false;
	a->player_facing = PLAYER_START_FACING;
	a->player_anim_time = 0.0f;
	a->cam_dist = CAM_DISTANCE;
	a->jump_pending = false;
	a->round_over = false;
	a->player_won = false;
	a->round_over_timer = 0.0f;
	a->robot_rescue_used = false;
	a->robot_rescue_timer = 0.0f;
	a->dummy_punch_cooldown = 0.0f;
	a->dummy_punch_anim_timer = 0.0f;
	a->dummy_punch_combo_step = 0;
	dummy_init(a);
	a->laser_tick_timer = 0.0f;
	a->laser_beam_timer = 0.0f;
	a->laser_energy = LASER_MAX_ENERGY;
	a->laser_beam_active = false;
	a->laser_locked = false;
	a->flash_fx_timer = 0.0f;
	glm_vec3_zero(a->flash_fx_start);
	glm_vec3_zero(a->flash_fx_end);
	glm_vec3_zero(a->flash_fx_dir);
}

static void robot_world_pos(const struct app *a, vec3 out)
{
	float bob = sinf((float)a->sim_time * ROBOT_BOB_SPEED) * ROBOT_BOB_AMP;
	float fy = a->player_facing;
	/* forward in world space matches facing = atan2(vx,vz) */
	vec3 fwd = { sinf(fy), 0.0f, cosf(fy) };
	vec3 right = { cosf(fy), 0.0f, -sinf(fy) };

	out[0] = a->player.pos[0] + right[0] * ROBOT_OFFSET_X + fwd[0] * ROBOT_OFFSET_Z;
	out[1] = a->player.pos[1] + ROBOT_OFFSET_Y + bob;
	out[2] = a->player.pos[2] + right[2] * ROBOT_OFFSET_X + fwd[2] * ROBOT_OFFSET_Z;
}

static void dummy_target_center(const struct dummy_target *d, vec3 out)
{
	out[0] = d->pos[0];
	out[1] = d->pos[1] + PLAYER_HEIGHT * 0.6f;
	out[2] = d->pos[2];
}

static bool punch_hits_sphere(vec3 center, float radius, vec3 target, float target_radius)
{
	vec3 d;
	float r;

	glm_vec3_sub(target, center, d);
	r = radius + target_radius;
	return glm_vec3_dot(d, d) <= r * r;
}

static void dummy_apply_knockback(struct dummy_target *d, vec3 dir, float strength, float upward)
{
	d->vel[0] += dir[0] * strength;
	d->vel[1] += upward;
	d->vel[2] += dir[2] * strength;
}

static void dummy_update_physics(struct dummy_target *d, const struct level *lvl, float dt)
{
	int i;
	bool grounded = false;
	const float radius = PLAYER_RADIUS;
	const float height = PLAYER_HEIGHT;

	d->vel[1] -= GRAVITY * dt;
	if (d->vel[1] < TERMINAL_VEL)
		d->vel[1] = TERMINAL_VEL;

	/* X */
	d->pos[0] += d->vel[0] * dt;
	for (i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (d->pos[1] + height <= b->min[1] || d->pos[1] >= b->max[1]) continue;
		if (d->pos[2] + radius <= b->min[2] || d->pos[2] - radius >= b->max[2]) continue;
		if (d->pos[0] + radius <= b->min[0] || d->pos[0] - radius >= b->max[0]) continue;
		if (d->vel[0] > 0.0f) d->pos[0] = b->min[0] - radius;
		else if (d->vel[0] < 0.0f) d->pos[0] = b->max[0] + radius;
		d->vel[0] = 0.0f;
	}
	/* Z */
	d->pos[2] += d->vel[2] * dt;
	for (i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (d->pos[1] + height <= b->min[1] || d->pos[1] >= b->max[1]) continue;
		if (d->pos[0] + radius <= b->min[0] || d->pos[0] - radius >= b->max[0]) continue;
		if (d->pos[2] + radius <= b->min[2] || d->pos[2] - radius >= b->max[2]) continue;
		if (d->vel[2] > 0.0f) d->pos[2] = b->min[2] - radius;
		else if (d->vel[2] < 0.0f) d->pos[2] = b->max[2] + radius;
		d->vel[2] = 0.0f;
	}
	/* Y */
	d->pos[1] += d->vel[1] * dt;
	for (i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (d->pos[0] + radius <= b->min[0] || d->pos[0] - radius >= b->max[0]) continue;
		if (d->pos[2] + radius <= b->min[2] || d->pos[2] - radius >= b->max[2]) continue;
		if (d->pos[1] + height <= b->min[1] || d->pos[1] >= b->max[1]) continue;
		if (d->vel[1] > 0.0f) {
			d->pos[1] = b->min[1] - height;
			d->vel[1] = 0.0f;
		} else {
			d->pos[1] = b->max[1];
			d->vel[1] = 0.0f;
			grounded = true;
		}
	}

	/* Friction / damping */
	{
		float damp = grounded ? 10.0f : 1.5f;
		float k = expf(-damp * dt);
		d->vel[0] *= k;
		d->vel[2] *= k;
		if (fabsf(d->vel[0]) < 0.05f) d->vel[0] = 0.0f;
		if (fabsf(d->vel[2]) < 0.05f) d->vel[2] = 0.0f;
	}

	/* Fell off world: dies */
	if (d->pos[1] < RESPAWN_Y) {
		d->health = 0.0f;
		d->alive = false;
		d->respawn_timer = 0.0f;
		glm_vec3_zero(d->vel);
	}
}

static void punch_try(struct app *a)
{
	vec3 forward;
	vec3 center;
	vec3 punch_pos;
	vec3 target;

	if (a->punch_cooldown > 0.0f)
		return;

	forward[0] = -sinf(a->camera.yaw);
	forward[1] = 0.0f;
	forward[2] = -cosf(a->camera.yaw);
	glm_vec3_normalize(forward);

	center[0] = a->player.pos[0];
	center[1] = a->player.pos[1] + a->player.height * 0.6f;
	center[2] = a->player.pos[2];
	glm_vec3_scale(forward, PUNCH_RANGE, punch_pos);
	glm_vec3_add(center, punch_pos, punch_pos);

	if (a->punch_combo_timer <= 0.0f)
		a->punch_combo_step = 0;
	else
		a->punch_combo_step = (a->punch_combo_step + 1) % 3;
	a->punch_combo_timer = PUNCH_COMBO_WINDOW;
	a->punch_cooldown = PUNCH_COOLDOWN;
	a->punch_anim_timer = PUNCH_ANIM_TIME;
	glm_vec3_copy(punch_pos, a->punch_hit_pos);

	/* Hit dummy (small hitbox). Prepared for future projectile reflection checks. */
	if (a->dummy.alive) {
		dummy_target_center(&a->dummy, target);
		if (punch_hits_sphere(punch_pos, PUNCH_RADIUS, target, a->player.radius)) {
			vec3 kb = { forward[0], 0.0f, forward[2] };
			if (glm_vec3_norm2(kb) < 0.0001f) {
				kb[0] = 0.0f; kb[2] = -1.0f;
			}
			glm_vec3_normalize(kb);
			dummy_apply_knockback(&a->dummy, kb, PUNCH_KNOCKBACK, PUNCH_UPWARD);
			a->dummy.hit_flash = DUMMY_HIT_FLASH_TIME;
		}
	}
}

static void laser_update(struct app *a, float dt)
{
	vec3 robot;
	vec3 target;
	vec3 to;
	vec3 dir;
	float dist;
	float hit;
	bool using_laser = false;

	if (!a->laser_locked) {
		/* Regenerate when not using. */
		a->laser_energy += LASER_REGEN_RATE * dt;
		if (a->laser_energy > LASER_MAX_ENERGY)
			a->laser_energy = LASER_MAX_ENERGY;
		return;
	}
	if (a->laser_energy <= 0.0f) {
		a->laser_locked = false;
		a->laser_tick_timer = 0.0f;
		return;
	}
	if (!a->dummy.alive) {
		a->laser_locked = false;
		a->laser_tick_timer = 0.0f;
		a->laser_energy += LASER_REGEN_RATE * dt;
		if (a->laser_energy > LASER_MAX_ENERGY)
			a->laser_energy = LASER_MAX_ENERGY;
		return;
	}

	robot_world_pos(a, robot);
	robot[1] += LASER_MUZZLE_OFFSET_Y;
	dummy_target_center(&a->dummy, target);

	glm_vec3_sub(target, robot, to);
	dist = sqrtf(glm_vec3_dot(to, to));
	if (dist > LASER_RANGE || dist < 0.0001f) {
		/* Turn off only when too far away / invalid. */
		a->laser_locked = false;
		a->laser_tick_timer = 0.0f;
		a->laser_energy += LASER_REGEN_RATE * dt;
		if (a->laser_energy > LASER_MAX_ENERGY)
			a->laser_energy = LASER_MAX_ENERGY;
		return;
	}

	glm_vec3_scale(to, 1.0f / dist, dir);
	hit = level_ray_distance(&a->level, robot, dir, dist, 0.0f);

	glm_vec3_copy(robot, a->laser_beam_start);
	if (hit < dist - 0.05f) {
		/* Slab/wall blocks the beam: stop at hit point, no effect. */
		vec3 hitp;

		glm_vec3_scale(dir, hit, hitp);
		glm_vec3_add(robot, hitp, a->laser_beam_end);
		a->laser_beam_timer = LASER_BEAM_TIME;
		a->laser_beam_active = true;
		a->laser_tick_timer = 0.0f;
		/* Blocked = not using; regenerate. */
		a->laser_energy += LASER_REGEN_RATE * dt;
		if (a->laser_energy > LASER_MAX_ENERGY)
			a->laser_energy = LASER_MAX_ENERGY;
		return;
	}

	/* Locked on target. */
	glm_vec3_copy(target, a->laser_beam_end);
	a->laser_beam_timer = LASER_BEAM_TIME;
	a->laser_beam_active = true;
	using_laser = true;

	if (using_laser) {
		a->laser_energy -= LASER_DRAIN_RATE * dt;
		if (a->laser_energy <= 0.0f) {
			a->laser_energy = 0.0f;
			a->laser_locked = false;
			a->laser_tick_timer = 0.0f;
			return;
		}
	}

	a->laser_tick_timer += dt;
	while (a->laser_tick_timer >= LASER_TICK_INTERVAL) {
		a->laser_tick_timer -= LASER_TICK_INTERVAL;

		a->dummy.health -= LASER_DAMAGE_PER_TICK;
		a->dummy.hit_flash = DUMMY_HIT_FLASH_TIME;
		if (a->dummy.health <= 0.0f) {
			a->dummy.health = 0.0f;
			a->dummy.alive = false;
			a->dummy.respawn_timer = 0.0f;
			a->laser_locked = false;
			a->laser_tick_timer = 0.0f;
			a->round_over = true;
			a->player_won = true;
			break;
		}

		a->player.health += LASER_SELF_HEAL_PER_TICK;
		if (a->player.health > a->player.max_health)
			a->player.health = a->player.max_health;
	}
}

static void camera_follow(struct app *a, float dt)
{
	vec3 target;
	vec3 back;
	float k = 1.0f - expf(-CAM_SMOOTH * dt);
	float want = CAM_DISTANCE;
	float rate, kd;

	target[0] = a->player.pos[0];
	target[1] = a->player.pos[1] + CAM_TARGET_HEIGHT + a->cam_lean;
	target[2] = a->player.pos[2];

	for (int i = 0; i < 3; i++)
		a->cam_target[i] += (target[i] - a->cam_target[i]) * k;

	/* Camera sits behind the target; pull it in if a platform is in the way. */
	glm_vec3_negate_to(a->camera.forward, back);
	{
		float hit = level_ray_distance(&a->level, a->cam_target, back,
					       CAM_DISTANCE, CAM_COLLIDE_PAD);

		if (hit < CAM_DISTANCE)
			want = hit - CAM_COLLIDE_PAD * 0.5f;
		if (want < CAM_MIN_DIST)
			want = CAM_MIN_DIST;
	}

	/* Snap in quickly when blocked, ease back out once clear. */
	rate = want < a->cam_dist ? CAM_ZOOM_IN_SPEED : CAM_ZOOM_OUT_SPEED;
	kd = 1.0f - expf(-rate * dt);
	a->cam_dist += (want - a->cam_dist) * kd;

	glm_vec3_scale(back, a->cam_dist, back);
	glm_vec3_add(a->cam_target, back, a->camera.pos);
}

static void app_update(struct app *a, float dt, bool jump)
{
	float speed;

	if (a->round_over) {
		a->round_over_timer += dt;
		a->laser_locked = false;
		a->laser_beam_active = false;
		camera_follow(a, dt);
		return;
	}

	player_update(&a->player, &a->level, &a->input, jump, a->camera.yaw, dt);

	/* Flash FX + rule: if you/opponent flashed, laser stops. */
	if (a->player.flash_triggered) {
		a->flash_fx_timer = FLASH_FX_DURATION;
		glm_vec3_copy(a->player.flash_start, a->flash_fx_start);
		glm_vec3_copy(a->player.flash_end, a->flash_fx_end);
		glm_vec3_sub(a->flash_fx_end, a->flash_fx_start, a->flash_fx_dir);
		a->laser_locked = false;
		a->laser_tick_timer = 0.0f;
		a->laser_beam_active = false;
		a->laser_beam_timer = 0.0f;
	}
	if (a->flash_fx_timer > 0.0f) {
		a->flash_fx_timer -= dt;
		if (a->flash_fx_timer < 0.0f)
			a->flash_fx_timer = 0.0f;
	}
	if (a->robot_rescue_timer > 0.0f) {
		a->robot_rescue_timer -= dt;
		if (a->robot_rescue_timer < 0.0f)
			a->robot_rescue_timer = 0.0f;
	}

	/* Fall: robot rescues Krisp once per game, otherwise player dies. */
	if (a->player.pos[1] < RESPAWN_Y) {
		if (!a->robot_rescue_used && !a->round_over) {
			a->robot_rescue_used = true;
			a->robot_rescue_timer = ROBOT_RESCUE_TIME;
			a->player.pos[0] = SPAWN_X;
			a->player.pos[1] = ROBOT_RESCUE_Y;
			a->player.pos[2] = SPAWN_Z;
			glm_vec3_zero(a->player.vel);
			a->player.grounded = false;
			a->player.ledge_hanging = false;
			a->player.ledge_climbing = false;
		} else if (!a->round_over) {
			a->player.health = 0.0f;
			a->round_over = true;
			a->player_won = false;
		}
	}

	/* Goal detection: last platform is the golden goal. */
	if (!a->goal_reached && a->level.count > 0) {
		const struct box *g = &a->level.boxes[a->level.count - 1];
		if (a->player.grounded &&
		    a->player.pos[0] >= g->min[0] && a->player.pos[0] <= g->max[0] &&
		    a->player.pos[2] >= g->min[2] && a->player.pos[2] <= g->max[2] &&
		    a->player.pos[1] >= g->max[1] - 0.05f &&
		    a->player.pos[1] <= g->max[1] + 1.0f) {
			a->goal_reached = true;
			log_info("goal reached at t=%.2f", a->sim_time);
		}
	}

	/* Camera lean: subtle vertical bob when moving (avoids angle-wrap flicker). */
	float speed_horiz = sqrtf(a->player.vel[0] * a->player.vel[0] + a->player.vel[2] * a->player.vel[2]);
	if (a->player.grounded && speed_horiz > 0.3f) {
		float target = speed_horiz * 0.01f;
		if (target > 0.10f) target = 0.10f;
		float k = 1.0f - expf(-6.0f * dt);
		a->cam_lean += (target - a->cam_lean) * k;
	} else {
		float k = 1.0f - expf(-4.0f * dt);
		a->cam_lean += (0.0f - a->cam_lean) * k;
	}

	camera_follow(a, dt);
	{
		/* camera.fov is in radians; flash gives a quick FOV punch. */
		float target_fov = glm_rad(CAMERA_FOV);
		if (a->flash_fx_timer > 0.0f)
			target_fov += glm_rad(FLASH_FOV_PULSE) * (a->flash_fx_timer / FLASH_FX_DURATION);
		{
			float k = 1.0f - expf(-FOV_LERP_SPEED * dt);
			a->camera.fov += (target_fov - a->camera.fov) * k;
		}
	}
	speed = sqrtf(a->player.vel[0] * a->player.vel[0] + a->player.vel[2] * a->player.vel[2]);
	if (a->player.ledge_hanging || a->player.ledge_climbing) {
		/* Face the wall (ledge_normal points away from wall). */
		a->player_facing = atan2f(-a->player.ledge_normal[0], -a->player.ledge_normal[2]);
	} else if (speed > 0.2f) {
		a->player_facing = atan2f(a->player.vel[0], a->player.vel[2]);
	}
	/* Animation playback: speed-driven so the run cycle tracks movement. */
	{
		float anim_rate;

		if (a->player.grounded && speed > 0.3f)
			anim_rate = PLAYER_ANIM_RUN_SPEED * (speed / RUN_SPEED);
		else
			anim_rate = PLAYER_ANIM_IDLE_SPEED;
		if (anim_rate < 0.05f) anim_rate = 0.05f;
		if (anim_rate > PLAYER_ANIM_MAX_RATE) anim_rate = PLAYER_ANIM_MAX_RATE;
		a->player_anim_time += dt * anim_rate;
	}

	/* Punch (LMB melee combo, no damage, knockback) */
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
	if (a->input.captured && input_mouse_pressed(&a->input, MOUSE_LEFT))
		punch_try(a);

	/* Dummy update */
	if (a->dummy.alive) {
		a->dummy.anim_time += dt * 0.8f;
		if (a->dummy.hit_flash > 0.0f) {
			a->dummy.hit_flash -= dt;
			if (a->dummy.hit_flash < 0.0f)
				a->dummy.hit_flash = 0.0f;
		}
		if (a->dummy_punch_cooldown > 0.0f) {
			a->dummy_punch_cooldown -= dt;
			if (a->dummy_punch_cooldown < 0.0f)
				a->dummy_punch_cooldown = 0.0f;
		}
		if (a->dummy_punch_anim_timer > 0.0f) {
			a->dummy_punch_anim_timer -= dt;
			if (a->dummy_punch_anim_timer < 0.0f)
				a->dummy_punch_anim_timer = 0.0f;
		}
		dummy_update_physics(&a->dummy, &a->level, dt);

		/* Dummy punches player when close. */
		{
			vec3 to_player;
			float dist;
			glm_vec3_sub(a->player.pos, a->dummy.pos, to_player);
			to_player[1] = 0.0f;
			dist = sqrtf(glm_vec3_dot(to_player, to_player));
			if (dist > 0.0001f)
				a->dummy.facing = atan2f(to_player[0], to_player[2]);
			if (dist < DUMMY_PUNCH_RANGE && a->dummy_punch_cooldown <= 0.0f && !a->round_over) {
				vec3 dir = { to_player[0], 0.0f, to_player[2] };
				if (dist > 0.0001f)
					glm_vec3_scale(dir, 1.0f / dist, dir);
				else { dir[0] = 0.0f; dir[2] = 1.0f; }
				a->dummy_punch_cooldown = DUMMY_PUNCH_COOLDOWN;
				a->dummy_punch_anim_timer = DUMMY_PUNCH_ANIM_TIME;
				a->dummy_punch_combo_step = (a->dummy_punch_combo_step + 1) % 3;
				a->player.health -= DUMMY_PUNCH_DAMAGE;
				if (a->player.health < 0.0f) a->player.health = 0.0f;
				a->player.vel[0] += dir[0] * DUMMY_PUNCH_KNOCKBACK;
				a->player.vel[1] = DUMMY_PUNCH_UPWARD;
				a->player.vel[2] += dir[2] * DUMMY_PUNCH_KNOCKBACK;
				a->player.grounded = false;
				if (a->player.health <= 0.0f) {
					a->round_over = true;
					a->player_won = false;
				}
			}
		}

		if (!a->dummy.alive && !a->round_over) {
			a->round_over = true;
			a->player_won = true;
		}
	} else {
		/* No respawn during round-over flow; dummy stays dead. */
		if (!a->round_over) {
			a->round_over = true;
			a->player_won = true;
		}
	}

	/* Laser (press E to toggle lock-on; turns off when too far away/energy empty) */
	if (input_pressed(&a->input, KEY_E)) {
		if (a->laser_locked) {
			a->laser_locked = false;
			a->laser_tick_timer = 0.0f;
		} else if (a->laser_energy > 0.0f) {
			a->laser_locked = true;
			a->laser_tick_timer = 0.0f;
		}
	}
	if (a->laser_beam_timer > 0.0f) {
		a->laser_beam_timer -= dt;
		if (a->laser_beam_timer <= 0.0f) {
			a->laser_beam_timer = 0.0f;
			a->laser_beam_active = false;
		}
	}
	laser_update(a, dt);

	a->sim_time += dt;
}

static void app_draw_level(struct app *a)
{
	for (int i = 0; i < a->level.count; i++) {
		const struct box *b = &a->level.boxes[i];
		vec3 center, half, tint;

		for (int k = 0; k < 3; k++) {
			center[k] = (b->min[k] + b->max[k]) * 0.5f;
			half[k] = (b->max[k] - b->min[k]) * 0.5f;
		}

		if (i == 0) {
			tint[0] = 0.55f;
			tint[1] = 0.8f;
			tint[2] = 0.55f;
		} else if (i == a->level.count - 1) {
			tint[0] = 0.95f;
			tint[1] = 0.82f;
			tint[2] = 0.25f; /* goal */
		} else {
			tint[0] = 0.85f;
			tint[1] = 0.75f;
			tint[2] = 0.55f;
		}
		renderer_box(&a->renderer, center, half, tint);
	}
}

static bool world_to_screen(const struct app *a, vec3 world, float *sx, float *sy)
{
	mat4 view, proj, vp;
	vec4 in = { world[0], world[1], world[2], 1.0f };
	vec4 clip;

	camera_view(&a->camera, view);
	camera_projection(&a->camera, proj);
	glm_mat4_mul(proj, view, vp);
	glm_mat4_mulv(vp, in, clip);
	if (clip[3] <= 0.001f)
		return false;
	*sx = (clip[0] / clip[3] * 0.5f + 0.5f) * (float)a->renderer.width;
	*sy = (1.0f - (clip[1] / clip[3] * 0.5f + 0.5f)) * (float)a->renderer.height;
	return *sx >= -200.0f && *sx <= (float)a->renderer.width + 200.0f &&
	       *sy >= -200.0f && *sy <= (float)a->renderer.height + 200.0f;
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

static void draw_flash_fx(struct app *a)
{
	vec3 dir, mid, p;
	float len;
	float tnorm;
	int i;

	if (a->flash_fx_timer <= 0.0f)
		return;
	tnorm = a->flash_fx_timer / FLASH_FX_DURATION;
	if (tnorm < 0.0f) tnorm = 0.0f;
	if (tnorm > 1.0f) tnorm = 1.0f;

	glm_vec3_sub(a->flash_fx_end, a->flash_fx_start, dir);
	len = glm_vec3_norm(dir);
	if (len < 0.001f)
		return;
	glm_vec3_scale(dir, 1.0f / len, dir);
	glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, 0.5f, mid);
	mid[1] += a->player.height * 0.5f;

	renderer_fx_begin(&a->renderer, &a->camera);

	/* Speed streak */
	for (i = 0; i <= 16; i++) {
		float t = (float)i / 16.0f;
		vec4 c = { 0.35f, 0.95f, 1.0f, 0.18f * tnorm };

		glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, t, p);
		p[1] += a->player.height * 0.5f;
		renderer_fx_box(&a->renderer, p,
				(vec3){ 0.18f, 0.18f, 0.18f }, c);
	}
	/* Core streak */
	for (i = 0; i <= 16; i++) {
		float t = (float)i / 16.0f;
		vec4 c = { 0.75f, 1.0f, 1.0f, 0.35f * tnorm };

		glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, t, p);
		p[1] += a->player.height * 0.5f;
		renderer_fx_box(&a->renderer, p,
				(vec3){ 0.07f, 0.07f, 0.07f }, c);
	}

	/* Afterimage ghosts (simple glowing silhouettes) */
	for (i = 1; i <= 3; i++) {
		float t = (float)i / 4.0f;
		float aalpha = (0.22f * tnorm) * (1.0f - t);
		vec4 c = { 0.25f, 0.85f, 1.0f, aalpha };
		vec4 c2 = { 0.7f, 1.0f, 1.0f, aalpha * 0.7f };
		vec3 gp;

		glm_vec3_lerp(a->flash_fx_start, a->flash_fx_end, t, gp);
		/* body */
		renderer_fx_box(&a->renderer,
				(vec3){ gp[0], gp[1] + a->player.height * 0.45f, gp[2] },
				(vec3){ 0.22f, 0.45f, 0.18f }, c);
		/* head */
		renderer_fx_box(&a->renderer,
				(vec3){ gp[0], gp[1] + a->player.height * 0.92f, gp[2] },
				(vec3){ 0.16f, 0.16f, 0.16f }, c2);
	}

	/* Start/end burst */
	{
		vec4 burst = { 0.45f, 1.0f, 1.0f, 0.30f * tnorm };
		vec4 burst2 = { 0.8f, 1.0f, 1.0f, 0.45f * tnorm };
		vec3 s = { a->flash_fx_start[0], a->flash_fx_start[1] + a->player.height * 0.5f, a->flash_fx_start[2] };
		vec3 e = { a->flash_fx_end[0], a->flash_fx_end[1] + a->player.height * 0.5f, a->flash_fx_end[2] };
		renderer_fx_box(&a->renderer, s, (vec3){ 0.35f, 0.55f, 0.35f }, burst);
		renderer_fx_box(&a->renderer, s, (vec3){ 0.12f, 0.20f, 0.12f }, burst2);
		renderer_fx_box(&a->renderer, e, (vec3){ 0.35f, 0.55f, 0.35f }, burst);
		renderer_fx_box(&a->renderer, e, (vec3){ 0.12f, 0.20f, 0.12f }, burst2);
	}

	renderer_fx_end(&a->renderer);
}

static void draw_robot(struct app *a)
{
	vec3 pos;
	float pulse;

	robot_world_pos(a, pos);
	pulse = 0.85f + 0.15f * sinf((float)a->sim_time * 8.0f);

	/* body */
	renderer_box(&a->renderer, pos,
		     (vec3){ ROBOT_BODY_SCALE * 0.5f, ROBOT_BODY_SCALE * 0.35f, ROBOT_BODY_SCALE * 0.5f },
		     (vec3){ 0.35f * pulse, 0.75f * pulse, 0.95f });
	/* eye */
	{
		vec3 eye = { pos[0], pos[1], pos[2] + ROBOT_BODY_SCALE * 0.25f };
		renderer_box(&a->renderer, eye,
			     (vec3){ ROBOT_EYE_SCALE * 0.5f, ROBOT_EYE_SCALE * 0.5f, ROBOT_EYE_SCALE * 0.2f },
			     (vec3){ 1.0f, 0.25f, 0.25f });
	}
	/* antenna */
	{
		vec3 ant = { pos[0], pos[1] + ROBOT_BODY_SCALE * 0.45f, pos[2] };
		renderer_box(&a->renderer, ant,
			     (vec3){ 0.015f, 0.07f, 0.015f },
			     (vec3){ 0.9f, 0.9f, 0.9f });
	}
}

static void draw_laser_beam(struct app *a)
{
	vec3 dir, p;
	float len;
	int i;
	const int steps = 18;
	float pulse;

	if (!a->laser_beam_active)
		return;
	glm_vec3_sub(a->laser_beam_end, a->laser_beam_start, dir);
	len = glm_vec3_norm(dir);
	if (len < 0.001f)
		return;
	pulse = 0.85f + 0.15f * sinf((float)a->sim_time * 18.0f);

	renderer_fx_begin(&a->renderer, &a->camera);
	/* Outer glow */
	for (i = 0; i <= steps; i++) {
		float t = (float)i / (float)steps;
		vec4 c = { 0.25f, 0.9f, 1.0f, 0.10f * pulse };

		glm_vec3_lerp(a->laser_beam_start, a->laser_beam_end, t, p);
		renderer_fx_box(&a->renderer, p,
				(vec3){ LASER_BEAM_THICKNESS * 4.5f, LASER_BEAM_THICKNESS * 4.5f, LASER_BEAM_THICKNESS * 4.5f },
				c);
	}
	/* Inner glow */
	for (i = 0; i <= steps; i++) {
		float t = (float)i / (float)steps;
		vec4 c = { 0.35f, 1.0f, 1.0f, 0.22f * pulse };

		glm_vec3_lerp(a->laser_beam_start, a->laser_beam_end, t, p);
		renderer_fx_box(&a->renderer, p,
				(vec3){ LASER_BEAM_THICKNESS * 2.2f, LASER_BEAM_THICKNESS * 2.2f, LASER_BEAM_THICKNESS * 2.2f },
				c);
	}
	/* Core */
	for (i = 0; i <= steps; i++) {
		float t = (float)i / (float)steps;
		vec4 c = { 0.85f, 1.0f, 1.0f, 0.75f };

		glm_vec3_lerp(a->laser_beam_start, a->laser_beam_end, t, p);
		renderer_fx_box(&a->renderer, p,
				(vec3){ LASER_BEAM_THICKNESS, LASER_BEAM_THICKNESS, LASER_BEAM_THICKNESS },
				c);
	}
	/* Muzzle/impact glow */
	{
		vec4 glow = { 0.45f, 1.0f, 1.0f, 0.35f * pulse };
		vec4 core = { 0.9f, 1.0f, 1.0f, 0.65f };
		renderer_fx_box(&a->renderer, a->laser_beam_start, (vec3){ 0.10f, 0.10f, 0.10f }, glow);
		renderer_fx_box(&a->renderer, a->laser_beam_start, (vec3){ 0.04f, 0.04f, 0.04f }, core);
		renderer_fx_box(&a->renderer, a->laser_beam_end, (vec3){ 0.14f, 0.14f, 0.14f }, glow);
		renderer_fx_box(&a->renderer, a->laser_beam_end, (vec3){ 0.05f, 0.05f, 0.05f }, core);
	}
	renderer_fx_end(&a->renderer);
}

static void draw_dummy_3d(struct app *a)
{
	if (!a->dummy.alive)
		return;

	if (a->player_model_loaded) {
		vec3 mpos;
		vec3 tint = { 0.85f, 0.45f, 0.45f };
		int anim = a->player_anim_idle >= 0 ? a->player_anim_idle : 0;
		float anim_time = a->dummy.anim_time;

		if (a->dummy_punch_anim_timer > 0.0f) {
			if (a->dummy_punch_combo_step == 1) anim = a->player_anim_punch2;
			else if (a->dummy_punch_combo_step == 2) anim = a->player_anim_punch3;
			else anim = a->player_anim_punch1;
			anim_time = DUMMY_PUNCH_ANIM_TIME - a->dummy_punch_anim_timer;
		} else {
			idle_look_anim(a, &anim, &anim_time);
		}
		if (a->dummy.hit_flash > 0.0f) {
			tint[0] = 1.0f;
			tint[1] = 0.25f;
			tint[2] = 0.25f;
		}
		glm_vec3_copy(a->dummy.pos, mpos);
		mpos[1] += PLAYER_MODEL_Y_OFFSET;
		model_draw_animated(&a->renderer, &a->player_model, mpos,
				    a->dummy.facing + PLAYER_MODEL_YAW_OFFSET,
				    a->player_model_scale, anim, anim_time, tint);
	} else {
		vec3 center = { a->dummy.pos[0], a->dummy.pos[1] + a->player.height * 0.5f, a->dummy.pos[2] };
		vec3 half = { a->player.radius, a->player.height * 0.5f, a->player.radius };
		vec3 tint = { 0.9f, 0.2f, 0.2f };
		renderer_box(&a->renderer, center, half, tint);
	}

}

static void draw_hud(struct app *a)
{
	float x = HUD_MARGIN;
	float y = HUD_MARGIN;
	float hp_ratio = a->player.max_health > 0.0f ? a->player.health / a->player.max_health : 0.0f;

	if (hp_ratio < 0.0f) hp_ratio = 0.0f;
	if (hp_ratio > 1.0f) hp_ratio = 1.0f;

	/* avatar panel */
	debug_text_rect(&a->text, x, y, HUD_AVATAR_SIZE, HUD_AVATAR_SIZE, 0.08f, 0.10f, 0.14f, 0.85f);
	debug_text_rect(&a->text, x + 4, y + 4, HUD_AVATAR_SIZE - 8, HUD_AVATAR_SIZE - 8, 0.18f, 0.35f, 0.45f, 0.9f);
	debug_text_add_color(&a->text, x + 18.0f, y + 18.0f, 40.0f, 0.95f, 0.95f, 0.95f, 1.0f, "K");
	debug_text_add_color(&a->text, x + 4.0f, y + HUD_AVATAR_SIZE + 6.0f, 20.0f, 0.9f, 0.95f, 1.0f, 0.95f, "%s", PLAYER_NAME);

	/* HP bar */
	{
		float bx = x + HUD_AVATAR_SIZE + 12.0f;
		float by = y + 8.0f;

		debug_text_add_color(&a->text, bx, by - 4.0f, 18.0f, 0.95f, 0.8f, 0.8f, 0.95f, "HP %.0f/%.0f", a->player.health, a->player.max_health);
		debug_text_rect(&a->text, bx, by + 18.0f, HUD_BAR_W, HUD_BAR_H, 0.15f, 0.08f, 0.08f, 0.9f);
		debug_text_rect(&a->text, bx, by + 18.0f, HUD_BAR_W * hp_ratio, HUD_BAR_H, 0.85f, 0.2f, 0.2f, 0.95f);
	}

	/* target info + overhead health bar/name */
	if (a->dummy.alive) {
		float sx, sy;
		vec3 head = { a->dummy.pos[0], a->dummy.pos[1] + a->player.height + 0.45f, a->dummy.pos[2] };

		debug_text_add_color(&a->text, HUD_MARGIN, y + HUD_AVATAR_SIZE + 30.0f, 18.0f,
				     1.0f, 0.6f, 0.6f, 0.95f, "Dummy HP: %.0f", a->dummy.health);
		if (world_to_screen(a, head, &sx, &sy)) {
			float w = 80.0f;
			float h = 8.0f;
			float ratio = a->dummy.max_health > 0.0f ? a->dummy.health / a->dummy.max_health : 0.0f;
			float bx = sx - w * 0.5f;
			float by = sy - 10.0f;
			float name_w = debug_text_measure(&a->text, 24.0f, DUMMY_NAME);

			debug_text_add_color(&a->text, sx - name_w * 0.5f, by - 28.0f, 24.0f,
					     0.0f, 0.0f, 0.0f, 1.0f, "%s", DUMMY_NAME);
			if (ratio < 0.0f) ratio = 0.0f;
			if (ratio > 1.0f) ratio = 1.0f;
			debug_text_rect(&a->text, bx - 1.0f, by - 1.0f, w + 2.0f, h + 2.0f, 0.05f, 0.05f, 0.05f, 0.85f);
			debug_text_rect(&a->text, bx, by, w, h, 0.35f, 0.1f, 0.1f, 0.9f);
			debug_text_rect(&a->text, bx, by, w * ratio, h, 0.2f, 0.9f, 0.25f, 0.95f);
		}
	} else {
		debug_text_add_color(&a->text, HUD_MARGIN, y + HUD_AVATAR_SIZE + 30.0f, 18.0f,
				     0.7f, 0.7f, 0.7f, 0.9f, "Dummy respawning...");
	}

	/* player name tag */
	{
		float sx, sy;
		vec3 head = { a->player.pos[0], a->player.pos[1] + a->player.height + 0.35f, a->player.pos[2] };
		if (world_to_screen(a, head, &sx, &sy)) {
			float name_w = debug_text_measure(&a->text, 24.0f, PLAYER_NAME);
			debug_text_add_color(&a->text, sx - name_w * 0.5f, sy - 12.0f, 24.0f,
					     0.0f, 0.0f, 0.0f, 1.0f, "%s", PLAYER_NAME);
		}
	}

	/* ability bar (bottom) */
	{
		int slots = ABILITY_BAR_SLOTS;
		float slot_w = 96.0f;
		float slot_h = 64.0f;
		float gap = 8.0f;
		float total_w = slots * slot_w + (slots - 1) * gap;
		float bar_x = ((float)a->renderer.width - total_w) * 0.5f;
		float bar_y = (float)a->renderer.height - slot_h - 20.0f;
		int i;

		for (i = 0; i < slots; i++) {
			float sx = bar_x + i * (slot_w + gap);
			float sy = bar_y;
			float bg = 0.10f + (i % 2) * 0.02f;
			debug_text_rect(&a->text, sx, sy, slot_w, slot_h, bg, bg, bg + 0.02f, 0.82f);
			debug_text_rect(&a->text, sx, sy, slot_w, 2.0f, 0.35f, 0.35f, 0.40f, 0.9f);

			if (i == 0) {
				/* Flash */
				float recharge = 0.0f;
				if (a->player.flash_charges < FLASH_MAX_CHARGES)
					recharge = a->player.flash_recharge_timer / FLASH_RECHARGE_TIME;
				if (recharge < 0.0f) recharge = 0.0f;
				if (recharge > 1.0f) recharge = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f, sy + 6.0f, 16.0f, 0.75f, 0.95f, 1.0f, 0.95f, "SHIFT");
				debug_text_add_color(&a->text, sx + 8.0f, sy + 24.0f, 18.0f, 1.0f, 1.0f, 1.0f, 0.95f, "FLASH");
				debug_text_add_color(&a->text, sx + 8.0f, sy + 44.0f, 14.0f, 0.8f, 0.9f, 1.0f, 0.95f, "%d/%d", a->player.flash_charges, FLASH_MAX_CHARGES);
				/* recharge bar */
				debug_text_rect(&a->text, sx + 44.0f, sy + 46.0f, 42.0f, 6.0f, 0.15f, 0.15f, 0.18f, 0.9f);
				if (a->player.flash_charges < FLASH_MAX_CHARGES)
					debug_text_rect(&a->text, sx + 44.0f, sy + 46.0f, 42.0f * recharge, 6.0f, 0.35f, 0.8f, 1.0f, 0.95f);
				else
					debug_text_rect(&a->text, sx + 44.0f, sy + 46.0f, 42.0f, 6.0f, 0.35f, 0.8f, 1.0f, 0.95f);
			} else if (i == 1) {
				/* Laser */
				float e = a->laser_energy / LASER_MAX_ENERGY;
				if (e < 0.0f) e = 0.0f;
				if (e > 1.0f) e = 1.0f;
				debug_text_add_color(&a->text, sx + 8.0f, sy + 6.0f, 16.0f, 1.0f, 0.8f, 0.8f, 0.95f, "E");
				debug_text_add_color(&a->text, sx + 8.0f, sy + 24.0f, 18.0f, 1.0f, 1.0f, 1.0f, 0.95f, "LASER");
				debug_text_add_color(&a->text, sx + 8.0f, sy + 44.0f, 14.0f, 0.9f, 0.9f, 0.9f, 0.95f, "%.0fs", a->laser_energy);
				debug_text_rect(&a->text, sx + 44.0f, sy + 46.0f, 42.0f, 6.0f, 0.15f, 0.15f, 0.18f, 0.9f);
				debug_text_rect(&a->text, sx + 44.0f, sy + 46.0f, 42.0f * e, 6.0f, 1.0f, 0.35f, 0.35f, 0.95f);
			} else {
				debug_text_add_color(&a->text, sx + 30.0f, sy + 24.0f, 16.0f, 0.45f, 0.45f, 0.45f, 0.7f, "-");
			}
		}
	}

	/* controls */
	debug_text_add(&a->text, HUD_MARGIN, (float)a->renderer.height - 108.0f, 18.0f,
		       "WASD move  Space jump  Shift flash  E laser  LMB punch  R respawn  Tab cursor  Esc quit");

	if (a->robot_rescue_timer > 0.0f) {
		const char *msg = "ROBOT RESCUE! (one time)";
		float w = debug_text_measure(&a->text, 28.0f, msg);
		debug_text_add_color(&a->text, ((float)a->renderer.width - w) * 0.5f, (float)a->renderer.height * 0.35f, 28.0f,
				     0.3f, 1.0f, 1.0f, 1.0f, "%s", msg);
	}

	if (a->round_over) {
		const char *title = a->player_won ? "ROUND FINISHED - YOU WIN!" : "ROUND FINISHED - YOU LOSE";
		const char *sub = "Press R to restart";
		float tw = debug_text_measure(&a->text, 36.0f, title);
		float sw = debug_text_measure(&a->text, 22.0f, sub);
		float cx = (float)a->renderer.width * 0.5f;
		float cy = (float)a->renderer.height * 0.42f;
		debug_text_rect(&a->text, cx - 260.0f, cy - 30.0f, 520.0f, 110.0f, 0.0f, 0.0f, 0.0f, 0.65f);
		debug_text_add_color(&a->text, cx - tw * 0.5f, cy, 36.0f,
				     a->player_won ? 0.3f : 1.0f, a->player_won ? 1.0f : 0.35f, 0.35f, 1.0f, "%s", title);
		debug_text_add_color(&a->text, cx - sw * 0.5f, cy + 44.0f, 22.0f, 0.95f, 0.95f, 0.95f, 0.95f, "%s", sub);
	}
}

static void app_draw(struct app *a)
{
	renderer_begin(&a->renderer, &a->camera);
	app_draw_level(a);

	/* Simple round shadow blob projected onto the surface below the player. */
	{
		float best_y = -1000.0f;
		bool found = false;
		for (int i = 0; i < a->level.count; i++) {
			const struct box *b = &a->level.boxes[i];
			if (a->player.pos[0] >= b->min[0] && a->player.pos[0] <= b->max[0] &&
			    a->player.pos[2] >= b->min[2] && a->player.pos[2] <= b->max[2] &&
			    b->max[1] <= a->player.pos[1] + 0.2f) {
				if (!found || b->max[1] > best_y) {
					best_y = b->max[1];
					found = true;
				}
			}
		}
		if (found) {
			float d = a->player.pos[1] - best_y;
			float s = 1.0f - d * 0.08f;
			if (s < 0.35f) s = 0.35f;
			{
				vec3 sc = { a->player.pos[0], best_y + 0.02f, a->player.pos[2] };

				renderer_disc(&a->renderer, sc, a->player.radius * s, (vec3){0.15f, 0.15f, 0.15f});
			}
		}
	}

	if (a->player_model_loaded) {
		float speed = sqrtf(a->player.vel[0] * a->player.vel[0] + a->player.vel[2] * a->player.vel[2]);
		int anim = a->player_anim_idle;
		float anim_time = a->player_anim_time;

		if (a->player.ledge_climbing) {
			anim = a->player_anim_ledge_climb;
		} else if (a->player.ledge_hanging) {
			anim = a->player_anim_ledge_idle;
		} else if (a->punch_anim_timer > 0.0f) {
			if (a->punch_combo_step == 1)
				anim = a->player_anim_punch2;
			else if (a->punch_combo_step == 2)
				anim = a->player_anim_punch3;
			else
				anim = a->player_anim_punch1;
			anim_time = (PUNCH_ANIM_TIME - a->punch_anim_timer);
		} else if (!a->player.grounded) {
			anim = a->player_anim_jump;
		} else if (speed > 0.3f) {
			anim = a->player_anim_run;
		} else {
			idle_look_anim(a, &anim, &anim_time);
		}
		if (anim < 0)
			anim = 0;
		{
			vec3 mpos;

			glm_vec3_copy(a->player.pos, mpos);
			mpos[1] += PLAYER_MODEL_Y_OFFSET;
			model_draw_animated(&a->renderer, &a->player_model, mpos,
					    a->player_facing + PLAYER_MODEL_YAW_OFFSET, a->player_model_scale,
					    anim, anim_time, (vec3){1.0f, 1.0f, 1.0f});
		}
	} else {
		vec3 center;
		vec3 half;
		vec3 tint;

		center[0] = a->player.pos[0];
		center[1] = a->player.pos[1] + a->player.height * 0.5f;
		center[2] = a->player.pos[2];
		half[0] = a->player.radius;
		half[1] = a->player.height * 0.5f;
		half[2] = a->player.radius;
		tint[0] = 1.0f;
		tint[1] = 0.45f;
		tint[2] = 0.2f;
		renderer_box(&a->renderer, center, half, tint);
	}

	draw_dummy_3d(a);
	draw_robot(a);
	draw_laser_beam(a);
	draw_flash_fx(a);

	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);
	draw_hud(a);
	if (a->goal_reached) {
		debug_text_add_color(&a->text, HUD_MARGIN, (float)a->renderer.height - 58.0f, 22.0f,
				     1.0f, 0.9f, 0.25f, 1.0f, "GOAL! You reached the golden platform.");
	}
	debug_text_add_color(&a->text, (float)a->renderer.width - 110.0f, HUD_MARGIN, 18.0f,
			     0.8f, 0.85f, 0.9f, 0.7f, "%.0f fps", a->fps);
	debug_text_end(&a->text);
}

int app_init(struct app *a, bool headless)
{
	memset(a, 0, sizeof(*a));
	a->headless = headless;

	level_init_test(&a->level);
	player_init(&a->player, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z });
	dummy_init(a);
	a->laser_tick_timer = 0.0f;
	a->laser_beam_timer = 0.0f;
	a->laser_energy = LASER_MAX_ENERGY;
	a->laser_beam_active = false;
	a->laser_locked = false;
	a->flash_fx_timer = 0.0f;
	glm_vec3_zero(a->flash_fx_start);
	glm_vec3_zero(a->flash_fx_end);
	glm_vec3_zero(a->flash_fx_dir);
	a->punch_cooldown = 0.0f;
	a->punch_anim_timer = 0.0f;
	a->punch_combo_timer = 0.0f;
	a->punch_combo_step = 0;
	glm_vec3_zero(a->punch_hit_pos);
	a->round_over = false;
	a->player_won = false;
	a->round_over_timer = 0.0f;
	a->robot_rescue_used = false;
	a->robot_rescue_timer = 0.0f;
	a->dummy_punch_cooldown = 0.0f;
	a->dummy_punch_anim_timer = 0.0f;
	a->dummy_punch_combo_step = 0;
	glm_vec3_zero(a->laser_beam_start);
	glm_vec3_zero(a->laser_beam_end);

	camera_init(&a->camera, (vec3){ SPAWN_X, SPAWN_Y + CAM_TARGET_HEIGHT, SPAWN_Z + CAM_DISTANCE },
		    16.0f / 9.0f);
	a->camera.pitch = -0.18f;
	a->camera.pitch_min = THIRD_PITCH_MIN;
	a->camera.pitch_max = THIRD_PITCH_MAX;
	camera_update(&a->camera);

	a->cam_target[0] = a->player.pos[0];
	a->cam_target[1] = a->player.pos[1] + CAM_TARGET_HEIGHT;
	a->cam_target[2] = a->player.pos[2];
	a->player_facing = PLAYER_START_FACING;
	a->cam_dist = CAM_DISTANCE;

	if (headless) {
		log_info("headless mode");
		return 0;
	}

	if (!window_init(&a->window, &a->input, WINDOW_WIDTH, WINDOW_HEIGHT))
		return -1;
	a->camera.aspect = (float)a->window.fb_width / (float)a->window.fb_height;
	if (!renderer_init(&a->renderer, a->window.fb_width, a->window.fb_height))
		return -1;
	if (!debug_text_init(&a->text))
		return -1;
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
		if (a->player_anim_punch1 < 0)
			a->player_anim_punch1 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH1_FALLBACK);
		a->player_anim_punch2 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH2_NAME);
		if (a->player_anim_punch2 < 0)
			a->player_anim_punch2 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH2_FALLBACK);
		a->player_anim_punch3 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH3_NAME);
		if (a->player_anim_punch3 < 0)
			a->player_anim_punch3 = model_find_anim(&a->player_model, PLAYER_ANIM_PUNCH3_FALLBACK);
		if (a->player_anim_ledge_idle < 0)
			a->player_anim_ledge_idle = a->player_anim_idle;
		if (a->player_anim_ledge_grab < 0)
			a->player_anim_ledge_grab = a->player_anim_ledge_idle;
		if (a->player_anim_ledge_climb < 0)
			a->player_anim_ledge_climb = a->player_anim_run;
		if (a->player_anim_punch1 < 0) a->player_anim_punch1 = a->player_anim_idle;
		if (a->player_anim_punch2 < 0) a->player_anim_punch2 = a->player_anim_punch1;
		if (a->player_anim_punch3 < 0) a->player_anim_punch3 = a->player_anim_punch2;
		/* Scale and grounding come from the idle pose, not the bind pose. */
		if (a->player_anim_idle >= 0)
			model_use_pose(&a->player_model, a->player_anim_idle);
		if (a->player_model.height > 0.0001f)
			a->player_model_scale = PLAYER_HEIGHT / a->player_model.height;
		else
			a->player_model_scale = PLAYER_MODEL_SCALE;
		if (PLAYER_MODEL_SCALE > 0.0f && PLAYER_MODEL_SCALE != 1.0f)
			a->player_model_scale = PLAYER_MODEL_SCALE;
		log_info("player model scale: %.3f (height %.4f, feet %.3f) anims idle=%d run=%d jump=%d ledge=%d/%d/%d",
			 a->player_model_scale, a->player_model.height,
			 a->player_model.pose_min[1],
			 a->player_anim_idle, a->player_anim_run, a->player_anim_jump,
			 a->player_anim_ledge_grab, a->player_anim_ledge_idle, a->player_anim_ledge_climb);
	}
	return 0;
}

static void app_run_headless(struct app *a, long max_frames)
{
	while (!max_frames || a->frame < max_frames) {
		app_update(a, (float)FIXED_DT, false);
		a->frame++;
	}
	log_info("headless: %ld frames, %.3f s simulated", a->frame, a->sim_time);
}

static void app_run_window(struct app *a, long max_frames)
{
	double prev = time_now();

	a->fps = 60.0f;
	while (window_open(&a->window)) {
		double now, dt;

		window_poll(&a->window);
		if (input_pressed(&a->input, KEY_ESCAPE))
			break;
		if (input_pressed(&a->input, KEY_TAB))
			window_capture(&a->window, !a->input.captured);
		if (input_pressed(&a->input, KEY_R))
			app_respawn(a);

		now = time_now();
		dt = now - prev;
		prev = now;
		if (dt > MAX_FRAME_DT)
			dt = MAX_FRAME_DT;

		if (dt > 1e-6)
			a->fps = a->fps * 0.9f + (float)(1.0 / dt) * 0.1f;
		if (a->input.captured)
			camera_mouse(&a->camera, a->input.mouse_dx, a->input.mouse_dy);
		/* Latch the press: at high refresh rates a frame may run zero fixed
		 * steps, and an edge-triggered jump would be lost. */
		if (input_pressed(&a->input, KEY_SPACE))
			a->jump_pending = true;

		a->accum += dt;
		for (int step = 0; step < MAX_STEPS && a->accum >= FIXED_DT; step++) {
			bool step_jump = a->jump_pending;

			a->jump_pending = false;
			app_update(a, (float)FIXED_DT, step_jump);
			a->accum -= FIXED_DT;
		}
		/* Never let a slow frame accumulate a backlog that starves the loop. */
		if (a->accum > FIXED_DT * 2.0)
			a->accum = FIXED_DT * 2.0;

		if (a->window.fb_width != a->renderer.width ||
		    a->window.fb_height != a->renderer.height) {
			renderer_resize(&a->renderer, a->window.fb_width, a->window.fb_height);
			a->camera.aspect = (float)a->window.fb_width /
					   (float)a->window.fb_height;
		}

		app_draw(a);
		window_swap(&a->window);
		input_end_frame(&a->input);

		a->frame++;
		if (max_frames && a->frame >= max_frames)
			break;
	}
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
	if (a->headless)
		return;
	if (a->player_model_loaded)
		model_free(&a->player_model);
	debug_text_shutdown(&a->text);
	renderer_shutdown(&a->renderer);
	window_shutdown(&a->window);
}
