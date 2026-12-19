#ifndef MOVES_H
#define MOVES_H

#include <stdbool.h>
#include <stdint.h>

#include <cglm/cglm.h>

#include "config.h"
#include "game/combat.h"

struct actor;
struct input;
struct level;
struct projectile_list;

enum move_slot {
	MOVE_SLOT_NORMAL = 0,
	MOVE_SLOT_STRONG,
	MOVE_SLOT_SPECIAL,
	MOVE_SLOT_RECOVERY,
	MOVE_SLOT_COUNT
};

enum move_index {
	MOVE_IDX_ROOK_JAB1 = 0,
	MOVE_IDX_ROOK_JAB2,
	MOVE_IDX_ROOK_JAB3,
	MOVE_IDX_ROOK_STRONG,
	MOVE_IDX_ROOK_ORB,
	MOVE_IDX_ROOK_RECOVERY,
	MOVE_IDX_VESPER_STRIKE,
	MOVE_IDX_VESPER_DASH,
	MOVE_IDX_VESPER_BOLT,
	MOVE_IDX_VESPER_RECOVERY,
	MOVE_IDX_KESTREL_ARC1,
	MOVE_IDX_KESTREL_ARC2,
	MOVE_IDX_KESTREL_ARC3,
	MOVE_IDX_KESTREL_LUNGE,
	MOVE_IDX_KESTREL_COUNTER,
	MOVE_IDX_KESTREL_RECOVERY,
	MOVE_IDX_BOULDER_HIT1,
	MOVE_IDX_BOULDER_HIT2,
	MOVE_IDX_BOULDER_CHARGE,
	MOVE_IDX_BOULDER_SLAM,
	MOVE_IDX_BOULDER_RECOVERY,
	MOVE_IDX_COUNT
};

enum move_kind {
	MOVE_KIND_MELEE = 0,
	MOVE_KIND_DASH,
	MOVE_KIND_PROJECTILE,
	MOVE_KIND_AOE,
	MOVE_KIND_COUNTER,
	MOVE_KIND_RECOVERY
};

struct move_def {
	int id;
	const char *name;
	enum move_kind kind;
	float startup;
	float active;
	float recovery;
	float cooldown;
	float damage;
	float kb;
	float upward;
	float range;
	float radius;
	bool has_sweetspot;
	float sweet_range;
	float sweet_damage;
	float sweet_kb;
	float sweet_upward;
	/* dash movement */
	float dash_speed;
	float dash_time;
	/* projectile */
	float proj_speed;
	float proj_radius;
	float proj_life;
	float proj_gravity;
	int proj_bounces;
	float proj_bounce_damp;
	/* AOE / recovery geometry */
	float aoe_y_offset;
	/* recovery movement */
	float rise_vel;
	float lift;
	float drift_speed;
	float drift_time;
	bool armored;
	bool steerable;
};

struct move_state {
	const struct move_def *move;
	enum move_slot slot;
	int chain_index;
	float elapsed;
	float cooldown[MOVE_SLOT_COUNT];
	float chain_timer;
	uint32_t hit_mask;
	bool fired;
	bool counter_triggered;
	bool air_recovery_used;
	float armor_timer;
	float dash_timer;
	vec3 dash_dir;
	float drift_timer;
	vec3 drift_dir;
	vec3 aim_dir;
	float anim_timer;
	int anim_step;
};

struct action_intent {
	bool normal_pressed;
	bool strong_pressed;
	bool special_pressed;
	bool recovery_pressed;
	vec3 aim_dir;
	vec3 move_dir;
};

struct move_world {
	const struct level *level;
	struct actor *actors[MAX_ACTORS];
	int actor_count;
	struct projectile_list *projectiles;
	void (*on_explosion)(void *ud, vec3 pos, float radius);
	void *fx_ud;
};

const struct move_def *move_get(enum move_index idx);
void moves_state_reset(struct move_state *st);

/* Full 3D aim helpers (camera convention: yaw/pitch radians). */
void moves_aim_dir(float yaw, float pitch, vec3 out);
void moves_move_dir_from_input(const struct input *in, float cam_yaw, vec3 out);
void moves_intent_from_input(const struct input *in, float cam_yaw, vec3 aim_dir,
			     struct action_intent *out);

bool moves_is_busy(const struct actor *a);
bool moves_is_attacking(const struct actor *a);
bool moves_counter_active(const struct actor *a);
float moves_slot_cooldown(const struct actor *a, enum move_slot slot);
/* True when the actor's melee/dash moves can currently connect under aim. */
bool moves_melee_target_in_range(const struct move_world *w, const struct actor *a, vec3 aim_dir);

/* Starts a move slot; uses the shared action-intent rules for players and bots. */
bool moves_start(struct move_world *w, struct actor *a, enum move_slot slot,
		 vec3 aim_dir, vec3 steer_dir);
bool moves_handle_intent(struct move_world *w, struct actor *a,
			 const struct action_intent *intent, bool can_act);
void moves_advance(struct move_world *w, struct actor *a, vec3 steer_dir, float dt);

/* Generic hit application through the Melee combat pipeline. */
enum combat_hit_result moves_apply_hit(struct actor *attacker, struct actor *target,
				       vec3 dir, float upward, float damage,
				       float kb, int move_id);
/* Projectile reflection via Kestrel's counter stance. */
bool moves_counter_reflect(struct actor *target, vec3 vel);

#endif
