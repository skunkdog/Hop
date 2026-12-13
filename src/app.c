#include <math.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"
#include "core/time.h"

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
	player_update(&a->player, &a->level, &a->input, jump, a->camera.yaw, dt);

	/* Fall-respawn: keep the sandbox playable if the player slips off. */
	if (a->player.pos[1] < RESPAWN_Y)
		app_respawn(a);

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
		/* camera.fov is in radians; CAMERA_FOV/SPRINT_FOV_KICK are degrees.
		 * Feeding degrees straight in flips the projection (tan of a huge
		 * angle turns negative) and renders the world upside down. */
		float target_fov = glm_rad(CAMERA_FOV + (a->player.sprinting ? SPRINT_FOV_KICK : 0.0f));
		float k = 1.0f - expf(-FOV_LERP_SPEED * dt);

		a->camera.fov += (target_fov - a->camera.fov) * k;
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

static void app_draw(struct app *a)
{
	vec3 center, half, tint;

	renderer_begin(&a->renderer, &a->camera);
	app_draw_level(a);

	/* Simple shadow blob projected onto the surface below the player. */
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
			vec3 sc = { a->player.pos[0], best_y + 0.02f, a->player.pos[2] };
			vec3 sh = { a->player.radius * s, 0.02f, a->player.radius * s };
			renderer_box(&a->renderer, sc, sh, (vec3){0.15f, 0.15f, 0.15f});
		}
	}

	if (a->player_model_loaded) {
		float speed = sqrtf(a->player.vel[0] * a->player.vel[0] + a->player.vel[2] * a->player.vel[2]);
		int anim = a->player_anim_idle;

		if (a->player.ledge_climbing)
			anim = a->player_anim_ledge_climb;
		else if (a->player.ledge_hanging)
			anim = (a->player.ledge_time < 0.25f) ? a->player_anim_ledge_grab : a->player_anim_ledge_idle;
		else if (!a->player.grounded)
			anim = a->player_anim_jump;
		else if (speed > 0.3f)
			anim = a->player_anim_run;
		if (anim < 0)
			anim = 0;
		{
			vec3 mpos;

			glm_vec3_copy(a->player.pos, mpos);
			mpos[1] += PLAYER_MODEL_Y_OFFSET;
			model_draw_animated(&a->renderer, &a->player_model, mpos,
					    a->player_facing + PLAYER_MODEL_YAW_OFFSET, a->player_model_scale,
					    anim, a->player_anim_time);
		}
	} else {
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

	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);
	debug_text_add(&a->text, 10.0f, 10.0f, 2.0f, "%.0f fps  frame %ld", a->fps, a->frame);
	debug_text_add(&a->text, 10.0f, 34.0f, 2.0f, "pos %.1f %.1f %.1f  vel %.1f %.1f %.1f %s",
		       a->player.pos[0], a->player.pos[1], a->player.pos[2],
		       a->player.vel[0], a->player.vel[1], a->player.vel[2],
		       a->player.grounded ? "ground" : "air");
	{
		bool sprinting = a->player.sprinting;

		debug_text_add(&a->text, 10.0f, 58.0f, 2.0f, "wasd move  space jump  shift sprint");
		debug_text_add(&a->text, 10.0f, 82.0f, 2.0f, "stamina: %3.0f%% %s",
			       (a->player.stamina / STAMINA_MAX) * 100.0f,
			       sprinting ? "[SPRINT]" : "");
		debug_text_add(&a->text, 10.0f, 106.0f, 2.0f, "r respawn  tab cursor  esc quit");
		if (a->goal_reached) {
			debug_text_add(&a->text, 10.0f, 130.0f, 2.0f, "GOAL! You reached the golden platform.");
		} else if (a->level.count > 0) {
			const struct box *g = &a->level.boxes[a->level.count - 1];
			float gx = (g->min[0] + g->max[0]) * 0.5f;
			float gz = (g->min[2] + g->max[2]) * 0.5f;
			float dx = a->player.pos[0] - gx;
			float dz = a->player.pos[2] - gz;
			debug_text_add(&a->text, 10.0f, 130.0f, 2.0f, "goal: %.1fm", sqrtf(dx*dx + dz*dz));
		}
	}
	debug_text_end(&a->text);
}

int app_init(struct app *a, bool headless)
{
	memset(a, 0, sizeof(*a));
	a->headless = headless;

	level_init_test(&a->level);
	player_init(&a->player, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z });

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
		if (a->player_anim_ledge_idle < 0)
			a->player_anim_ledge_idle = a->player_anim_idle;
		if (a->player_anim_ledge_grab < 0)
			a->player_anim_ledge_grab = a->player_anim_ledge_idle;
		if (a->player_anim_ledge_climb < 0)
			a->player_anim_ledge_climb = a->player_anim_run;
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
