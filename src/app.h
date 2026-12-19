#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "config.h"
#include "core/input.h"
#include "game/actor.h"
#include "game/intro.h"
#include "game/lan.h"
#include "game/level.h"
#include "game/match.h"
#include "game/projectile.h"
#include "gfx/camera.h"
#include "gfx/debug_text.h"
#include "gfx/model.h"
#include "gfx/renderer.h"
#include "platform/window.h"
#include "platform/audio.h"

struct explosion_fx {
	bool active;
	vec3 pos;
	float timer;
	float radius;
};

struct hit_spark {
	bool active;
	vec3 pos;
	vec3 vel;
	vec3 tint;
	float timer;
	float life;
	float size;
};

enum menu_page {
	MENU_HOME = 0,
	MENU_OFFLINE_SETUP,
	MENU_OPTIONS,
	MENU_LAN
};

enum lan_screen {
	LAN_SCREEN_MENU = 0,
	LAN_SCREEN_JOIN,
	LAN_SCREEN_LOBBY
};

struct lan_host_entry {
	char ip[HOP_LAN_IP_TEXT_MAX];
	char name[32];
	float age;
	bool joinable;
	bool valid;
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
	int player_anim_grab_startup;
	int player_anim_grab_hold;
	int player_anim_grab_throw;

	vec3 cam_target;
	float cam_dist;
	bool jump_pending;
	bool headless;
	double sim_time;
	double accum;
	long frame;
	float fps;
	float cam_lean;

	/* projectiles */
	struct projectile_list projectiles;

	/* explosions */
	struct explosion_fx explosions[EXPLOSION_FX_SLOTS];

	/* hit FX (visual only) */
	struct hit_spark hit_sparks[HOP_HITSPARK_MAX];
	float cam_shake_time;
	float cam_shake_strength;
	vec3 cam_shake_offset;
	float ko_zoom;
	struct explosion_fx respawn_fx[2];

	/* audio */
	struct audio audio;
	enum match_screen prev_screen;
	bool prev_grounded;
	bool prev_alive[MAX_ACTORS];
	float prev_hit_flash[MAX_ACTORS];
	int prev_proj_count;
	bool prev_shielding[MAX_ACTORS];
	float prev_dodge_timer[MAX_ACTORS];
	float prev_shield_flash[MAX_ACTORS];
	float prev_grab_hold[MAX_ACTORS];
	float prev_grab_throw_anim[MAX_ACTORS];
	float prev_respawn_invuln[MAX_ACTORS];

	/* intro cinematic */
	struct intro intro;
	bool intro_active;
	vec3 intro_center;
	float intro_radius;

	/* menu */
	enum menu_page menu_page;
	int menu_index;
	float menu_time;
	int map_id;
	bool crt_effect;
	float crt_curvature;
	bool quit_requested;

	/* LAN 1v1 netplay */
	struct lan_session lan;
	enum lan_screen lan_screen;
	char lan_ip[HOP_LAN_IP_TEXT_MAX];
	int lan_ip_len;
	float lan_accum;
	uint32_t lan_tick;
	uint32_t lan_last_snapshot_tick;
	bool lan_had_snapshot;
	float lan_snap_timer;
	vec3 lan_corr_pos;
	bool lan_remote_render;
	vec3 lan_remote_pos;
	float lan_remote_facing;

	/* LAN discovery (join screen). */
	struct net_socket lan_disc_sock;
	struct lan_host_entry lan_hosts[HOP_LAN_DISCOVERY_MAX];
	int lan_host_count;
	int lan_host_sel;
	float lan_disc_timer;
};

int app_init(struct app *a, bool headless);
void app_run(struct app *a, long max_frames);
void app_shutdown(struct app *a);

#endif
