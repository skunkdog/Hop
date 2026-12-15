#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "config.h"
#include "core/input.h"
#include "game/actor.h"
#include "game/level.h"
#include "game/match.h"
#include "gfx/camera.h"
#include "gfx/debug_text.h"
#include "gfx/model.h"
#include "gfx/renderer.h"
#include "platform/window.h"

enum proj_kind {
	PROJ_PULSE = 0,
	PROJ_NEEDLE,
	PROJ_ZAP,
	PROJ_GRAVITY_ORB,
	PROJ_ROCK
};

struct pulse_proj {
	bool active;
	enum proj_kind kind;
	vec3 pos;
	vec3 vel;
	float life;
	float radius;
	float damage;
	float stun;
	float slow;
	float knockback;
	float travel;
	bool gravity;
	int owner; /* 0=krisp, 1=dummy/bot */
};

struct explosion_fx {
	bool active;
	vec3 pos;
	float timer;
	float radius;
};

enum menu_page {
	MENU_HOME = 0,
	MENU_OFFLINE_SETUP
};

struct app {
	struct window window;
	struct input input;
	struct camera camera;
	struct renderer renderer;
	struct debug_text text;
	struct level level;
	struct actor krisp;
	struct actor bots[MAX_BOTS];
	int bot_count;
	int bot_ai_level;
	int player_char;
	int bot_char;
	struct match_state match;

	struct model player_model;
	bool player_model_loaded;
	float player_model_scale;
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

	vec3 cam_target;
	float cam_dist;
	bool jump_pending;
	bool headless;
	double sim_time;
	double accum;
	long frame;
	float fps;
	float cam_lean;

	/* flash vfx (world) */
	float flash_fx_timer;
	vec3 flash_fx_start;
	vec3 flash_fx_end;

	/* projectiles */
	struct pulse_proj pulses[16];
	int pulse_count;

	/* explosions */
	struct explosion_fx explosions[16];

	/* menu */
	enum menu_page menu_page;
	int menu_index;
	int map_id;
	bool quit_requested;
};

int app_init(struct app *a, bool headless);
void app_run(struct app *a, long max_frames);
void app_shutdown(struct app *a);

#endif
