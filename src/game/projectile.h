#ifndef PROJECTILE_H
#define PROJECTILE_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "config.h"
#include "game/moves.h"

struct actor;
struct level;

enum projectile_kind {
	PROJECTILE_ORB = 0,
	PROJECTILE_BOLT
};

struct projectile {
	bool active;
	enum projectile_kind kind;
	vec3 pos;
	vec3 vel;
	float life;
	float radius;
	float damage;
	float knockback;
	float upward;
	float gravity;
	float bounce_damp;
	int bounces_left;
	int move_id;
	struct actor *owner;
};

struct projectile_list {
	struct projectile items[MAX_PROJECTILES];
};

void projectiles_reset(struct projectile_list *list);
bool projectile_spawn(struct projectile_list *list, struct actor *owner,
		      enum projectile_kind kind, vec3 origin, vec3 dir,
		      float speed, float life, float radius, float damage,
		      float knockback, float upward, float gravity,
		      int bounces, float bounce_damp, int move_id);
void projectiles_update(struct projectile_list *list, const struct level *level,
			struct actor *const *actors, int actor_count, float dt,
			void (*on_explosion)(void *ud, vec3 pos, float radius),
			void *fx_ud);

#endif
