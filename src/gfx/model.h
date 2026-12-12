#ifndef MODEL_H
#define MODEL_H

#include <stddef.h>
#include <stdbool.h>

#include "gfx/renderer.h"

typedef struct model model_t;

struct model {
	float position[3];
	float rotation[3];
	float scale;
	float height;
	int anim_count;
	/* anim data omitted for stub */
};

bool model_load(model_t *m, const char *path);
void model_free(model_t *m);
void model_set_orientation(model_t *m, float rot_x, float rot_y, float rot_z);
int model_find_anim(model_t *m, const char *name);
float model_height(model_t *m);
void model_draw_animated(struct renderer *r, model_t *m, float *pos, float facing, float scale, int anim, float anim_time);

#endif