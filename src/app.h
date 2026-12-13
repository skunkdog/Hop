#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "core/input.h"
#include "game/level.h"
#include "game/player.h"
#include "gfx/camera.h"
#include "gfx/debug_text.h"
#include "gfx/model.h"
#include "gfx/renderer.h"
#include "platform/window.h"

struct dummy_target {
	vec3 pos;
	vec3 vel;
	float facing;
	float health;
	float max_health;
	bool alive;
	float hit_flash;
	float respawn_timer;
	float anim_time;
};

struct app {
	struct window window;
	struct input input;
	struct camera camera;
	struct renderer renderer;
	struct debug_text text;
	struct level level;
	struct player player;
	struct model player_model;
	bool player_model_loaded;
	float player_model_scale;
	float player_facing;
	int player_anim_idle;
	int player_anim_idle_left;
	int player_anim_idle_right;
	int player_anim_run;
	int player_anim_jump;
	int player_anim_ledge_grab;
	int player_anim_ledge_idle;
	int player_anim_ledge_climb;
	int player_anim_punch1;
	int player_anim_punch2;
	int player_anim_punch3;
	float player_anim_time;
	vec3 cam_target;
	float cam_dist;
	bool jump_pending;
	bool headless;
	double sim_time;
	double accum;
	long frame;
	float fps;
	float cam_lean;
	bool goal_reached;

	struct dummy_target dummy;
	float laser_tick_timer;
	float laser_beam_timer;
	float laser_energy;
	vec3 laser_beam_start;
	vec3 laser_beam_end;
	bool laser_beam_active;
	bool laser_locked;

	/* Flash VFX */
	bool flash_just_triggered;
	float flash_fx_timer;
	vec3 flash_fx_start;
	vec3 flash_fx_end;
	vec3 flash_fx_dir;

	/* Punch (LMB melee combo, no damage, knockback) */
	float punch_cooldown;
	float punch_anim_timer;
	float punch_combo_timer;
	int punch_combo_step;
	vec3 punch_hit_pos;

	/* Round state */
	bool round_over;
	bool player_won;
	float round_over_timer;
	bool robot_rescue_used;
	float robot_rescue_timer;

	/* Dummy attack */
	float dummy_punch_cooldown;
	float dummy_punch_anim_timer;
	int dummy_punch_combo_step;
};

int app_init(struct app *a, bool headless);
void app_run(struct app *a, long max_frames);
void app_shutdown(struct app *a);

#endif
