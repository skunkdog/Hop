#include <math.h>
#include <stdio.h>

#include "config.h"
#include "core/input.h"
#include "core/rng.h"
#include "gfx/camera.h"

static int failures;

#define check(cond)                                                       \
	do {                                                              \
		if (!(cond)) {                                            \
			fprintf(stderr, "%s:%d: check failed: %s\n",      \
				__FILE__, __LINE__, #cond);               \
			failures++;                                       \
		}                                                         \
	} while (0)

static void test_rng(void)
{
	struct rng a, b, c;

	rng_seed(&a, 1234);
	rng_seed(&b, 1234);
	rng_seed(&c, 1235);

	for (int i = 0; i < 256; i++)
		check(rng_u32(&a) == rng_u32(&b));

	check(rng_u32(&a) != rng_u32(&c));

	rng_seed(&a, 7);
	for (int i = 0; i < 1000; i++) {
		float v = rng_float(&a, -2.0f, 5.0f);

		check(v >= -2.0f && v <= 5.0f);
	}
}

static void test_input(void)
{
	struct input in = { 0 };

	check(!input_pressed(&in, KEY_W));
	in.keys[KEY_W] = true;
	check(input_down(&in, KEY_W));
	check(input_pressed(&in, KEY_W));

	in.mouse_dx = 12.0f;
	input_end_frame(&in);
	check(!input_pressed(&in, KEY_W));
	check(in.mouse_dx == 0.0f);

	in.keys[KEY_W] = false;
	input_end_frame(&in);
	in.keys[KEY_W] = true;
	check(input_pressed(&in, KEY_W));

	in.mouse[MOUSE_LEFT] = true;
	input_end_frame(&in);
	check(!input_mouse_pressed(&in, MOUSE_LEFT));
}

static void test_camera(void)
{
	struct camera cam;

	camera_init(&cam, (vec3){ 0.0f, 0.0f, 0.0f }, 16.0f / 9.0f);
	check(fabsf(cam.forward[0]) < 1e-6f);
	check(fabsf(cam.forward[1]) < 1e-6f);
	check(fabsf(cam.forward[2] + 1.0f) < 1e-6f);

	camera_mouse(&cam, 100.0f, 0.0f);
	check(cam.forward[0] > 0.0f);

	camera_mouse(&cam, 0.0f, -100.0f);
	check(cam.forward[1] > 0.0f);

	camera_mouse(&cam, 0.0f, 1e6f);
	check(cam.pitch >= -PITCH_LIMIT - 1e-6f && cam.pitch <= PITCH_LIMIT + 1e-6f);

	{
		struct input in = { 0 };
		vec3 start;

		glm_vec3_copy(cam.pos, start);
		in.keys[KEY_W] = true;
		camera_move(&cam, &in, 1.0f);
		check(glm_vec3_distance(cam.pos, start) > 0.1f);
	}
}

int main(void)
{
	test_rng();
	test_input();
	test_camera();

	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	puts("all tests passed");
	return 0;
}
