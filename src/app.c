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
}

static void camera_follow(struct app *a, float dt)
{
	vec3 target;
	vec3 back;
	float k = 1.0f - expf(-CAM_SMOOTH * dt);

	target[0] = a->player.pos[0];
	target[1] = a->player.pos[1] + CAM_TARGET_HEIGHT + a->cam_lean;
	target[2] = a->player.pos[2];

	for (int i = 0; i < 3; i++)
		a->cam_target[i] += (target[i] - a->cam_target[i]) * k;

	glm_vec3_scale(a->camera.forward, CAM_DISTANCE, back);
	glm_vec3_sub(a->cam_target, back, a->camera.pos);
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

	// Camera lean: tilt based on movement direction when grounded
	float speed_horiz = sqrtf(a->player.vel[0] * a->player.vel[0] + a->player.vel[2] * a->player.vel[2]);
	if (a->player.grounded && speed_horiz > 0.3f) {
		// Tilt camera in direction of movement
		float vel_yaw = atan2f(a->player.vel[0], a->player.vel[2]);
		float target = vel_yaw * 0.05f;  // ~±3 degrees max
		float k = 1.0f - expf(-6.0f * dt);
		a->cam_lean += (target - a->cam_lean) * k;
	} else {
		// Return to neutral when not moving or in air
		float k = 1.0f - expf(-4.0f * dt);
		a->cam_lean += (0.0f - a->cam_lean) * k;
	}

	camera_follow(a, dt);
	{
		bool moving = input_down(&a->input, KEY_W) || input_down(&a->input, KEY_A) ||
			      input_down(&a->input, KEY_S) || input_down(&a->input, KEY_D);
		bool sprinting = moving && input_down(&a->input, KEY_LEFT_SHIFT) && a->player.stamina > 0.0f && a->player.grounded;
		float target_fov = CAMERA_FOV + (sprinting ? SPRINT_FOV_KICK : 0.0f);
		float k = 1.0f - expf(-FOV_LERP_SPEED * dt);
		a->camera.fov += (target_fov - a->camera.fov) * k;
	}
	speed = sqrtf(a->player.vel[0] * a->player.vel[0] + a->player.vel[2] * a->player.vel[2]);
	if (speed > 0.2f)
		a->player_facing = atan2f(a->player.vel[0], a->player.vel[2]);
	{
		float anim_speed = PLAYER_ANIM_SPEED;
		if (a->player.grounded && speed > 0.3f)
			anim_speed = PLAYER_RUN_ANIM_SPEED;
		a->player_anim_time += dt * anim_speed;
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
		if (!a->player.grounded)
			anim = a->player_anim_jump;
		else if (speed > 0.3f)
			anim = a->player_anim_run;
		if (anim < 0) anim = 0;
		vec3 mpos;
		glm_vec3_copy(a->player.pos, mpos);
		mpos[1] += PLAYER_MODEL_Y_OFFSET;
		model_draw_animated(&a->renderer, &a->player_model, mpos,
				    a->player_facing + PLAYER_MODEL_YAW_OFFSET, a->player_model_scale,
				    anim, a->player_anim_time);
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
		bool moving = input_down(&a->input, KEY_W) || input_down(&a->input, KEY_A) ||
			      input_down(&a->input, KEY_S) || input_down(&a->input, KEY_D);
		bool sprinting = moving && input_down(&a->input, KEY_LEFT_SHIFT) && a->player.stamina > 0.0f;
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
		if (a->player_model.height > 0.0001f)
			a->player_model_scale = PLAYER_HEIGHT / a->player_model.height;
		else
			a->player_model_scale = PLAYER_MODEL_SCALE;
		if (PLAYER_MODEL_SCALE > 0.0f && PLAYER_MODEL_SCALE != 1.0f)
			a->player_model_scale = PLAYER_MODEL_SCALE;
		a->player_anim_idle = model_find_anim(&a->player_model, "Idle head center");
		if (a->player_anim_idle < 0) a->player_anim_idle = model_find_anim(&a->player_model, "Idle");
		if (a->player_anim_idle < 0) a->player_anim_idle = 0;
		a->player_anim_run = model_find_anim(&a->player_model, "Running");
		if (a->player_anim_run < 0) a->player_anim_run = model_find_anim(&a->player_model, "Walk");
		if (a->player_anim_run < 0) a->player_anim_run = a->player_anim_idle;
		a->player_anim_jump = model_find_anim(&a->player_model, "General fall");
		if (a->player_anim_jump < 0) a->player_anim_jump = model_find_anim(&a->player_model, "Jump");
		if (a->player_anim_jump < 0) a->player_anim_jump = a->player_anim_idle;
		log_info("player model scale: %.3f (height %.4f) anims idle=%d run=%d jump=%d",
			 a->player_model_scale, a->player_model.height,
			 a->player_anim_idle, a->player_anim_run, a->player_anim_jump);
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
		bool jump;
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
		camera_mouse(&a->camera, a->input.mouse_dx, a->input.mouse_dy);
		jump = input_pressed(&a->input, KEY_SPACE);

		a->accum += dt;
		for (int step = 0; step < MAX_STEPS && a->accum >= FIXED_DT; step++) {
			app_update(a, (float)FIXED_DT, jump);
			a->accum -= FIXED_DT;
		}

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
