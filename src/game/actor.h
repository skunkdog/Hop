#ifndef ACTOR_H
#define ACTOR_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "game/character.h"
#include "game/combat.h"
#include "game/moves.h"
#include "game/player.h"
#include "game/bot.h"

struct actor {
	enum char_kind kind;
	const char *name;
	struct player body;
	bool alive;
	float hit_flash;
	float anim_time;
	float facing;
	int ai_level; /* 1-5 for bots */
	float damage_pct;
	float kb_weight;
	vec3 tint;

	/* Melee-style combat state */
	struct combat_state combat;
	/* Generic data-driven move state */
	struct move_state moves;

	/* Model attack animation */
	float attack_anim_timer;
	int attack_anim_step;

	/* Grab / throw */
	struct actor *grab_target;
	vec3 grab_forward;

	/* Bot brain */
	struct bot_brain brain;
};

void actor_init(struct actor *a, enum char_kind kind, vec3 spawn, float facing);
void actor_reset_round(struct actor *a, vec3 spawn, float facing);
void actor_center(const struct actor *a, vec3 out);
bool actor_try_grab(struct actor *attacker, struct actor *target, vec3 forward);
void actor_update_grab(struct actor *attacker, float dt);
void actor_throw(struct actor *attacker, enum grab_throw_dir dir);
void actor_cancel_grab(struct actor *attacker);
const char *actor_name(const struct actor *a);
const char *actor_kind_name(enum char_kind kind);

#endif
