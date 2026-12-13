#ifndef LEVEL_H
#define LEVEL_H

#include <stdbool.h>

#include <cglm/cglm.h>

#define LEVEL_MAX_BOXES 256

struct box {
	vec3 min;
	vec3 max;
};

struct level {
	struct box boxes[LEVEL_MAX_BOXES];
	int count;
};

void level_init(struct level *lvl);
bool level_add_box(struct level *lvl, vec3 min, vec3 max);
void level_init_test(struct level *lvl);
void level_init_forest(struct level *lvl);
void level_init_by_id(struct level *lvl, int map_id);
const char *level_map_name(int map_id);
int level_map_count(void);

/* Distance along unit `dir` from `origin` until the first padded box surface
 * is hit, clamped to max_dist. Used to keep the third-person camera out of
 * level geometry. */
float level_ray_distance(const struct level *lvl, vec3 origin, vec3 dir,
			 float max_dist, float pad);

#endif
