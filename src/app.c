#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"
#include "core/time.h"

static void app_update(struct app *a, float dt)
{
	camera_move(&a->camera, &a->input, dt);
	a->sim_time += dt;
}

static void app_draw(struct app *a)
{
	vec3 pos;

	renderer_draw(&a->renderer, &a->camera, a->sim_time);

	glm_vec3_copy(a->camera.pos, pos);
	debug_text_begin(&a->text, a->renderer.width, a->renderer.height);
	debug_text_add(&a->text, 10.0f, 10.0f, 2.0f, "%.0f fps  frame %ld", a->fps, a->frame);
	debug_text_add(&a->text, 10.0f, 34.0f, 2.0f, "pos %.1f %.1f %.1f", pos[0], pos[1], pos[2]);
	debug_text_add(&a->text, 10.0f, 58.0f, 2.0f, "wasd move  space/ctrl up/down  shift sprint");
	debug_text_add(&a->text, 10.0f, 82.0f, 2.0f, "tab release cursor  esc quit");
	debug_text_end(&a->text);
}

int app_init(struct app *a, bool headless)
{
	memset(a, 0, sizeof(*a));
	a->headless = headless;

	if (headless) {
		camera_init(&a->camera, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z }, 16.0f / 9.0f);
		log_info("headless mode");
		return 0;
	}

	if (!window_init(&a->window, &a->input, WINDOW_WIDTH, WINDOW_HEIGHT))
		return -1;
	camera_init(&a->camera, (vec3){ SPAWN_X, SPAWN_Y, SPAWN_Z },
		    (float)a->window.fb_width / (float)a->window.fb_height);
	if (!renderer_init(&a->renderer, a->window.fb_width, a->window.fb_height))
		return -1;
	if (!debug_text_init(&a->text))
		return -1;
	return 0;
}

static void app_run_headless(struct app *a, long max_frames)
{
	while (!max_frames || a->frame < max_frames) {
		app_update(a, (float)FIXED_DT);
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

		now = time_now();
		dt = now - prev;
		prev = now;
		if (dt > MAX_FRAME_DT)
			dt = MAX_FRAME_DT;

		if (dt > 1e-6)
			a->fps = a->fps * 0.9f + (float)(1.0 / dt) * 0.1f;
		camera_mouse(&a->camera, a->input.mouse_dx, a->input.mouse_dy);

		a->accum += dt;
		for (int step = 0; step < MAX_STEPS && a->accum >= FIXED_DT; step++) {
			app_update(a, (float)FIXED_DT);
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
	debug_text_shutdown(&a->text);
	renderer_shutdown(&a->renderer);
	window_shutdown(&a->window);
}
