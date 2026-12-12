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
	/* Staircase. */
	level_add_box(lvl, (vec3){ -6.0f, 0.0f, -6.0f }, (vec3){ -4.0f, 0.5f, -4.0f });
	level_add_box(lvl, (vec3){ -3.0f, 0.0f, -6.0f }, (vec3){ -1.0f, 1.0f, -4.0f });
	level_add_box(lvl, (vec3){ 0.0f, 0.0f, -6.0f }, (vec3){ 2.0f, 1.5f, -4.0f });
	/* Blocks and walls. */
	level_add_box(lvl, (vec3){ -3.0f, 0.0f, -3.0f }, (vec3){ 0.0f, 1.0f, 0.0f });
	level_add_box(lvl, (vec3){ 3.0f, 0.0f, -2.0f }, (vec3){ 6.0f, 2.0f, 1.0f });
	level_add_box(lvl, (vec3){ -8.0f, 0.0f, 2.0f }, (vec3){ -5.0f, 2.5f, 5.0f });
	level_add_box(lvl, (vec3){ -12.0f, 0.0f, -8.0f }, (vec3){ -10.0f, 3.0f, -6.0f });
	/* Floating platforms. */
	level_add_box(lvl, (vec3){ 8.0f, 1.5f, -6.0f }, (vec3){ 11.0f, 1.9f, -3.0f });
	level_add_box(lvl, (vec3){ 4.0f, 2.5f, 4.0f }, (vec3){ 8.0f, 2.9f, 8.0f });
}
