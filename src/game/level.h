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

#endif
