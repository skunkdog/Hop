#include <math.h>
#include <string.h>

#include "core/log.h"
#include "game/level.h"

void level_init(struct level *lvl)
{
	memset(lvl, 0, sizeof(*lvl));
}

bool level_add_box(struct level *lvl, vec3 min, vec3 max)
{
	if (lvl->count >= LEVEL_MAX_BOXES) {
		log_error("level box limit reached");
		return false;
	}
	glm_vec3_copy(min, lvl->boxes[lvl->count].min);
	glm_vec3_copy(max, lvl->boxes[lvl->count].max);
	lvl->count++;
	return true;
}

void level_init_test(struct level *lvl)
{
	level_init(lvl);

	/* Start/ground platform (spawn is at 0,1,6). */
	level_add_box(lvl, (vec3){ -6.0f, -1.0f, -2.0f },
		      (vec3){  6.0f,  0.0f, 10.0f });

	/* Warm-up steps forward (-Z). */
	level_add_box(lvl, (vec3){ -2.0f, 0.0f, -5.0f },
		      (vec3){  2.0f, 1.0f, -2.0f });
	level_add_box(lvl, (vec3){ -2.0f, 1.0f, -8.5f },
		      (vec3){  2.0f, 2.0f, -5.5f });

	/* Gap jump to a mid platform. */
	level_add_box(lvl, (vec3){ -2.5f, 1.5f, -13.5f },
		      (vec3){  2.5f, 2.5f, -10.0f });

	/* Side branch to the right (teaches camera/movement). */
	level_add_box(lvl, (vec3){ 4.5f, 2.0f, -14.0f },
		      (vec3){ 8.0f, 3.0f, -10.5f });
	level_add_box(lvl, (vec3){ 9.5f, 3.0f, -16.0f },
		      (vec3){ 12.5f, 4.0f, -12.5f });

	/* Climb back toward center. */
	level_add_box(lvl, (vec3){ 5.0f, 4.0f, -19.0f },
		      (vec3){ 8.5f, 5.0f, -15.5f });
	level_add_box(lvl, (vec3){ -0.5f, 4.5f, -21.5f },
		      (vec3){ 3.5f, 5.5f, -17.5f });

	/* Small landing pad below goal path (forgiveness). */
	level_add_box(lvl, (vec3){ -4.0f, -0.5f, -18.0f },
		      (vec3){  4.0f,  0.5f, -14.5f });

	/* Final elevated goal platform (last = tinted gold by renderer). */
	level_add_box(lvl, (vec3){ -3.0f, 5.5f, -27.0f },
		      (vec3){  3.0f, 6.5f, -22.5f });
}

float level_ray_distance(const struct level *lvl, vec3 origin, vec3 dir,
			 float max_dist, float pad)
{
	float best = max_dist;

	for (int i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		float tmin = 0.0f;
		float tmax = best;
		bool miss = false;

		for (int a = 0; a < 3 && !miss; a++) {
			float lo = b->min[a] - pad;
			float hi = b->max[a] + pad;

			if (fabsf(dir[a]) < 1e-6f) {
				if (origin[a] < lo || origin[a] > hi)
					miss = true;
			} else {
				float inv = 1.0f / dir[a];
				float t1 = (lo - origin[a]) * inv;
				float t2 = (hi - origin[a]) * inv;

				if (t1 > t2) {
					float tmp = t1;

					t1 = t2;
					t2 = tmp;
				}
				if (t1 > tmin) tmin = t1;
				if (t2 < tmax) tmax = t2;
				if (tmin > tmax)
					miss = true;
			}
		}
		/* tmin == 0 means the ray starts inside the box; ignore it. */
		if (!miss && tmin > 0.0f && tmin < best)
			best = tmin;
	}
	return best;
}
