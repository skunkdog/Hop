#include <stdio.h>
#include <string.h>

#include "config.h"
#include "gfx/model.h"
#include "gfx/renderer.h"

bool model_load(model_t *m, const char *path)
{
	/*
	 * Stub loader: real GLB loading/animation is not implemented yet.
	 * Return false so the game uses the visible fallback capsule/box.
	 */
	(void)path;
	if (!m) return false;
	memset(m, 0, sizeof(*m));
	return false;
}

void model_free(model_t *m)
{
	(void)m;
}

void model_set_orientation(model_t *m, float rot_x, float rot_y, float rot_z)
{
	(void)m;
	(void)rot_x;
	(void)rot_y;
	(void)rot_z;
}

int model_find_anim(model_t *m, const char *name)
{
	(void)m;
	(void)name;
	return -1;
}

float model_height(model_t *m)
{
	if (!m) return 0.0f;
	return m->height;
}

void model_draw_animated(struct renderer *r, model_t *m, float *pos, float facing, float scale, int anim, float anim_time)
{
	(void)r;
	(void)m;
	(void)pos;
	(void)facing;
	(void)scale;
	(void)anim;
	(void)anim_time;
}