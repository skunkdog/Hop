#include <math.h>
#include <stdio.h>

#include "config.h"
#include "core/input.h"
#include "core/rng.h"
#include "game/level.h"
#include "game/player.h"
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

	cam.pitch_min = THIRD_PITCH_MIN;
	cam.pitch_max = THIRD_PITCH_MAX;
	camera_mouse(&cam, 0.0f, 1e6f);
	check(fabsf(cam.pitch - THIRD_PITCH_MIN) < 1e-5f);
	camera_mouse(&cam, 0.0f, -1e6f);
	check(fabsf(cam.pitch - THIRD_PITCH_MAX) < 1e-5f);
}

static void test_camera_projection(void)
{
	struct camera cam;
	mat4 proj;

	camera_init(&cam, (vec3){ 0.0f, 0.0f, 0.0f }, 16.0f / 9.0f);
	camera_projection(&cam, proj);
	check(proj[0][0] > 0.0f);
	check(proj[1][1] > 0.0f);

	/* A degrees-instead-of-radians FOV must not flip the projection. */
	cam.fov = 60.0f;
	camera_projection(&cam, proj);
	check(proj[1][1] > 0.0f);

	/* Degenerate FOV values also fall back to a sane projection. */
	cam.fov = -1.0f;
	camera_projection(&cam, proj);
	check(proj[1][1] > 0.0f);
	cam.fov = 0.0f;
	camera_projection(&cam, proj);
	check(proj[1][1] > 0.0f);
}

static void test_level_ray(void)
{
	struct level lvl;
	float d;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -1.0f, -1.0f, -1.0f }, (vec3){ 1.0f, 1.0f, 1.0f });

	d = level_ray_distance(&lvl, (vec3){ 0.0f, 0.0f, 5.0f }, (vec3){ 0.0f, 0.0f, -1.0f },
			       10.0f, 0.0f);
	check(fabsf(d - 4.0f) < 1e-4f);

	d = level_ray_distance(&lvl, (vec3){ 0.0f, 0.0f, 5.0f }, (vec3){ 0.0f, 0.0f, -1.0f },
			       10.0f, 0.5f);
	check(fabsf(d - 3.5f) < 1e-4f);

	/* Facing away from the box: no hit, full distance. */
	d = level_ray_distance(&lvl, (vec3){ 0.0f, 0.0f, 5.0f }, (vec3){ 0.0f, 0.0f, 1.0f },
			       10.0f, 0.0f);
	check(fabsf(d - 10.0f) < 1e-4f);

	/* Origin inside the box must not report a zero-length hit. */
	d = level_ray_distance(&lvl, (vec3){ 0.0f, 0.0f, 0.0f }, (vec3){ 0.0f, 0.0f, 1.0f },
			       3.0f, 0.0f);
	check(fabsf(d - 3.0f) < 1e-4f);

	/* Pulling the camera in by `pad` clears the padded box. */
	d = level_ray_distance(&lvl, (vec3){ 0.0f, 5.0f, 0.0f }, (vec3){ 0.0f, -1.0f, 0.0f },
			       10.0f, 0.3f);
	check(fabsf(d - 3.7f) < 1e-4f);
	check(d - 0.3f > 1.0f + 1e-4f);
}

static void test_player_land(void)
{
	struct level lvl;
	struct input in = { 0 };
	struct player p;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -10.0f, -1.0f, -10.0f }, (vec3){ 10.0f, 0.0f, 10.0f });
	player_init(&p, (vec3){ 0.0f, 3.0f, 0.0f });

	for (int i = 0; i < 180; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);

	check(p.grounded);
	check(fabsf(p.pos[1]) < 1e-4f);
	check(fabsf(p.vel[1]) < 1e-4f);
}

static void test_player_jump(void)
{
	struct level lvl;
	struct input in = { 0 };
	struct player p;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -10.0f, -1.0f, -10.0f }, (vec3){ 10.0f, 0.0f, 10.0f });
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });

	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.grounded);

	player_update(&p, &lvl, &in, true, 0.0f, (float)FIXED_DT);
	check(p.vel[1] > 0.0f);
	check(!p.grounded);

	for (int i = 0; i < 5; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.pos[1] > 0.1f);
}

static void test_player_wall(void)
{
	struct level lvl;
	struct input in = { 0 };
	struct player p;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -10.0f, -1.0f, -10.0f }, (vec3){ 10.0f, 0.0f, 10.0f });
	level_add_box(&lvl, (vec3){ 2.0f, 0.0f, -10.0f }, (vec3){ 4.0f, 2.0f, 10.0f });
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	in.keys[KEY_D] = true;

	for (int i = 0; i < 180; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);

	check(fabsf(p.pos[0] - (2.0f - PLAYER_RADIUS)) < 0.01f);
	check(fabsf(p.vel[0]) < 0.1f);
}

static void test_player_flash(void)
{
	struct level lvl;
	struct input in = { 0 };
	struct player p;
	float start_z;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -500.0f, -1.0f, -500.0f },
		      (vec3){ 500.0f, 0.0f, 500.0f });

	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.grounded);
	check(p.flash_charges == FLASH_MAX_CHARGES);

	/* Flash moves forward instantly and consumes 1 charge. */
	in.keys[KEY_W] = true;
	in.keys[KEY_LEFT_SHIFT] = true;
	start_z = p.pos[2];
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.pos[2] < start_z - 3.0f);
	check(p.flash_charges == FLASH_MAX_CHARGES - 1);
	check(p.flash_triggered);
	check(p.flash_end[2] < p.flash_start[2]);
	input_end_frame(&in);
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(!p.flash_triggered);

	/* Second flash uses second charge. */
	in.keys[KEY_LEFT_SHIFT] = false;
	input_end_frame(&in);
	in.keys[KEY_LEFT_SHIFT] = true;
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.flash_charges == 0);
	input_end_frame(&in);

	/* No third flash without recharge. */
	in.keys[KEY_LEFT_SHIFT] = false;
	input_end_frame(&in);
	in.keys[KEY_LEFT_SHIFT] = true;
	start_z = p.pos[2];
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.flash_charges == 0);
	check(fabsf(p.pos[2] - start_z) < 0.5f);
	input_end_frame(&in);

	/* Recharge gives one charge after FLASH_RECHARGE_TIME (5s). */
	in.keys[KEY_LEFT_SHIFT] = false;
	for (int i = 0; i < 300; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.flash_charges == 1);
	/* Second charge after another 5s. */
	for (int i = 0; i < 300; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.flash_charges == FLASH_MAX_CHARGES);
}

static void test_player_jump_cut(void)
{
	struct level lvl;
	struct input in = { 0 };
	struct player p;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -1.0f, -1.0f, -1.0f }, (vec3){ 1.0f, 0.0f, 1.0f });

	/* Jumping while holding Space and then releasing must shorten the jump. */
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.grounded);
	in.keys[KEY_SPACE] = true;
	player_update(&p, &lvl, &in, true, 0.0f, (float)FIXED_DT);
	check(p.vel[1] > JUMP_SPEED * JUMP_CUT_MULT);
	in.keys[KEY_SPACE] = false;
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.vel[1] <= JUMP_SPEED * JUMP_CUT_MULT + 1e-3f);

	/* A coyote/buffered jump pressed and released early must not be cut. */
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.grounded);
	p.pos[0] = 5.0f; /* step off the ledge */
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(!p.grounded);
	check(p.coyote > 0.0f);
	player_update(&p, &lvl, &in, true, 0.0f, (float)FIXED_DT);
	check(p.vel[1] > JUMP_SPEED * JUMP_CUT_MULT);
	for (int i = 0; i < 5; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.vel[1] > JUMP_SPEED * JUMP_CUT_MULT);
}

static void test_player_ledge_grab(void)
{
	struct level lvl;
	struct input in = { 0 };
	struct player p;
	int i;

	level_init(&lvl);
	/* A wall/ledge: top surface at y=2. */
	level_add_box(&lvl, (vec3){ -2.0f, -1.0f, -2.0f }, (vec3){ 2.0f, 2.0f, 2.0f });

	/* Airborne near the +X face, hands near top (y=2), moving toward -X. */
	player_init(&p, (vec3){ 2.45f, 0.8f, 0.0f });
	p.grounded = false;
	p.vel[1] = -1.0f;
	in.keys[KEY_A] = true; /* press toward wall (camera yaw 0 => A moves -X) */
	for (i = 0; i < 10 && !p.ledge_hanging; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.ledge_hanging);
	check(!p.ledge_climbing);
	check(p.pos[1] > 0.0f);
	check(p.pos[1] < 2.0f);

	/* Jump to climb up onto the ledge. */
	for (i = 0; i < 120 && p.ledge_hanging; i++)
		player_update(&p, &lvl, &in, true, 0.0f, (float)FIXED_DT);
	for (i = 0; i < 120 && p.ledge_climbing; i++)
		player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(!p.ledge_hanging);
	check(!p.ledge_climbing);
	check(p.pos[1] >= 1.99f);
	/* Landed on top of the box. */
	player_update(&p, &lvl, &in, false, 0.0f, (float)FIXED_DT);
	check(p.grounded);
}

int main(void)
{
	test_rng();
	test_input();
	test_camera();
	test_camera_projection();
	test_level_ray();
	test_player_land();
	test_player_jump();
	test_player_jump_cut();
	test_player_flash();
	test_player_ledge_grab();
	test_player_wall();

	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	puts("all tests passed");
	return 0;
}
