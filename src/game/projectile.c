#include "game/projectile.h"

#include <math.h>
#include <string.h>

#include "game/actor.h"
#include "game/level.h"

static bool overlaps_box(vec3 min, vec3 max, const struct box *b)
{
	return min[0] < b->max[0] && max[0] > b->min[0] &&
	       min[1] < b->max[1] && max[1] > b->min[1] &&
	       min[2] < b->max[2] && max[2] > b->min[2];
}

static bool projectile_hits_world(const struct level *level, vec3 pos, float radius)
{
	vec3 min = { pos[0] - radius, pos[1] - radius, pos[2] - radius };
	vec3 max = { pos[0] + radius, pos[1] + radius, pos[2] + radius };
	int i;

	if (!level)
		return false;
	for (i = 0; i < level->count; i++) {
		if (overlaps_box(min, max, &level->boxes[i]))
			return true;
	}
	return false;
}

static void actor_center_pos(const struct actor *a, vec3 out)
{
	out[0] = a->body.pos[0];
	out[1] = a->body.pos[1] + a->body.height * 0.55f;
	out[2] = a->body.pos[2];
}

void projectiles_reset(struct projectile_list *list)
{
	if (!list)
		return;
	memset(list, 0, sizeof(*list));
}

bool projectile_spawn(struct projectile_list *list, struct actor *owner,
		      enum projectile_kind kind, vec3 origin, vec3 dir,
		      float speed, float life, float radius, float damage,
		      float knockback, float upward, float gravity,
		      int bounces, float bounce_damp, int move_id)
{
	int i;
	vec3 ndir;
	struct projectile *p;

	if (!list)
		return false;
	glm_vec3_copy(dir, ndir);
	if (glm_vec3_norm2(ndir) < 1e-6f) {
		ndir[0] = 0.0f; ndir[1] = 0.0f; ndir[2] = -1.0f;
	}
	glm_vec3_normalize(ndir);

	for (i = 0; i < MAX_PROJECTILES; i++) {
		p = &list->items[i];
		if (p->active)
			continue;
		memset(p, 0, sizeof(*p));
		p->active = true;
		p->kind = kind;
		p->owner = owner;
		glm_vec3_copy(origin, p->pos);
		glm_vec3_scale(ndir, speed, p->vel);
		p->life = life;
		p->radius = radius;
		p->damage = damage;
		p->knockback = knockback;
		p->upward = upward;
		p->gravity = gravity;
		p->bounces_left = bounces;
		p->bounce_damp = bounce_damp;
		p->move_id = move_id;
		return true;
	}
	return false;
}

static bool projectile_hit_actor(struct projectile *p, struct actor *target)
{
	vec3 tc, d;
	float r;

	actor_center_pos(target, tc);
	glm_vec3_sub(tc, p->pos, d);
	r = p->radius + target->body.radius;
	return glm_vec3_dot(d, d) <= r * r;
}

void projectiles_update(struct projectile_list *list, const struct level *level,
			struct actor *const *actors, int actor_count, float dt,
			void (*on_explosion)(void *ud, vec3 pos, float radius),
			void *fx_ud)
{
	int i, j;

	if (!list)
		return;
	for (i = 0; i < MAX_PROJECTILES; i++) {
		struct projectile *p = &list->items[i];
		if (!p->active)
			continue;

		p->life -= dt;
		if (p->life <= 0.0f) {
			p->active = false;
			continue;
		}

		if (p->gravity > 0.0f)
			p->vel[1] -= p->gravity * dt;

		/* Integrate per axis so bounces can reflect cleanly. */
		{
			float *axes[3] = { &p->pos[0], &p->pos[1], &p->pos[2] };
			float *vels[3] = { &p->vel[0], &p->vel[1], &p->vel[2] };
			int axis;
			for (axis = 0; axis < 3; axis++) {
				float old = *axes[axis];
				*axes[axis] += *vels[axis] * dt;
				if (!projectile_hits_world(level, p->pos, p->radius * 0.5f))
					continue;
				/* Revert and bounce/stop. */
				*axes[axis] = old;
				if (p->bounces_left > 0) {
					*vels[axis] = -*vels[axis] * p->bounce_damp;
					p->bounces_left--;
					if (fabsf(*vels[axis]) < 0.2f)
						*vels[axis] = 0.0f;
				} else {
					if (on_explosion)
						on_explosion(fx_ud, p->pos, p->radius * 2.0f);
					p->active = false;
					break;
				}
			}
		}
		if (!p->active)
			continue;

		/* Collide with actors. */
		for (j = 0; j < actor_count; j++) {
			struct actor *t = actors ? actors[j] : NULL;
			vec3 dir;
			if (!t || !t->alive || t == p->owner)
				continue;
			if (!projectile_hit_actor(p, t))
				continue;

			/* Counter reflection (Kestrel). */
			if (moves_counter_active(t)) {
				moves_counter_reflect(t, p->vel);
				p->owner = t;
				p->bounces_left = 0;
				p->damage *= 1.1f;
				p->knockback *= 1.1f;
				break;
			}

			glm_vec3_copy(p->vel, dir);
			if (glm_vec3_norm2(dir) < 1e-6f) {
				dir[0] = t->body.pos[0] - p->pos[0];
				dir[1] = t->body.pos[1] + t->body.height * 0.5f - p->pos[1];
				dir[2] = t->body.pos[2] - p->pos[2];
			}
			if (glm_vec3_norm2(dir) < 1e-6f) {
				dir[0] = 0.0f; dir[1] = 0.0f; dir[2] = 1.0f;
			}
			glm_vec3_normalize(dir);
			{
				enum combat_hit_result res = moves_apply_hit(p->owner ? p->owner : t, t, dir,
									      p->upward, p->damage, p->knockback, p->move_id);
				if (res == COMBAT_HIT_POWERSHIELD) {
					/* Shield reflection/powershield: bounce back to owner. */
					glm_vec3_scale(p->vel, -MOVE_PROJECTILE_REFLECT_MULT, p->vel);
					if (p->owner)
						p->owner = t;
					p->bounces_left = 0;
					break;
				}
			}
			if (on_explosion)
				on_explosion(fx_ud, p->pos, p->radius * 2.0f);
			p->active = false;
			break;
		}
	}
}
