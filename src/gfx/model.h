#ifndef MODEL_H
#define MODEL_H

#include <stdbool.h>

#include <cglm/cglm.h>

#include "gfx/mesh.h"
#include "gfx/texture.h"

struct renderer;

#define MODEL_MAX_PRIMS 64
#define MODEL_MAX_JOINTS 64

struct model_prim {
	struct mesh mesh;
	struct texture tex;
	bool has_tex;
	mat4 local;
	vec4 color;
	bool skinned;
};

/* Summary produced by model_analyze(): parses and poses a model without
 * creating any GL objects, so headless builds can verify asset loading. */
struct model_info {
	float height;
	vec3 bounds_min;
	vec3 bounds_max;
	int prim_count;
	int joint_count;
	int anim_count;
	int anims_ok;
	int anims_checked;
	int ref_anim;
	bool skinned;
};

struct model {
	struct model_prim prims[MODEL_MAX_PRIMS];
	int prim_count;
	float height;
	float rot[3]; /* radians, applied in X,Y,Z order */
	bool skinned;
	int joint_count;
	mat4 inv_bind[MODEL_MAX_JOINTS];
	int joint_node[MODEL_MAX_JOINTS]; /* index into gltf nodes */
	mat4 skin_inv;                    /* inverse world of the skinned mesh node */
	bool has_skin_inv;
	vec3 pose_min; /* reference pose bounds in model space */
	vec3 pose_max;
	int ref_anim;
	void *gltf; /* owned cgltf_data*, kept for animation sampling */
	/* scratch buffers for posing (allocated for skinned models) */
	int node_count;
	mat4 *pose_locals;
	mat4 *pose_worlds;
	float *pose_trs;
	float *joint_mats;
	unsigned char *pose_done;
};

bool model_load(struct model *m, const char *path);
bool model_analyze(const char *path, struct model_info *out);
void model_use_pose(struct model *m, int anim);
void model_free(struct model *m);
void model_set_orientation(struct model *m, float rot_x, float rot_y, float rot_z);
int model_find_anim(struct model *m, const char *name);
float model_anim_duration(const struct model *m, int anim);
void model_draw_animated(struct renderer *r, struct model *m, vec3 pos,
			 float facing, float scale, int anim, float anim_time,
			 vec3 tint_mul);

#endif
