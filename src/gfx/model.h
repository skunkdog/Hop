#ifndef MODEL_H
#define MODEL_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "gfx/mesh.h"
#include "gfx/texture.h"

struct renderer;

#define MODEL_MAX_PRIMS 64

struct model_prim {
	struct mesh mesh;
	struct texture tex;
	bool has_tex;
	mat4 local;
	vec4 color;
};

struct model {
	struct model_prim prims[MODEL_MAX_PRIMS];
	int prim_count;
	float height;
	float rot[3]; /* radians, applied in X,Y,Z order */
};

bool model_load(struct model *m, const char *path);
void model_free(struct model *m);
void model_set_orientation(struct model *m, float rot_x, float rot_y, float rot_z);
int model_find_anim(struct model *m, const char *name);
void model_draw_animated(struct renderer *r, struct model *m, vec3 pos,
			 float facing, float scale, int anim, float anim_time);

#endif
