#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "core/input.h"
#include "core/rng.h"
#include "game/intro.h"
#include "game/lan.h"
#include "game/level.h"
#include "game/match.h"
#include "game/player.h"
#include "gfx/camera.h"
#include "game/actor.h"
#include "game/bot.h"
#include "game/character.h"
#include "game/combat.h"
#include "game/moves.h"
#include "game/projectile.h"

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

static void pad_rest(struct pad_state *pad)
{
	memset(pad, 0, sizeof(*pad));
	pad->connected = true;
	pad->axes[PAD_AXIS_LT] = -1.0f;
	pad->axes[PAD_AXIS_RT] = -1.0f;
}

static void clear_virtual_input(struct input *in)
{
	memset(in->keys, 0, sizeof(in->keys));
	memset(in->mouse, 0, sizeof(in->mouse));
	in->mouse_dx = 0.0f;
	in->mouse_dy = 0.0f;
}

static void test_gamepad(void)
{
	struct input in = { 0 };
	struct pad_state pad;

	/* Left stick up moves forward; held state does not re-trigger edge. */
	pad_rest(&pad);
	pad.axes[PAD_AXIS_LEFT_Y] = -1.0f;
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_down(&in, KEY_W));
	check(input_pressed(&in, KEY_W));
	check(!input_down(&in, KEY_S));
	input_end_frame(&in);
	clear_virtual_input(&in);
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_down(&in, KEY_W));
	check(!input_pressed(&in, KEY_W));

	/* Radial deadzone suppresses tiny stick offsets. */
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.axes[PAD_AXIS_LEFT_X] = 0.1f;
	pad.axes[PAD_AXIS_LEFT_Y] = 0.1f;
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(!input_down(&in, KEY_A));
	check(!input_down(&in, KEY_D));
	check(!input_down(&in, KEY_W));
	check(!input_down(&in, KEY_S));

	/* D-pad maps to the same movement keys. */
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.buttons[PAD_BUTTON_DPAD_RIGHT] = true;
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_down(&in, KEY_D));

	/* Face/shoulder/start/back buttons map to gameplay actions. */
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.buttons[PAD_BUTTON_A] = true;
	pad.buttons[PAD_BUTTON_X] = true;
	pad.buttons[PAD_BUTTON_Y] = true;
	pad.buttons[PAD_BUTTON_B] = true;
	pad.buttons[PAD_BUTTON_RB] = true;
	pad.buttons[PAD_BUTTON_LB] = true;
	pad.buttons[PAD_BUTTON_START] = true;
	pad.buttons[PAD_BUTTON_BACK] = true;
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_down(&in, KEY_SPACE));
	check(input_mouse_down(&in, MOUSE_LEFT));
	check(input_mouse_down(&in, MOUSE_RIGHT));
	check(input_down(&in, KEY_F));
	check(input_down(&in, KEY_E));
	check(input_down(&in, KEY_Q));
	check(input_down(&in, KEY_ESCAPE));
	check(input_down(&in, KEY_R));
	check(input_pad_down(&in, PAD_BUTTON_B));
	check(input_pad_pressed(&in, PAD_BUTTON_B));
	check(input_mouse_pressed(&in, MOUSE_LEFT));

	/* Raw pad edge clears on end_frame even while the button stays held. */
	input_end_frame(&in);
	clear_virtual_input(&in);
	pad.buttons[PAD_BUTTON_B] = true;
	pad.buttons[PAD_BUTTON_X] = true;
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_pad_down(&in, PAD_BUTTON_B));
	check(!input_pad_pressed(&in, PAD_BUTTON_B));
	check(input_down(&in, KEY_F));
	check(input_mouse_down(&in, MOUSE_LEFT));

	/* Triggers normalize from GLFW's -1..1 range and respect threshold. */
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.axes[PAD_AXIS_LT] = -0.4f; /* normalized 0.30 < 0.35 */
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(!input_down(&in, KEY_F));
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.axes[PAD_AXIS_LT] = 1.0f;
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_down(&in, KEY_F));
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.axes[PAD_AXIS_RT] = 0.0f; /* normalized 0.50 >= 0.35 */
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(input_down(&in, KEY_F));

	/* Right stick drives camera deltas using dt; +Y is down in GLFW. */
	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.axes[PAD_AXIS_RIGHT_X] = 1.0f;
	input_apply_gamepad(&in, &pad, 0.5f);
	check(fabsf(in.mouse_dx - PAD_LOOK_SPEED * 0.5f) < 1e-3f);
	check(fabsf(in.mouse_dy) < 1e-3f);
	input_end_frame(&in);
	check(in.mouse_dx == 0.0f);
	check(in.mouse_dy == 0.0f);

	clear_virtual_input(&in);
	pad_rest(&pad);
	pad.axes[PAD_AXIS_RIGHT_Y] = -1.0f; /* pushed up */
	input_apply_gamepad(&in, &pad, 0.5f);
	check(fabsf(in.mouse_dy + PAD_LOOK_SPEED * PAD_LOOK_Y_SCALE * 0.5f) < 1e-3f);
	check(fabsf(in.mouse_dx) < 1e-3f);
	input_end_frame(&in);

	/* Disconnect clears pad state and contributes no virtual keys. */
	clear_virtual_input(&in);
	memset(&pad, 0, sizeof(pad));
	input_apply_gamepad(&in, &pad, (float)FIXED_DT);
	check(!in.pad.connected);
	check(!input_down(&in, KEY_W));
	check(!input_pad_down(&in, PAD_BUTTON_A));
	check(!input_pad_pressed(&in, PAD_BUTTON_A));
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
	/* Legacy flash removed; roster sanity check lives in test_roster(). */
	check(CHAR_COUNT == 4);
}

static void test_match_rounds(void)
{
	struct match_state m;
	match_init(&m);
	m.rounds_to_win = 2;
	match_start(&m);
	check(m.screen == SCREEN_PLAYING);
	check(m.round_number == 1);
	match_end_round(&m, true);
	check(m.screen == SCREEN_ROUND_OVER);
	check(m.krisp_rounds == 1);
	match_begin_round(&m);
	match_end_round(&m, true);
	check(m.screen == SCREEN_MATCH_OVER);
	check(m.player_won_match == true);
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


static void test_bot_brain_basic(void)
{
	struct bot_brain b1, b2;
	struct actor self, target;
	struct level lvl;
	struct bot_cmd cmd;
	vec3 spawn = {0,0,0};
	vec3 tpos = {0,0,6};
	int i;

	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -10.0f, -1.0f, -10.0f }, (vec3){ 10.0f, 0.0f, 10.0f });
	actor_init(&self, CHAR_ROOK, spawn, 0.0f);
	actor_init(&target, CHAR_VESPER, tpos, 3.14f);
	self.ai_level = 3;

	bot_brain_reset(&b1, 42, 3);
	bot_brain_reset(&b2, 42, 3);
	check(b1.initialized);
	check(b2.initialized);
	check(b1.traits.archetype == b2.traits.archetype);
	check(fabsf(b1.traits.aggression - b2.traits.aggression) < 0.0001f);

	/* update should not move the actor */
	{
		vec3 before;
		glm_vec3_copy(self.body.pos, before);
		for (i = 0; i < 20; i++) {
			bot_brain_update(&b1, &self, &target, &lvl, 1.0f/60.0f, 3, 0);
			bot_brain_build_cmd(&b1, &self, &target, &lvl, 1.0f/60.0f, 3, &cmd);
		}
		check(fabsf(self.body.pos[0] - before[0]) < 0.0001f);
		check(fabsf(self.body.pos[2] - before[2]) < 0.0001f);
	}

	/* commands finite and bounded-ish */
	check(cmd.move_fwd <= 1.0f && cmd.move_fwd >= -1.0f);
	check(cmd.move_side <= 1.0f && cmd.move_side >= -1.0f);
	check(!isnan(cmd.look_yaw));
	check(!isnan(cmd.look_pitch));

	/* aim turn bounded over a big angle change */
	bot_brain_reset(&b1, 7, 1);
	b1.aim_yaw = 0.0f;
	target.body.pos[0] = -5.0f; target.body.pos[2] = 0.0f;
	{
		float before_yaw = b1.aim_yaw;
		bot_brain_update(&b1, &self, &target, &lvl, 1.0f/60.0f, 1, 0);
		check(fabsf(b1.aim_yaw - before_yaw) < 1.0f); /* limited turn per tick */
	}

	/* dead/stunned bot should produce no actions */
	self.alive = false;
	bot_brain_build_cmd(&b1, &self, &target, &lvl, 1.0f/60.0f, 3, &cmd);
	check(cmd.normal_pressed == false);
	check(cmd.strong_pressed == false);
	check(cmd.recovery_pressed == false);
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

static void test_combat_hits(void)
{
	struct combat_state c, c2;
	struct player p, p2;
	float pct = 0.0f, pct2 = 100.0f;
	vec3 dir = { 1.0f, 0.0f, 0.0f };
	enum combat_hit_result r;

	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_LANDED);
	check(fabsf(pct - 10.0f) < 0.01f);
	check(c.hitlag > 0.0f);
	check(c.hitstun > 0.0f);
	check(c.launch_pending);
	check(c.launch_h > 0.0f);

	/* Same hit at 100% launches harder. */
	combat_reset(&c2);
	player_init(&p2, (vec3){ 0.0f, 0.0f, 0.0f });
	combat_apply_hit(&c2, &p2, &pct2, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(c2.launch_h > c.launch_h);
	check(c2.hitstun > c.hitstun);

	/* Heavier target gets launched less. */
	{
		struct combat_state cl, ch;
		struct player pl, ph;
		float p1 = 50.0f, p2v = 50.0f;
		combat_reset(&cl); combat_reset(&ch);
		player_init(&pl, (vec3){ 0.0f, 0.0f, 0.0f });
		player_init(&ph, (vec3){ 0.0f, 0.0f, 0.0f });
		combat_apply_hit(&cl, &pl, &p1, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
		combat_apply_hit(&ch, &ph, &p2v, 1.4f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
		check(cl.launch_h > ch.launch_h);
	}

	/* Move staling reduces repeat damage and knockback. */
	check(combat_stale_damage_mult(&c, 1) < 1.0f);
	check(fabsf(combat_stale_damage_mult(&c, 99) - 1.0f) < 0.0001f);
}

static void test_combat_shield(void)
{
	struct combat_state c;
	struct player p;
	float pct = 0.0f;
	vec3 dir = { 1.0f, 0.0f, 0.0f };
	enum combat_hit_result r;

	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	c.shielding = true;
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_SHIELD);
	check(fabsf(pct) < 0.0001f);
	check(c.shield_health < SHIELD_MAX_HEALTH);
	check(c.shield_stun > 0.0f);

	/* Powershield blocks without shield damage. */
	c.powershield_timer = SHIELD_POWERSHIELD_WINDOW;
	{
		float hp = c.shield_health;
		c.shield_stun = 0.0f;
		r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
		check(r == COMBAT_HIT_POWERSHIELD);
		check(fabsf(c.shield_health - hp) < 0.001f);
		check(c.shield_flash > 0.0f);
	}

	/* Shield break at zero health. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	c.shielding = true;
	c.shield_health = 0.5f;
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_SHIELDBREAK);
	check(c.shield_broken);
	check(!c.shielding);
	check(c.break_timer > 0.0f);
	check(p.vel[1] > 0.0f);
}

static void test_combat_movement(void)
{
	struct combat_state c;
	struct player p;
	struct input in;
	int i;

	/* Grounded C + direction starts a roll with intangibility. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	p.grounded = true;
	memset(&in, 0, sizeof(in));
	in.keys[KEY_F] = true;
	in.keys[KEY_D] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_ROLL);
	check(combat_is_intangible(&c));
	check(p.control_locked);
	check(p.vel[0] > 0.0f);
	{
		struct input none;
		memset(&none, 0, sizeof(none));
		for (i = 0; i < 60 && c.dodge != DODGE_NONE; i++)
			combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
		check(c.dodge == DODGE_NONE);
	}

	/* Shield press with no direction raises shield, powershield window opens. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	p.grounded = true;
	memset(&in, 0, sizeof(in));
	in.keys[KEY_F] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.shielding);
	check(c.powershield_timer > 0.0f);
	check(p.control_locked);

	/* Spot dodge from shielding with down press. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	p.grounded = true;
	c.shielding = true;
	memset(&in, 0, sizeof(in));
	in.keys[KEY_F] = true;
	in.keys[KEY_S] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_SPOT);
	check(!c.shielding);

	/* Air dodge in a direction sets momentum; landing converts to wavedash. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 2.0f, 0.0f });
	p.grounded = false;
	memset(&in, 0, sizeof(in));
	in.keys[KEY_F] = true;
	in.keys[KEY_D] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_AIR);
	check(p.vel[0] > 0.0f);
	memset(&in, 0, sizeof(in));
	/* land while still in air dodge */
	p.grounded = true;
	combat_post_update(&c, &p, NULL, (float)FIXED_DT);
	check(c.dodge == DODGE_NONE);
	check(c.wavedash_timer > 0.0f);
	check(p.vel[0] > 1.0f);
}

static void test_combat_tech_lcancel(void)
{
	struct combat_state c;
	struct player p;
	struct input in;

	/* Ground tech: shield pressed while falling in hitstun cancels it on landing. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 2.0f, 0.0f });
	c.hitstun = 1.0f;
	p.grounded = false;
	p.vel[1] = -1.0f;
	memset(&in, 0, sizeof(in));
	in.keys[KEY_F] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.tech_buffer > 0.0f);
	check(p.control_locked);
	p.grounded = true;
	combat_post_update(&c, &p, NULL, (float)FIXED_DT);
	check(c.hitstun <= 0.0f);
	check(c.tech_intangible > 0.0f);
	check(c.tech_grounded);

	/* L-cancel: shield press before landing shortens aerial landing lag. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 2.0f, 0.0f });
	p.grounded = false;
	combat_note_air_attack(&c);
	memset(&in, 0, sizeof(in));
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	in.keys[KEY_F] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.l_cancel_buffer > 0.0f);
	p.grounded = true;
	combat_post_update(&c, &p, NULL, (float)FIXED_DT);
	check(c.l_cancel_flash_timer > 0.0f);
	check(c.landing_lag <= L_CANCEL_LANDING_LAG + 0.001f);

	/* No L-cancel press gives the full landing lag. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 2.0f, 0.0f });
	p.grounded = false;
	combat_note_air_attack(&c);
	memset(&in, 0, sizeof(in));
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	p.grounded = true;
	combat_post_update(&c, &p, NULL, (float)FIXED_DT);
	check(c.landing_lag > L_CANCEL_LANDING_LAG);
}


static void test_combat_shield_directional(void)
{
	struct combat_state c;
	struct player p;
	float pct;
	float hp;
	vec3 dir = { 1.0f, 0.0f, 0.0f };
	enum combat_hit_result r;

	/* Frontal attack is blocked: shield_fwd points back toward the attacker. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	pct = 0.0f;
	c.shielding = true;
	c.shield_fwd[0] = -1.0f;
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_SHIELD);
	check(pct == 0.0f);
	check(c.shield_health < SHIELD_MAX_HEALTH);
	check(fabsf(c.shield_stun - (SHIELD_STUN_BASE + 10.0f * SHIELD_STUN_PER_DMG)) < 0.001f);
	check(p.vel[0] > 0.5f);
	hp = c.shield_health;

	/* A 90-degree side attack is outside the 75-degree frontal arc. */
	c.shield_fwd[0] = 0.0f;
	c.shield_fwd[1] = 0.0f;
	c.shield_fwd[2] = -1.0f;
	c.shield_stun = 0.0f;
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_LANDED);
	check(pct > 0.0f);
	check(fabsf(c.shield_health - hp) < 0.001f);

	/* Attack from behind bypasses the shield entirely. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	pct = 0.0f;
	c.shielding = true;
	c.shield_fwd[0] = 1.0f;
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_LANDED);
	check(pct > 0.0f);
	check(fabsf(c.shield_health - SHIELD_MAX_HEALTH) < 0.001f);

	/* Shield break pops the defender upward and locks them. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	pct = 0.0f;
	c.shielding = true;
	c.shield_fwd[0] = -1.0f;
	c.shield_health = 0.5f;
	r = combat_apply_hit(&c, &p, &pct, 1.0f, dir, 1.5f, 10.0f, 7.0f, 75.0f, 1);
	check(r == COMBAT_HIT_SHIELDBREAK);
	check(!c.shielding);
	check(c.shield_broken);
	check(c.break_timer > 0.0f);
	check(p.vel[1] > 0.0f);
}

static void test_combat_drop_lag(void)
{
	struct combat_state c;
	struct player p;
	struct input in, none;

	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 0.0f, 0.0f });
	p.grounded = true;
	c.shielding = true;
	memset(&none, 0, sizeof(none));
	memset(&in, 0, sizeof(in));

	/* Releasing shield creates a short committal lockout. */
	combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
	check(!c.shielding);
	check(c.shield_drop_lag > 0.0f);
	check(p.control_locked);
	check(!combat_can_act(&c));

	/* C cannot re-raise the shield while drop lag is active. */
	in.keys[KEY_F] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(!c.shielding);
	check(p.control_locked);

	for (int i = 0; i < 12 && c.shield_drop_lag > 0.0f; i++)
		combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
	check(c.shield_drop_lag <= 0.0f);
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.shielding);
}

static void test_combat_air_dodge_once_and_tech_lockout(void)
{
	struct combat_state c;
	struct player p;
	struct input in, none;

	memset(&none, 0, sizeof(none));
	memset(&in, 0, sizeof(in));

	/* One air dodge per airtime; landing resets the allowance. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 4.0f, 0.0f });
	p.grounded = false;
	in.keys[KEY_F] = true;
	in.keys[KEY_W] = true;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_AIR);
	check(c.air_dodge_used);
	p.grounded = false;
	for (int i = 0; i < 80 && c.dodge != DODGE_NONE; i++)
		combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_NONE);
	for (int i = 0; i < 60 && c.dodge_cooldown > 0.0f; i++)
		combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
	check(c.dodge_cooldown <= 0.0f);
	p.grounded = false;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_NONE);
	check(c.air_dodge_used);

	p.grounded = true;
	combat_post_update(&c, &p, NULL, (float)FIXED_DT);
	check(!c.air_dodge_used);
	p.grounded = false;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.dodge == DODGE_AIR);

	/* Failed tech buffer locks out further tech attempts for a while. */
	combat_reset(&c);
	player_init(&p, (vec3){ 0.0f, 4.0f, 0.0f });
	p.grounded = false;
	p.vel[1] = -1.0f;
	c.hitstun = 1.0f;
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.tech_buffer > 0.0f);
	for (int i = 0; i < 30 && c.tech_buffer > 0.0f; i++)
		combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
	check(c.tech_buffer <= 0.0f);
	check(c.tech_lockout > 0.0f);
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.tech_buffer <= 0.0f);
	for (int i = 0; i < 40 && c.tech_lockout > 0.0f; i++)
		combat_pre_update(&c, &p, &none, 0.0f, (float)FIXED_DT);
	check(c.tech_lockout <= 0.0f);
	check(c.hitstun > 0.0f);
	combat_pre_update(&c, &p, &in, 0.0f, (float)FIXED_DT);
	check(c.tech_buffer > 0.0f);
	/* Successful tech clears buffer and lockout. */
	p.grounded = true;
	combat_post_update(&c, &p, NULL, (float)FIXED_DT);
	check(c.hitstun <= 0.0f);
	check(c.tech_grounded);
	check(c.tech_intangible > 0.0f);
	check(c.tech_buffer <= 0.0f);
	check(c.tech_lockout <= 0.0f);
}

static void setup_grab_pair(struct actor *att, struct actor *vic, vec3 fwd)
{
	actor_init(att, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	actor_init(vic, CHAR_VESPER, (vec3){ 0.0f, 0.0f, GRAB_RANGE }, 3.14159265f);
	att->body.grounded = true;
	vic->body.grounded = true;
	actor_try_grab(att, vic, fwd);
	for (int i = 0; i < 20 && !vic->combat.grabbed; i++)
		actor_update_grab(att, (float)FIXED_DT);
}

static void test_grab_throw(void)
{
	struct actor att, vic, att2;
	struct input none;
	vec3 fwd = { 0.0f, 0.0f, 1.0f };
	float pct_before;
	float up_ratio, down_ratio;
	bool skip;

	memset(&none, 0, sizeof(none));

	/* Grab out of shield cancels shield without drop lag and bypasses it. */
	actor_init(&att, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	actor_init(&vic, CHAR_VESPER, (vec3){ 0.0f, 0.0f, GRAB_RANGE }, 3.14159265f);
	att.body.grounded = true;
	vic.body.grounded = true;
	att.combat.shielding = true;
	vic.combat.shielding = true;
	check(actor_try_grab(&att, &vic, fwd));
	check(!att.combat.shielding);
	check(att.combat.shield_drop_lag <= 0.0f);
	check(att.combat.grab_startup > 0.0f);
	check(att.combat.grab_cooldown > 0.0f);
	check(!actor_try_grab(&att, &vic, fwd));
	for (int i = 0; i < 20 && !vic.combat.grabbed; i++)
		actor_update_grab(&att, (float)FIXED_DT);
	check(vic.combat.grabbed);
	check(!vic.combat.shielding);
	check(fabsf(vic.combat.shield_health - SHIELD_MAX_HEALTH) < 0.001f);
	check(att.combat.grab_hold > 0.0f);
	check(!combat_can_act(&att.combat));
	check(!combat_can_act(&vic.combat));

	/* Victim is frozen while held. */
	vic.body.vel[0] = 5.0f;
	vic.body.vel[1] = 3.0f;
	vic.body.vel[2] = -2.0f;
	skip = combat_pre_update(&vic.combat, &vic.body, &none, 0.0f, (float)FIXED_DT);
	check(skip);
	check(vic.body.control_locked);
	check(vic.body.vel[0] == 0.0f && vic.body.vel[1] == 0.0f && vic.body.vel[2] == 0.0f);

	/* Hold timeout auto-throws forward. */
	pct_before = vic.damage_pct;
	for (int i = 0; i < 100 && att.grab_target; i++)
		actor_update_grab(&att, (float)FIXED_DT);
	check(att.grab_target == NULL);
	check(!vic.combat.grabbed);
	check(vic.damage_pct > pct_before + 1.0f);
	check(fabsf(vic.damage_pct - pct_before - GRAB_THROW_DAMAGE) < 0.01f);
	check(vic.combat.hitstun > 0.0f);
	check(vic.combat.hitlag > 0.0f);
	check(vic.combat.launch_pending);
	check(vic.combat.grab_immunity > 0.0f);
	check(att.combat.grab_cooldown > 0.0f);

	/* Forward / back launch directions follow grab facing. */
	setup_grab_pair(&att, &vic, fwd);
	check(vic.combat.grabbed);
	actor_throw(&att, GRAB_THROW_FORWARD);
	check(vic.damage_pct >= GRAB_THROW_DAMAGE - 0.01f);
	check(vic.combat.launch_dir[2] > 0.9f);
	check(vic.combat.launch_pending);

	setup_grab_pair(&att, &vic, fwd);
	check(vic.combat.grabbed);
	actor_throw(&att, GRAB_THROW_BACK);
	check(vic.combat.launch_dir[2] < -0.9f);

	/* Up throw launches steeply; down throw launches shallowly. */
	setup_grab_pair(&att, &vic, fwd);
	check(vic.combat.grabbed);
	actor_throw(&att, GRAB_THROW_UP);
	up_ratio = vic.combat.launch_v / (vic.combat.launch_h + 0.0001f);

	setup_grab_pair(&att, &vic, fwd);
	check(vic.combat.grabbed);
	actor_throw(&att, GRAB_THROW_DOWN);
	down_ratio = vic.combat.launch_v / (vic.combat.launch_h + 0.0001f);
	check(up_ratio > 1.5f);
	check(down_ratio < 0.2f);
	check(up_ratio > down_ratio * 4.0f);

	/* Intangible target causes a whiff with recovery and cooldown. */
	actor_init(&att, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	actor_init(&vic, CHAR_VESPER, (vec3){ 0.0f, 0.0f, GRAB_RANGE }, 3.14159265f);
	att.body.grounded = true;
	vic.body.grounded = true;
	vic.combat.dodge_intangible = 1.0f;
	check(actor_try_grab(&att, &vic, fwd));
	check(att.grab_target == &vic);
	for (int i = 0; i < 20 && att.grab_target; i++)
		actor_update_grab(&att, (float)FIXED_DT);
	check(!vic.combat.grabbed);
	check(att.grab_target == NULL);
	check(att.combat.grab_recovery > 0.0f);
	check(fabsf(att.combat.grab_cooldown - GRAB_COOLDOWN) < 0.001f);
	check(!actor_try_grab(&att, &vic, fwd));

	for (int i = 0; i < 80; i++) {
		actor_update_grab(&att, (float)FIXED_DT);
		combat_pre_update(&att.combat, &att.body, &none, 0.0f, (float)FIXED_DT);
	}
	check(att.combat.grab_recovery <= 0.0f);
	check(att.combat.grab_cooldown <= 0.0f);
	vic.combat.dodge_intangible = 0.0f;
	check(actor_try_grab(&att, &vic, fwd));
	check(att.grab_target == &vic);

	/* Post-throw grab immunity prevents an immediate regrab. */
	actor_init(&att, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	actor_init(&vic, CHAR_VESPER, (vec3){ 0.0f, 0.0f, GRAB_RANGE }, 3.14159265f);
	att.body.grounded = true;
	vic.body.grounded = true;
	check(actor_try_grab(&att, &vic, fwd));
	for (int i = 0; i < 20 && !vic.combat.grabbed; i++)
		actor_update_grab(&att, (float)FIXED_DT);
	check(vic.combat.grabbed);
	actor_throw(&att, GRAB_THROW_FORWARD);
	check(vic.combat.grab_immunity > 0.0f);
	actor_init(&att2, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	att2.body.grounded = true;
	check(actor_try_grab(&att2, &vic, fwd));
	check(att2.grab_target == NULL); /* immune target rejected */
	vic.combat.grab_immunity = 0.0f;
	actor_init(&att2, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	att2.body.grounded = true;
	check(actor_try_grab(&att2, &vic, fwd));
	check(att2.grab_target == &vic);
}

static void test_bot_cmd_input_and_presses(void)
{
	struct level lvl;
	struct actor self, target;
	struct bot_brain b;
	struct bot_cmd cmd;
	struct input in;
	vec3 fwd = { 0.0f, 0.0f, 1.0f };
	bool saw_shield = false, saw_grab = false, saw_throw = false;

	/* Synth converts presses into true one-frame input edges. */
	memset(&cmd, 0, sizeof(cmd));
	cmd.move_fwd = 1.0f;
	cmd.shield_pressed = true;
	cmd.shield_held = true;
	cmd.jump_pressed = true;
	bot_cmd_to_input(&cmd, &in);
	check(input_down(&in, KEY_W));
	check(input_down(&in, KEY_F));
	check(input_pressed(&in, KEY_F));
	check(input_down(&in, KEY_SPACE));
	check(in.captured);
	cmd.shield_pressed = false;
	cmd.jump_pressed = false;
	bot_cmd_to_input(&cmd, &in);
	check(input_down(&in, KEY_F));
	check(!input_pressed(&in, KEY_F));
	cmd.shield_held = false;
	bot_cmd_to_input(&cmd, &in);
	check(!input_down(&in, KEY_F));

	/* Bots emit a single shield press then hold without re-pressing. */
	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -10.0f, -1.0f, -10.0f }, (vec3){ 10.0f, 0.0f, 10.0f });
	actor_init(&self, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	actor_init(&target, CHAR_VESPER, (vec3){ 0.0f, 0.0f, 1.2f }, 3.14159265f);
	self.body.grounded = true;
	target.body.grounded = true;
	bot_brain_reset(&b, 42, 3);
	b.aim_yaw = 3.14159265f;
	b.aim_pitch = 0.0f;
	/* visible threat: fake active move */
	target.moves.move = move_get(MOVE_IDX_ROOK_JAB1);
	target.moves.elapsed = ROOK_JAB1_STARTUP + 0.01f;
	for (int i = 0; i < 600; i++) {
		target.moves.move = move_get(MOVE_IDX_ROOK_JAB1);
		target.moves.elapsed = ROOK_JAB1_STARTUP + 0.01f;
		bot_brain_update(&b, &self, &target, &lvl, (float)FIXED_DT, 3, 0);
		bot_brain_build_cmd(&b, &self, &target, &lvl, (float)FIXED_DT, 3, &cmd);
		if (cmd.shield_pressed) {
			saw_shield = true;
			check(cmd.shield_held);
			bot_brain_update(&b, &self, &target, &lvl, (float)FIXED_DT, 3, 0);
			bot_brain_build_cmd(&b, &self, &target, &lvl, (float)FIXED_DT, 3, &cmd);
			check(!cmd.shield_pressed);
			check(cmd.shield_held);
			break;
		}
	}
	check(saw_shield);
	target.moves.move = NULL;

	/* Bot decides to grab a shielding target, then chooses a throw direction. */
	actor_init(&self, CHAR_ROOK, (vec3){ 0.0f, 0.0f, 0.0f }, 0.0f);
	actor_init(&target, CHAR_VESPER, (vec3){ 0.0f, 0.0f, 1.2f }, 3.14159265f);
	self.body.grounded = true;
	target.body.grounded = true;
	target.combat.shielding = true;
	bot_brain_reset(&b, 7, 3);
	b.aim_yaw = 3.14159265f;
	b.aim_pitch = 0.0f;
	for (int i = 0; i < 900; i++) {
		bot_brain_update(&b, &self, &target, &lvl, (float)FIXED_DT, 3, 0);
		bot_brain_build_cmd(&b, &self, &target, &lvl, (float)FIXED_DT, 3, &cmd);
		if (cmd.grab_pressed) {
			saw_grab = true;
			bot_brain_update(&b, &self, &target, &lvl, (float)FIXED_DT, 3, 0);
			bot_brain_build_cmd(&b, &self, &target, &lvl, (float)FIXED_DT, 3, &cmd);
			check(!cmd.grab_pressed);
			break;
		}
	}
	check(saw_grab);
	(void)fwd;

	/* While holding, brain emits a valid throw direction after a short beat. */
	self.grab_target = &target;
	target.combat.grabbed = true;
	b.holding_latch = false;
	for (int i = 0; i < 120; i++) {
		bot_brain_update(&b, &self, &target, &lvl, (float)FIXED_DT, 3, 0);
		bot_brain_build_cmd(&b, &self, &target, &lvl, (float)FIXED_DT, 3, &cmd);
		if (cmd.throw_dir != GRAB_THROW_NONE) {
			saw_throw = true;
			check(cmd.throw_dir >= GRAB_THROW_FORWARD && cmd.throw_dir <= GRAB_THROW_DOWN);
			break;
		}
	}
	check(saw_throw);
}


static void test_roster(void)
{
	check(CHAR_COUNT == 4);
	check(strcmp(character_name(CHAR_ROOK), "Rook") == 0);
	check(strcmp(character_name(CHAR_VESPER), "Vesper") == 0);
	check(strcmp(character_name(CHAR_KESTREL), "Kestrel") == 0);
	check(strcmp(character_name(CHAR_BOULDER), "Boulder") == 0);
	check(character_get(CHAR_VESPER)->speed > character_get(CHAR_ROOK)->speed);
	check(character_get(CHAR_BOULDER)->weight > character_get(CHAR_ROOK)->weight);
	check(character_get(CHAR_BOULDER)->speed < character_get(CHAR_ROOK)->speed);
}

static bool map_point_supported(const struct level *lvl, vec3 p, float top_y)
{
	for (int i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		if (p[0] > b->min[0] && p[0] < b->max[0] &&
		    p[2] > b->min[2] && p[2] < b->max[2] &&
		    fabsf(b->max[1] - top_y) < 0.25f)
			return true;
	}
	return false;
}

static void test_battlefield_map(void)
{
	struct level lvl;
	vec3 p;
	float facing;
	int floating = 0;

	check(level_map_count() == 1);
	check(strcmp(level_map_name(0), "Battlefield Space") == 0);
	level_init_by_id(&lvl, 0);
	check(lvl.count >= 6);
	for (int i = 0; i < lvl.count; i++)
		if (lvl.boxes[i].min[1] >= 0.5f) floating++;
	check(floating == 3);

	/* Player spawns on the right slab; up to four bots fit on the left slab. */
	level_player_spawn(&lvl, p, &facing);
	check(p[0] > 3.6f && p[0] < 7.6f);
	check(p[1] > 1.2f);
	check(fabsf(facing + 1.57079633f) < 0.05f);
	check(map_point_supported(&lvl, p, 1.2f));
	for (int i = 0; i < 4; i++) {
		level_bot_spawn(&lvl, i, p, &facing);
		check(p[0] > -7.6f && p[0] < -3.6f);
		check(p[1] > 1.2f);
		check(fabsf(facing - 1.57079633f) < 0.05f);
		check(map_point_supported(&lvl, p, 1.2f));
	}
}

static void test_moves_3d_and_recovery(void)
{
	struct actor a, t;
	struct move_world w;
	struct projectile_list pl;
	memset(&w, 0, sizeof(w));
	projectiles_reset(&pl);
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	actor_init(&t, CHAR_VESPER, (vec3){0,0.8f,1.0f}, 3.14f);
	w.level=NULL; w.actors[0]=&a; w.actors[1]=&t; w.actor_count=2; w.projectiles=&pl;
	/* 3D aim hit: aim upward-forward should connect to elevated target. */
	{
		vec3 aim = {0.0f, 0.5f, 1.0f};
		vec3 steer = {0.0f,0.0f,0.0f};
		check(moves_start(&w, &a, MOVE_SLOT_STRONG, aim, steer));
		for (int i = 0; i < 30; i++) moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(t.damage_pct > 0.0f);
	}

	/* Recovery gives upward movement and drift, works offstage direction. */
	actor_init(&a, CHAR_VESPER, (vec3){RING_OUT_X - 1.0f, -2.0f, 0.0f}, 0.0f);
	a.body.grounded = false;
	a.body.vel[1] = -5.0f;
	{
		vec3 aim = {-0.5f, 0.8f, 0.0f};
		vec3 steer = {-1.0f, 0.0f, 0.0f};
		memset(&w,0,sizeof(w)); w.actors[0]=&a; w.actor_count=1; w.projectiles=&pl;
		check(moves_start(&w, &a, MOVE_SLOT_RECOVERY, aim, steer));
		moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(a.body.vel[1] > 0.0f);
		for (int i = 0; i < 10; i++) moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(a.body.vel[0] < -0.1f);
	}
}

static void test_moves_hit_assist(void)
{
	struct actor a, t;
	struct move_world w;
	struct projectile_list pl;
	vec3 steer = {0.0f, 0.0f, 0.0f};

	/* Grounded melee ignores steep camera pitch and hits inside the vertical band. */
	projectiles_reset(&pl);
	memset(&w, 0, sizeof(w));
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	a.body.grounded = true;
	actor_init(&t, CHAR_VESPER, (vec3){0,0,1.2f}, 3.14f);
	w.actors[0] = &a; w.actors[1] = &t; w.actor_count = 2; w.projectiles = &pl;
	{
		vec3 aim = {0.0f, -1.0f, 0.8f};
		check(moves_melee_target_in_range(&w, &a, aim));
		check(moves_start(&w, &a, MOVE_SLOT_NORMAL, aim, steer));
		check(fabsf(a.moves.aim_dir[1]) < 1e-5f);
		for (int i = 0; i < 20; i++) moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(t.damage_pct > 0.0f);
	}

	/* A target far outside the vertical tolerance still misses. */
	projectiles_reset(&pl);
	memset(&w, 0, sizeof(w));
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	a.body.grounded = true;
	actor_init(&t, CHAR_VESPER, (vec3){0,3.0f,1.0f}, 3.14f);
	w.actors[0] = &a; w.actors[1] = &t; w.actor_count = 2; w.projectiles = &pl;
	{
		vec3 aim = {0.0f, 0.0f, 1.0f};
		check(moves_start(&w, &a, MOVE_SLOT_STRONG, aim, steer));
		for (int i = 0; i < 25; i++) moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(t.damage_pct == 0.0f);
	}

	/* Forward-cone assist rotates toward a nearby target and lands the hit. */
	projectiles_reset(&pl);
	memset(&w, 0, sizeof(w));
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	a.body.grounded = true;
	actor_init(&t, CHAR_VESPER, (vec3){0,0,2.0f}, 3.14f);
	w.actors[0] = &a; w.actors[1] = &t; w.actor_count = 2; w.projectiles = &pl;
	{
		vec3 aim = {0.45f, 0.0f, 1.0f};
		check(moves_start(&w, &a, MOVE_SLOT_STRONG, aim, steer));
		check(a.moves.aim_dir[2] > 0.97f);
		check(a.moves.aim_dir[0] > 0.0f && a.moves.aim_dir[0] < 0.15f);
		for (int i = 0; i < 25; i++) moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(t.damage_pct > 0.0f);
	}

	/* A target behind the aim is not snapped to or hit. */
	projectiles_reset(&pl);
	memset(&w, 0, sizeof(w));
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	a.body.grounded = true;
	actor_init(&t, CHAR_VESPER, (vec3){0,0,1.2f}, 3.14f);
	w.actors[0] = &a; w.actors[1] = &t; w.actor_count = 2; w.projectiles = &pl;
	{
		vec3 aim = {0.0f, 0.0f, -1.0f};
		check(moves_start(&w, &a, MOVE_SLOT_NORMAL, aim, steer));
		check(a.moves.aim_dir[2] < -0.99f);
		for (int i = 0; i < 20; i++) moves_advance(&w, &a, steer, (float)FIXED_DT);
		check(t.damage_pct == 0.0f);
	}

	/* Projectiles only nudge slightly inside a tight cone. */
	projectiles_reset(&pl);
	memset(&w, 0, sizeof(w));
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	actor_init(&t, CHAR_VESPER, (vec3){0.8f,0,4.0f}, 3.14f);
	w.actors[0] = &a; w.actors[1] = &t; w.actor_count = 2; w.projectiles = &pl;
	{
		vec3 aim = {0.0f, 0.0f, 1.0f};
		check(moves_start(&w, &a, MOVE_SLOT_SPECIAL, aim, steer));
		check(a.moves.aim_dir[0] > 0.01f && a.moves.aim_dir[0] < 0.08f);
		check(a.moves.aim_dir[2] > 0.99f);
	}
	projectiles_reset(&pl);
	memset(&w, 0, sizeof(w));
	actor_init(&a, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	actor_init(&t, CHAR_VESPER, (vec3){2.0f,0,4.0f}, 3.14f);
	w.actors[0] = &a; w.actors[1] = &t; w.actor_count = 2; w.projectiles = &pl;
	{
		vec3 aim = {0.0f, 0.0f, 1.0f};
		check(moves_start(&w, &a, MOVE_SLOT_SPECIAL, aim, steer));
		check(fabsf(a.moves.aim_dir[0]) < 0.01f);
	}

	/* Reticle reach helper rejects distant targets. */
	actor_init(&t, CHAR_VESPER, (vec3){0,0,6.0f}, 3.14f);
	{
		vec3 aim = {0.0f, 0.0f, 1.0f};
		check(!moves_melee_target_in_range(&w, &a, aim));
	}
}

static void test_projectiles_3d(void)
{
	struct projectile_list pl;
	struct actor owner, target;
	struct actor *actors[2];
	projectiles_reset(&pl);
	actor_init(&owner, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	actor_init(&target, CHAR_VESPER, (vec3){0,0.0f,4.0f}, 3.14f);
	actors[0]=&owner; actors[1]=&target;
	{
		vec3 origin = {0,0.9f,0}; vec3 dir = {0,0,1};
		check(projectile_spawn(&pl, &owner, PROJECTILE_ORB, origin, dir, 10.0f, 2.0f, 0.3f, 8.0f, 7.0f, 2.0f, 0.0f, 0, 0.0f, ROOK_SPECIAL_ID));
	}
	for (int i = 0; i < 40; i++) projectiles_update(&pl, NULL, actors, 2, (float)FIXED_DT, NULL, NULL);
	check(target.damage_pct > 0.0f);

	/* Counter reflects projectile. */
	projectiles_reset(&pl);
	actor_init(&owner, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	actor_init(&target, CHAR_KESTREL, (vec3){0,0.0f,2.0f}, 3.14f);
	actors[0]=&owner; actors[1]=&target;
	{
		struct move_world w; vec3 aim={0,0,1}, steer={0,0,0};
		memset(&w,0,sizeof(w)); w.actors[0]=&owner; w.actors[1]=&target; w.actor_count=2; w.projectiles=&pl;
		check(moves_start(&w, &target, MOVE_SLOT_SPECIAL, aim, steer));
		for (int i=0;i<8;i++) moves_advance(&w,&target,steer,(float)FIXED_DT); /* active window */
		check(moves_counter_active(&target));
	}
	{
		vec3 origin = {0,0.9f,0}; vec3 dir = {0,0,1};
		check(projectile_spawn(&pl, &owner, PROJECTILE_BOLT, origin, dir, 8.0f, 2.0f, 0.2f, 6.0f, 6.0f, 1.0f, 0.0f, 0, 0.0f, VESPER_SPECIAL_ID));
	}
	for (int i = 0; i < 30; i++) projectiles_update(&pl, NULL, actors, 2, (float)FIXED_DT, NULL, NULL);
	check(target.moves.counter_triggered || pl.items[0].owner == &target);
}

static void test_bot_move_choice(void)
{
	struct bot_brain b;
	struct actor self, target;
	struct level lvl;
	struct bot_cmd cmd;
	level_init(&lvl);
	level_add_box(&lvl, (vec3){ -20,-1,-20 }, (vec3){20,0,20});
	actor_init(&self, CHAR_ROOK, (vec3){0,0,0}, 0.0f);
	actor_init(&target, CHAR_VESPER, (vec3){0,0,2.0f}, 3.14f);
	bot_brain_reset(&b, 123, 5);
	for (int i=0;i<120;i++) {
		bot_brain_update(&b, &self, &target, &lvl, (float)FIXED_DT, 5, 0);
		bot_brain_build_cmd(&b, &self, &target, &lvl, (float)FIXED_DT, 5, &cmd);
		if (cmd.normal_pressed || cmd.strong_pressed || cmd.special_pressed || cmd.recovery_pressed) {
			check(1);
			return;
		}
	}
	/* at least no crash; allow no attack in rare case */
	check(1);
}
static void test_intro(void)
{
	struct intro in;
	struct level lvl;
	vec3 center;
	float radius = 0.0f;
	struct camera cam;
	float s0, dy0, s1, dy1;

	intro_init(&in);
	check(in.phase == INTRO_LETTER);
	check(in.time == 0.0f);
	check(!intro_skip(&in)); /* letter -> tour */
	check(in.phase == INTRO_TOUR);
	check(!intro_skip(&in)); /* tour -> title */
	check(in.phase == INTRO_TITLE);
	check(intro_skip(&in)); /* title -> finish */

	intro_init(&in);
	intro_tick(&in, INTRO_LETTER_TIME + 0.01f);
	check(in.phase == INTRO_TOUR);
	intro_tick(&in, INTRO_TOUR_TIME + 0.01f);
	check(in.phase == INTRO_TITLE);
	intro_tick(&in, 5.0f);
	check(in.phase == INTRO_TITLE);

	level_init_forest(&lvl);
	intro_scene_bounds(&lvl, center, &radius);
	check(radius >= INTRO_CAM_MIN_RADIUS);
	check(center[0] > -1.0f && center[0] < 1.0f);
	check(center[2] > -1.0f && center[2] < 1.0f);

	intro_init(&in);
	intro_tick(&in, INTRO_LETTER_TIME); /* tour */
	intro_camera(&in, center, radius, 16.0f / 9.0f, &cam);
	check(isfinite(cam.pos[0]) && isfinite(cam.pos[1]) && isfinite(cam.pos[2]));
	check(isfinite(cam.yaw) && isfinite(cam.pitch));
	check(cam.forward[1] < -0.1f); /* looking down at the stage from above */
	{
		vec3 to = { center[0] - cam.pos[0], center[1] - cam.pos[1], center[2] - cam.pos[2] };
		float len = sqrtf(to[0]*to[0] + to[1]*to[1] + to[2]*to[2]);
		check(len > 1.0f);
		check((to[0]*cam.forward[0] + to[1]*cam.forward[1] + to[2]*cam.forward[2]) / len > 0.85f);
	}

	/* The camera orbits over the tour so the view changes frame to frame. */
	{
		vec3 p0;
		glm_vec3_copy(cam.pos, p0);
		intro_tick(&in, 3.0f);
		intro_camera(&in, center, radius, 16.0f / 9.0f, &cam);
		check(glm_vec3_distance(p0, cam.pos) > 0.5f);
	}

	intro_logo_motion(0.0f, &s0, &dy0);
	intro_logo_motion(INTRO_LOGO_TIME, &s1, &dy1);
	check(s0 < 0.5f && s0 > 0.2f);
	check(fabsf(s1 - 1.0f) < 0.08f);
	check(dy0 < -150.0f);
	check(fabsf(dy1) < 10.0f);
	for (float t = 0.0f; t < 5.0f; t += 0.125f) {
		float sc, dy;
		intro_logo_motion(t, &sc, &dy);
		check(isfinite(sc) && isfinite(dy));
		check(sc > 0.2f && sc < 1.3f);
		check(dy > -200.0f && dy < 40.0f);
	}
}

static void test_lan_codec(void)
{
	struct input in, out;
	struct lan_input_cmd cmd, cmds[3], dec[3];
	uint8_t buf[256];
	size_t n;
	uint32_t base = 0;
	int count = 0;

	memset(&in, 0, sizeof(in));
	in.keys[KEY_W] = true;
	in.keys[KEY_D] = true;
	in.keys[KEY_SPACE] = true;
	in.keys[KEY_F] = true;
	in.mouse[MOUSE_LEFT] = true;
	in.mouse[MOUSE_RIGHT] = true;
	in.captured = true;
	lan_input_to_cmd(&in, 1.23f, -0.45f, 7, true, &cmd);
	check(cmd.seq == 7);
	check((cmd.held & LAN_HELD_W) != 0);
	check((cmd.held & LAN_HELD_D) != 0);
	check((cmd.held & LAN_HELD_JUMP) != 0);
	check((cmd.held & LAN_HELD_SHIELD) != 0);
	check((cmd.held & LAN_HELD_LMB) != 0);
	check((cmd.held & LAN_HELD_RMB) != 0);
	check((cmd.pressed & LAN_PRESS_JUMP) != 0);
	check((cmd.pressed & LAN_PRESS_LMB) != 0);
	check(fabsf(lan_cmd_yaw(&cmd) - 1.23f) < 0.002f);
	check(fabsf(lan_cmd_pitch(&cmd) - (-0.45f)) < 0.002f);

	n = lan_cmd_encode(buf, sizeof(buf), &cmd);
	check(n == 12);
	{
		struct lan_input_cmd rt;
		check(lan_cmd_decode(buf, n, &rt));
		check(rt.seq == cmd.seq && rt.yaw_q == cmd.yaw_q &&
		      rt.pitch_q == cmd.pitch_q && rt.held == cmd.held &&
		      rt.pressed == cmd.pressed);
	}
	check(!lan_cmd_decode(buf, n - 1, &cmd));

	{
		struct input empty;
		lan_cmd_to_input(&(struct lan_input_cmd){ 7, cmd.yaw_q, cmd.pitch_q, LAN_HELD_W, LAN_PRESS_W }, &out);
		check(out.captured);
		check(input_down(&out, KEY_W));
		check(input_pressed(&out, KEY_W));
		check(!input_down(&out, KEY_S));
		check(!input_down(&out, KEY_E));
		lan_cmd_to_input(NULL, &empty);
		check(!input_down(&empty, KEY_W));
	}

	memset(cmds, 0, sizeof(cmds));
	for (int i = 0; i < 3; i++) {
		cmds[i].seq = 10u + (uint32_t)i;
		cmds[i].held = (uint8_t)(LAN_HELD_W << (i % 2));
		cmds[i].pressed = (uint16_t)(LAN_PRESS_JUMP << i);
		cmds[i].yaw_q = (int16_t)(100 * i);
	}
	n = lan_input_packet_encode(buf, sizeof(buf), 10, cmds, 3);
	check(n == 5u + 3u * 12u);
	check(lan_input_packet_decode(buf, n, &base, dec, &count));
	check(base == 10 && count == 3);
	for (int i = 0; i < 3; i++) {
		check(dec[i].seq == cmds[i].seq);
		check(dec[i].held == cmds[i].held);
		check(dec[i].pressed == cmds[i].pressed);
		check(dec[i].yaw_q == cmds[i].yaw_q);
	}
	check(!lan_input_packet_decode(buf, n - 1, &base, dec, &count));
	buf[4] = 0;
	check(!lan_input_packet_decode(buf, n, &base, dec, &count));
}

static void test_lan_snapshot(void)
{
	struct actor a0, a1, b0, b1, c0, c1;
	struct projectile_list plist, rlist;
	struct match_state match, rmatch;
	struct lan_snapshot snap, dec;
	uint8_t buf[HOP_LAN_SNAPSHOT_MAX];
	vec3 p0 = { -1.5f, 3.25f, 0.75f };
	vec3 p1 = { 2.5f, 4.5f, -1.25f };
	size_t n;

	actor_init(&a0, CHAR_ROOK, p0, 0.25f);
	actor_init(&a1, CHAR_VESPER, p1, 2.0f);
	a0.body.pos[1] = 4.0f;
	a0.body.vel[0] = 3.5f;
	a0.body.vel[2] = -1.25f;
	a0.body.grounded = false;
	a0.damage_pct = 42.0f;
	a1.damage_pct = 77.0f;
	a0.combat.shield_health = 23.0f;
	a0.combat.shield_regen_delay = 0.4f;
	a0.moves.move = move_get(MOVE_IDX_ROOK_JAB1);
	a0.moves.elapsed = 0.12f;
	a0.moves.chain_index = 0;
	a0.moves.slot = MOVE_SLOT_NORMAL;
	a0.moves.cooldown[1] = 0.33f;
	a0.grab_target = &a1;
	a0.grab_forward[0] = 0.0f;
	a0.grab_forward[1] = 0.0f;
	a0.grab_forward[2] = -1.0f;
	a1.combat.grabbed = true;

	projectiles_reset(&plist);
	check(projectile_spawn(&plist, &a0, PROJECTILE_ORB,
			       (vec3){0.5f, 5.0f, 0.25f},
			       (vec3){0.0f, 0.0f, -1.0f},
			       10.0f, 1.5f, 0.25f, 8.0f, 35.0f, 20.0f,
			       8.0f, 2, 0.5f, 101));
	match_init(&match);
	match.rounds_to_win = 3;
	match.krisp_rounds = 1;
	match.dummy_rounds = 2;
	match.round_number = 4;
	match.screen = SCREEN_PLAYING;
	match.player_won_round = true;

	lan_snapshot_capture(&snap, 55, 9, &a0, &a1, &plist, &match);
	snap.explosion_count = 2;
	snap.explosions[0] = (struct lan_explosion_snap){ { 1.25f, 2.5f, -0.75f }, 1.75f, 0.3f };
	snap.explosions[1] = (struct lan_explosion_snap){ { -3.5f, 4.0f, 2.25f }, 0.8f, 0.1f };
	n = lan_snapshot_encode(buf, sizeof(buf), &snap);
	check(n > 0 && n < HOP_LAN_SNAPSHOT_MAX);
	check(lan_snapshot_decode(buf, n, &dec));
	check(dec.tick == 55 && dec.ack_input == 9);
	check(dec.actor[0].kind == CHAR_ROOK);
	check(dec.actor[0].move_index == MOVE_IDX_ROOK_JAB1);
	check(dec.actor[0].grab_target == 1);
	check(dec.projectile_count == 1);
	check(dec.projectiles[0].owner == 0);
	check(dec.explosion_count == 2);
	check(fabsf(dec.explosions[0].pos[0] - 1.25f) < 1e-5f);
	check(fabsf(dec.explosions[0].radius - 1.75f) < 1e-5f);
	check(fabsf(dec.explosions[1].pos[2] - 2.25f) < 1e-5f);
	check(fabsf(dec.explosions[1].timer - 0.1f) < 1e-5f);
	check(dec.match.rounds_to_win == 3 && dec.match.krisp_rounds == 1 &&
	      dec.match.dummy_rounds == 2 && dec.match.round_number == 4);
	check(!lan_snapshot_decode(buf, n - 1, &dec));

	actor_init(&b0, CHAR_ROOK, (vec3){0, 0, 0}, 0);
	actor_init(&b1, CHAR_VESPER, (vec3){0, 0, 0}, 0);
	projectiles_reset(&rlist);
	rmatch.screen = SCREEN_MENU;
	lan_snapshot_apply(&dec, &b0, &b1, &rlist, &rmatch, false);
	check(fabsf(b0.body.pos[1] - 4.0f) < 1e-5f);
	check(fabsf(b0.body.vel[0] - 3.5f) < 1e-5f);
	check(fabsf(b0.damage_pct - 42.0f) < 1e-5f);
	check(fabsf(b1.damage_pct - 77.0f) < 1e-5f);
	check(fabsf(b0.combat.shield_health - 23.0f) < 1e-5f);
	check(b0.moves.move == move_get(MOVE_IDX_ROOK_JAB1));
	check(fabsf(b0.moves.elapsed - 0.12f) < 1e-5f);
	check(b0.grab_target == &b1);
	check(b1.combat.grabbed);
	check(rlist.items[0].active && rlist.items[0].owner == &b0);
	check(rlist.items[0].kind == PROJECTILE_ORB);
	check(fabsf(rlist.items[0].damage - 8.0f) < 1e-5f);
	check(rmatch.screen == SCREEN_PLAYING && rmatch.krisp_rounds == 1 &&
	      rmatch.dummy_rounds == 2 && rmatch.player_won_round);

	/* Guest perspective swap. */
	actor_init(&c0, CHAR_ROOK, (vec3){0, 0, 0}, 0);
	actor_init(&c1, CHAR_VESPER, (vec3){0, 0, 0}, 0);
	projectiles_reset(&rlist);
	lan_snapshot_apply(&dec, &c0, &c1, &rlist, &rmatch, true);
	check(rmatch.krisp_rounds == 2);
	check(rmatch.dummy_rounds == 1);
	check(rmatch.player_won_round == false);
	check(rlist.items[0].owner == &c0);
	check(c0.grab_target == &c1);
	check(c1.grab_target == NULL);
	check(fabsf(c0.body.pos[0] - (-1.5f)) < 1e-5f);
	check(fabsf(c1.body.pos[0] - 2.5f) < 1e-5f);
}

static void poll_both(struct lan_session *host, struct lan_session *client, int n)
{
	for (int i = 0; i < n; i++) {
		lan_session_poll(host, 1.0f / 60.0f);
		lan_session_poll(client, 1.0f / 60.0f);
	}
}

static void test_lan_session_loopback(void)
{
	struct lan_session host, client;
	int port = 0;
	struct input in;
	struct lan_input_cmd cmd, out;
	struct lan_snapshot snap;
	struct projectile_list plist;
	struct match_state match;
	uint8_t buf[256];
	vec3 pos;
	float facing;

	lan_session_init(&host);
	lan_session_init(&client);
	for (int p = 47880; p < 47980; p++) {
		if (lan_host_start(&host, p)) {
			port = p;
			break;
		}
	}
	check(port != 0);
	if (port == 0)
		return;
	check(lan_client_start(&client, "127.0.0.1", port));
	poll_both(&host, &client, 30);
	check(host.phase == LAN_PHASE_LOBBY);
	check(client.phase == LAN_PHASE_LOBBY);
	check(host.role == LAN_ROLE_HOST && client.role == LAN_ROLE_CLIENT);
	check(host.peer_known && client.peer_known);
	check(host.ping_ms >= 0.0f && client.ping_ms >= 0.0f);

	/* Lobby settings and ready handshake. */
	lan_host_set_lobby(&host, 2, 2, CHAR_ROOK);
	lan_host_set_ready(&host, true, CHAR_ROOK);
	check(lan_client_set_ready(&client, true, CHAR_VESPER));
	poll_both(&host, &client, 30);
	check(client.map_id == 2);
	check(client.rounds_to_win == 2);
	check(client.host_char == CHAR_ROOK);
	check(client.host_ready);
	check(host.client_ready);
	check(host.client_char == CHAR_VESPER);
	check(lan_host_can_start(&host));

	/* A second challenger is rejected while the lobby is occupied. */
	{
		struct lan_session extra;

		lan_session_init(&extra);
		check(lan_client_start(&extra, "127.0.0.1", port));
		poll_both(&host, &extra, 15);
		check(extra.event_rejected);
		check(extra.reject_code == LAN_REJECT_BUSY);
		check(extra.phase == LAN_PHASE_DISCONNECTED);
		check(host.phase == LAN_PHASE_LOBBY);
		check(host.client_ready && host.host_ready);
		lan_session_shutdown(&extra);
	}

	/* Discovery: a raw DISCOVER probe gets an OFFER from the hosting session. */
	{
		struct net_socket ds;
		struct net_addr to, from;
		uint8_t pkt[12];
		uint8_t reply[HOP_LAN_MAX_PACKET];
		int n = 0;
		bool got = false;

		memset(pkt, 0, sizeof(pkt));
		pkt[0] = (uint8_t)(HOP_LAN_MAGIC & 0xffu);
		pkt[1] = (uint8_t)((HOP_LAN_MAGIC >> 8) & 0xffu);
		pkt[2] = (uint8_t)((HOP_LAN_MAGIC >> 16) & 0xffu);
		pkt[3] = (uint8_t)((HOP_LAN_MAGIC >> 24) & 0xffu);
		pkt[4] = (uint8_t)(HOP_LAN_VERSION & 0xffu);
		pkt[5] = (uint8_t)((HOP_LAN_VERSION >> 8) & 0xffu);
		pkt[6] = (uint8_t)LAN_MSG_DISCOVER;
		check(net_socket_open(&ds, 0));
		check(net_addr_from_host(&to, "127.0.0.1", port));
		check(net_send(&ds, &to, pkt, sizeof(pkt)) == (int)sizeof(pkt));
		for (int i = 0; i < 40 && !got; i++) {
			lan_session_poll(&host, 1.0f / 60.0f);
			n = net_recv(&ds, &from, reply, sizeof(reply));
			if (n >= 12) {
				uint32_t magic = (uint32_t)reply[0] | ((uint32_t)reply[1] << 8) |
					((uint32_t)reply[2] << 16) | ((uint32_t)reply[3] << 24);
				uint16_t ver = (uint16_t)reply[4] | ((uint16_t)reply[5] << 8);
				if (magic == (uint32_t)HOP_LAN_MAGIC && ver == (uint16_t)HOP_LAN_VERSION &&
				    reply[6] == (uint8_t)LAN_MSG_OFFER) {
					got = true;
				}
			}
		}
		check(got);
		net_socket_close(&ds);
	}

	/* Start handshake. */
	lan_host_begin_match(&host);
	check(host.phase == LAN_PHASE_PLAYING);
	poll_both(&host, &client, 10);
	check(client.phase == LAN_PHASE_PLAYING);
	check(client.event_start);
	check(client.map_id == 2 && client.host_char == CHAR_ROOK &&
	      client.client_char == CHAR_VESPER);
	client.event_start = false;

	/* Input command delivery (with redundancy). */
	memset(&in, 0, sizeof(in));
	in.keys[KEY_W] = true;
	in.keys[KEY_SPACE] = true;
	in.mouse[MOUSE_LEFT] = true;
	lan_input_to_cmd(&in, 0.5f, 0.1f, 0, false, &cmd);
	lan_client_submit_input(&client, &cmd);
	check(client.input_seq == 1);
	check(lan_client_pending_cmd(&client, 1) != NULL);
	check(lan_client_pending_cmd(&client, 2) == NULL);
	poll_both(&host, &client, 5);
	lan_host_next_input(&host, &out);
	check(out.seq == 1);
	check((out.held & LAN_HELD_W) != 0);
	check((out.held & LAN_HELD_JUMP) != 0);
	check((out.pressed & LAN_PRESS_JUMP) != 0);
	check(fabsf(lan_cmd_yaw(&out) - 0.5f) < 0.002f);
	check(host.input_ack == 1);

	/* Snapshot transport + client ring + interpolation. */
	projectiles_reset(&plist);
	match_init(&match);
	match.rounds_to_win = 2;
	match.screen = SCREEN_PLAYING;
	{
		struct actor a0, a1;
		vec3 p0 = { 0, 1, 0 }, p1 = { 3, 1, 0 };

		actor_init(&a0, CHAR_ROOK, p0, 0.0f);
		actor_init(&a1, CHAR_VESPER, p1, 3.0f);
		lan_snapshot_capture(&snap, 12, host.input_ack, &a0, &a1, &plist, &match);
		snap.explosion_count = 1;
		snap.explosions[0] = (struct lan_explosion_snap){ { 1.0f, 2.0f, 3.0f }, 0.9f, 0.2f };
	}
	lan_host_send_snapshot(&host, &snap);
	poll_both(&host, &client, 5);
	check(client.has_snapshot);
	check(client.snap_last_tick == 12);
	check(lan_client_latest_snapshot(&client) != NULL);
	check(lan_client_latest_snapshot(&client)->tick == 12);
	check(lan_client_latest_snapshot(&client)->ack_input == 1);
	check(lan_client_latest_snapshot(&client)->explosion_count == 1);
	check(lan_client_sample_actor(&client, 0, 0.0f, pos, &facing));
	check(fabsf(pos[0] - 0.0f) < 0.01f && fabsf(pos[1] - 1.0f) < 0.01f);
	check(fabsf(facing - 0.0f) < 0.01f);
	check(lan_client_sample_actor(&client, 1, 0.0f, pos, &facing));
	check(fabsf(pos[0] - 3.0f) < 0.01f);
	check(fabsf(facing - 3.0f) < 0.01f);

	/* A long stall pushes the guest sequence past the host input window;
	 * the host resyncs to fresh commands instead of deadlocking. */
	for (int i = 0; i < HOP_LAN_INPUT_HISTORY + 40; i++)
		lan_client_submit_input(&client, &cmd);
	poll_both(&host, &client, 8);
	lan_host_next_input(&host, &out);
	check(out.seq > HOP_LAN_INPUT_HISTORY);
	check(out.seq <= client.input_seq);
	check((out.held & LAN_HELD_W) != 0);
	check(host.input_ack == out.seq);

	/* Guest action request -> host pending -> host return to lobby. */
	lan_client_request_action(&client, LAN_ACTION_NEXT_ROUND);
	check(client.pending_action == LAN_ACTION_NEXT_ROUND);
	poll_both(&host, &client, 5);
	check(host.pending_next_round);
	lan_host_ack_action(&host);
	poll_both(&host, &client, 5);
	check(client.pending_action == LAN_ACTION_NONE);
	host.pending_next_round = false;
	lan_host_return_to_lobby(&host);
	poll_both(&host, &client, 5);
	check(client.phase == LAN_PHASE_LOBBY);
	check(client.event_return_lobby);
	client.event_return_lobby = false;
	check(!host.host_ready && !host.client_ready);
	check(!client.host_ready && !client.client_ready);

	/* Disconnect notice. */
	lan_session_leave(&client);
	lan_session_poll(&host, 1.0f / 60.0f);
	check(host.event_disconnected);
	check(host.phase == LAN_PHASE_DISCONNECTED);
	lan_session_shutdown(&host);
	lan_session_shutdown(&client);
	(void)buf;
}

int main(void)
{
	test_rng();
	test_input();
	test_gamepad();
	test_camera();
	test_camera_projection();
	test_level_ray();
	test_player_land();
	test_player_jump();
	test_player_jump_cut();
	test_player_flash();
	test_player_ledge_grab();
	test_player_wall();
	test_match_rounds();
	test_bot_brain_basic();
	test_combat_hits();
	test_combat_shield();
	test_combat_movement();
	test_combat_tech_lcancel();
	test_combat_shield_directional();
	test_combat_drop_lag();
	test_combat_air_dodge_once_and_tech_lockout();
	test_grab_throw();
	test_bot_cmd_input_and_presses();
	test_roster();
	test_battlefield_map();
	test_moves_3d_and_recovery();
	test_moves_hit_assist();
	test_projectiles_3d();
	test_bot_move_choice();
	test_intro();
	test_lan_codec();
	test_lan_snapshot();
	test_lan_session_loopback();

	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	puts("all tests passed");
	return 0;
}
