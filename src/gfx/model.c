#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

#include "core/log.h"
#include "gfx/model.h"
#include "gfx/renderer.h"

static void mat4_from_cgltf(mat4 out, const cgltf_node *node)
{
	cgltf_float m[16];
	cgltf_node_transform_world(node, m);
	/* cgltf gives column-major floats; cglm mat4 is column-major too. */
	memcpy(out[0], m, sizeof(float) * 16);
}

static void load_primitive(struct model *m, const cgltf_primitive *prim, mat4 world)
{
	struct model_prim *p;
	const cgltf_accessor *apos = NULL;
	const cgltf_accessor *anrm = NULL;
	const cgltf_accessor *auv = NULL;
	float *verts = NULL;
	unsigned int *idx = NULL;
	size_t vcount, icount;

	if (m->prim_count >= MODEL_MAX_PRIMS) return;
	if (prim->type != cgltf_primitive_type_triangles) return;

	for (cgltf_size i = 0; i < prim->attributes_count; i++) {
		const cgltf_attribute *a = &prim->attributes[i];
		if (a->type == cgltf_attribute_type_position) apos = a->data;
		else if (a->type == cgltf_attribute_type_normal) anrm = a->data;
		else if (a->type == cgltf_attribute_type_texcoord && a->index == 0) auv = a->data;
	}
	if (!apos) return;

	vcount = apos->count;
	verts = (float *)malloc(vcount * 8 * sizeof(float));
	if (!verts) return;

	for (size_t i = 0; i < vcount; i++) {
		float pos[3] = {0,0,0}, nrm[3] = {0,1,0}, uv[2] = {0,0};
		vec4 v = {0,0,0,1}, vt;
		vec4 n4 = {0,1,0,0}, nt;
		cgltf_accessor_read_float(apos, i, pos, 3);
		if (anrm) cgltf_accessor_read_float(anrm, i, nrm, 3);
		if (auv) cgltf_accessor_read_float(auv, i, uv, 2);
		v[0]=pos[0]; v[1]=pos[1]; v[2]=pos[2];
		glm_mat4_mulv(world, v, vt);
		n4[0]=nrm[0]; n4[1]=nrm[1]; n4[2]=nrm[2]; n4[3]=0.0f;
		glm_mat4_mulv(world, n4, nt);
		/* bake world transform so drawing is predictable */
		verts[i*8+0] = vt[0];
		verts[i*8+1] = vt[1];
		verts[i*8+2] = vt[2];
		verts[i*8+3] = nt[0];
		verts[i*8+4] = nt[1];
		verts[i*8+5] = nt[2];
		verts[i*8+6] = uv[0];
		verts[i*8+7] = uv[1];
	}

	if (prim->indices) {
		icount = prim->indices->count;
		idx = (unsigned int *)malloc(icount * sizeof(unsigned int));
		if (!idx) { free(verts); return; }
		for (size_t i = 0; i < icount; i++)
			idx[i] = (unsigned int)cgltf_accessor_read_index(prim->indices, i);
	} else {
		icount = vcount;
		idx = (unsigned int *)malloc(icount * sizeof(unsigned int));
		if (!idx) { free(verts); return; }
		for (size_t i = 0; i < icount; i++) idx[i] = (unsigned int)i;
	}

	p = &m->prims[m->prim_count];
	memset(p, 0, sizeof(*p));
	glm_mat4_identity(p->local);
	glm_vec4_one(p->color);

	if (!mesh_upload(&p->mesh, verts, (int)vcount, idx, (int)icount)) {
		free(verts); free(idx); return;
	}
	free(verts);
	free(idx);

	p->has_tex = false;
	if (prim->material && prim->material->has_pbr_metallic_roughness) {
		const cgltf_pbr_metallic_roughness *pbr = &prim->material->pbr_metallic_roughness;
		p->color[0] = pbr->base_color_factor[0];
		p->color[1] = pbr->base_color_factor[1];
		p->color[2] = pbr->base_color_factor[2];
		p->color[3] = pbr->base_color_factor[3];
		if (pbr->base_color_texture.texture && pbr->base_color_texture.texture->image) {
			cgltf_image *img = pbr->base_color_texture.texture->image;
			if (img->buffer_view && img->buffer_view->buffer) {
				const unsigned char *bytes = (const unsigned char *)img->buffer_view->buffer->data + img->buffer_view->offset;
				size_t len = img->buffer_view->size;
				if (bytes && len > 0 && texture_from_memory(&p->tex, bytes, len))
					p->has_tex = true;
			}
		}
	}
	if (!p->has_tex) {
		texture_white(&p->tex);
		p->has_tex = true;
	}

	m->prim_count++;
}

static void process_node(struct model *m, const cgltf_node *node)
{
	mat4 world;
	if (node->mesh) {
		mat4_from_cgltf(world, node);
		for (cgltf_size i = 0; i < node->mesh->primitives_count; i++)
			load_primitive(m, &node->mesh->primitives[i], world);
	}
	for (cgltf_size i = 0; i < node->children_count; i++)
		process_node(m, node->children[i]);
}

bool model_load(struct model *m, const char *path)
{
	cgltf_options options = {0};
	cgltf_data *data = NULL;
	cgltf_result res;

	if (!m || !path) return false;
	memset(m, 0, sizeof(*m));
	m->height = 0.0f;

	res = cgltf_parse_file(&options, path, &data);
	if (res != cgltf_result_success) {
		log_warn("cgltf parse failed: %s (%d)", path, (int)res);
		return false;
	}
	res = cgltf_load_buffers(&options, data, path);
	if (res != cgltf_result_success) {
		log_warn("cgltf buffers failed: %s (%d)", path, (int)res);
		cgltf_free(data);
		return false;
	}

	/* compute overall bounds from all nodes */
	float minx=FLT_MAX,miny=FLT_MAX,minz=FLT_MAX;
	float maxx=-FLT_MAX,maxy=-FLT_MAX,maxz=-FLT_MAX;
	{
		for (cgltf_size ni = 0; ni < data->nodes_count; ni++) {
			cgltf_node *node = &data->nodes[ni];
			if (!node->mesh) continue;
			mat4 world;
			mat4_from_cgltf(world, node);
			for (cgltf_size pi = 0; pi < node->mesh->primitives_count; pi++) {
				cgltf_primitive *prim = &node->mesh->primitives[pi];
				const cgltf_accessor *apos = NULL;
				for (cgltf_size ai = 0; ai < prim->attributes_count; ai++)
					if (prim->attributes[ai].type == cgltf_attribute_type_position)
						apos = prim->attributes[ai].data;
				if (!apos) continue;
				for (cgltf_size vi = 0; vi < apos->count; vi++) {
					float pos[3] = {0,0,0}; vec4 v = {0,0,0,1}, vt;
					cgltf_accessor_read_float(apos, vi, pos, 3);
					v[0]=pos[0]; v[1]=pos[1]; v[2]=pos[2];
					glm_mat4_mulv(world, v, vt);
					if (vt[0] < minx) minx = vt[0];
					if (vt[0] > maxx) maxx = vt[0];
					if (vt[1] < miny) miny = vt[1];
					if (vt[1] > maxy) maxy = vt[1];
					if (vt[2] < minz) minz = vt[2];
					if (vt[2] > maxz) maxz = vt[2];
				}
			}
		}
		if (maxy > miny) m->height = maxy - miny;
	}

	/* load scene nodes */
	if (data->scene) {
		for (cgltf_size i = 0; i < data->scene->nodes_count; i++)
			process_node(m, data->scene->nodes[i]);
	} else {
		for (cgltf_size i = 0; i < data->nodes_count; i++)
			if (data->nodes[i].parent == NULL)
				process_node(m, &data->nodes[i]);
	}

	/* center XZ and ground Y so the model sits predictably at origin */
	if (m->prim_count > 0 && maxy > miny) {
		float cx = (minx + maxx) * 0.5f;
		float cz = (minz + maxz) * 0.5f;
		for (int i = 0; i < m->prim_count; i++) {
			glm_mat4_identity(m->prims[i].local);
			glm_translate(m->prims[i].local, (vec3){ -cx, -miny, -cz });
		}
		m->height = maxy - miny;
	}

	cgltf_free(data);

	if (m->prim_count == 0) {
		log_warn("model has no drawable primitives: %s", path);
		return false;
	}
	log_info("model loaded: %s (%d primitives, height %.3f)", path, m->prim_count, m->height);
	return true;
}

void model_free(struct model *m)
{
	if (!m) return;
	for (int i = 0; i < m->prim_count; i++) {
		mesh_destroy(&m->prims[i].mesh);
		texture_destroy(&m->prims[i].tex);
	}
	m->prim_count = 0;
}

void model_set_orientation(struct model *m, float rot_x, float rot_y, float rot_z)
{
	if (!m) return;
	m->rot[0] = rot_x;
	m->rot[1] = rot_y;
	m->rot[2] = rot_z;
}

int model_find_anim(struct model *m, const char *name)
{
	(void)m; (void)name;
	return -1;
}

void model_draw_animated(struct renderer *r, struct model *m, vec3 pos,
			 float facing, float scale, int anim, float anim_time)
{
	(void)anim; (void)anim_time;
	if (!m) return;
	for (int i = 0; i < m->prim_count; i++) {
		struct model_prim *p = &m->prims[i];
		mat4 modelm, tmp;
		glm_mat4_identity(modelm);
		glm_translate(modelm, pos);
		glm_rotate_y(modelm, facing, modelm);
		/* apply configured orientation */
		if (m->rot[0] != 0.0f) glm_rotate_x(modelm, m->rot[0], modelm);
		if (m->rot[1] != 0.0f) glm_rotate_y(modelm, m->rot[1], modelm);
		if (m->rot[2] != 0.0f) glm_rotate_z(modelm, m->rot[2], modelm);
		glm_scale_uni(modelm, scale);
		glm_mat4_mul(modelm, p->local, tmp);
		renderer_mesh(r, &p->mesh, tmp, &p->tex, (vec3){p->color[0], p->color[1], p->color[2]});
	}
}
