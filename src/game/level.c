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

	/* Ground slab. */
	level_add_box(lvl, (vec3){ -20.0f, -1.0f, -20.0f },
		      (vec3){ 20.0f, 0.0f, 20.0f });
}
