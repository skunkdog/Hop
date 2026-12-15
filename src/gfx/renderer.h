#ifndef RENDERER_H
#define RENDERER_H

#include <stdbool.h>

#include "gfx/camera.h"
#include "gfx/mesh.h"
#include "gfx/shader.h"
#include "gfx/texture.h"

struct renderer {
	struct shader lit;
	struct shader fx;
	struct mesh cube;
	struct mesh disc;
	struct texture checker;
	struct texture white;
	int width;
	int height;
};

bool renderer_init(struct renderer *r, int width, int height);
void renderer_resize(struct renderer *r, int width, int height);
void renderer_begin(const struct renderer *r, const struct camera *cam);
void renderer_box(const struct renderer *r, vec3 center, vec3 half, vec3 tint);
void renderer_box_flat(const struct renderer *r, vec3 center, vec3 half, vec3 tint);
void renderer_disc(const struct renderer *r, vec3 center, float radius, vec3 tint);
void renderer_fx_begin(const struct renderer *r, const struct camera *cam);
void renderer_fx_end(const struct renderer *r);
void renderer_fx_box(const struct renderer *r, vec3 center, vec3 half, vec4 color);
void renderer_fx_beam(const struct renderer *r, vec3 start, vec3 end, float thickness, vec4 color);
void renderer_mesh(const struct renderer *r, const struct mesh *mesh, mat4 model,
		   const struct texture *texture, vec3 tint);

/* Upload joint matrices once per model; renderer_mesh_skinned then reuses them. */
void renderer_set_joints(const struct renderer *r, const float *joint_mats, int joint_count);
void renderer_mesh_skinned(const struct renderer *r, const struct mesh *mesh, mat4 model,
			   const struct texture *texture, vec3 tint);
void renderer_shutdown(struct renderer *r);

#endif
