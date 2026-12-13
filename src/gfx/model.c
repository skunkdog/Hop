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

#define TRS_STRIDE 10 /* translation.xyz, rotation.xyzw, scale.xyz */

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static int node_index(const cgltf_data *data, const cgltf_node *node)
{
	if (!data || !node) return -1;
	return (int)(node - data->nodes);
}

/* World transform baked into a node's mesh (static props). */
static void mat4_from_cgltf(mat4 out, const cgltf_node *node)
{
	cgltf_float m[16];

	cgltf_node_transform_world(node, m);
	/* cgltf gives column-major floats; cglm mat4 is column-major too. */
	memcpy(out[0], m, sizeof(float) * 16);
}

static void node_local_matrix(const cgltf_node *node, mat4 out)
{
	cgltf_float m[16];

	cgltf_node_transform_local(node, m);
	memcpy(out[0], m, sizeof(float) * 16);
}

static void trs_from_node(const cgltf_node *node, float *t)
{
	if (node->has_translation) {
		t[0] = node->translation[0];
		t[1] = node->translation[1];
		t[2] = node->translation[2];
	} else {
		t[0] = t[1] = t[2] = 0.0f;
	}
	if (node->has_rotation) {
		t[3] = node->rotation[0];
		t[4] = node->rotation[1];
		t[5] = node->rotation[2];
		t[6] = node->rotation[3];
	} else {
		t[3] = t[4] = t[5] = 0.0f;
		t[6] = 1.0f;
	}
	if (node->has_scale) {
		t[7] = node->scale[0];
		t[8] = node->scale[1];
		t[9] = node->scale[2];
	} else {
		t[7] = t[8] = t[9] = 1.0f;
	}
}

static void local_from_trs(const float *t, mat4 out)
{
	mat4 T, R, S;
	vec3 trans = { t[0], t[1], t[2] };
	vec3 scl = { t[7], t[8], t[9] };
	versor q = { t[3], t[4], t[5], t[6] };

	glm_translate_make(T, trans);
	glm_quat_mat4(q, R);
	glm_scale_make(S, scl);
	/* local = T * R * S */
	glm_mat4_mul(T, R, out);
	glm_mat4_mul(out, S, out);
}

/* ------------------------------------------------------------------ */
/* Animation sampling                                                 */
/* ------------------------------------------------------------------ */

static void sample_channel(const cgltf_animation_sampler *s, float t, float *out, int n)
{
	cgltf_size count, i0 = 0, i1 = 0, o0, o1;
	float t0 = 0.0f, t1 = 0.0f, f;
	float v0[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float v1[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	bool cubic;

	if (!s || !s->input || !s->output || n <= 0 || n > 4)
		return;
	count = s->input->count;
	if (count == 0)
		return;

	if (t > 0.0f) {
		bool found = false;

		for (cgltf_size i = 0; i + 1 < count; i++) {
			float a = 0.0f, b = 0.0f;

			cgltf_accessor_read_float(s->input, i, &a, 1);
			cgltf_accessor_read_float(s->input, i + 1, &b, 1);
			if (t < b) {
				i0 = i;
				i1 = i + 1;
				found = true;
				break;
			}
		}
		if (!found)
			i0 = i1 = count - 1;
	}

	cubic = s->interpolation == cgltf_interpolation_type_cubic_spline;
	o0 = cubic ? i0 * 3 + 1 : i0;
	o1 = cubic ? i1 * 3 + 1 : i1;
	if (o0 >= s->output->count) o0 = s->output->count - 1;
	if (o1 >= s->output->count) o1 = s->output->count - 1;
	cgltf_accessor_read_float(s->output, o0, v0, n);

	if (i0 == i1 || s->interpolation == cgltf_interpolation_type_step) {
		memcpy(out, v0, sizeof(float) * (size_t)n);
		return;
	}

	cgltf_accessor_read_float(s->input, i0, &t0, 1);
	cgltf_accessor_read_float(s->input, i1, &t1, 1);
	f = (t1 > t0) ? (t - t0) / (t1 - t0) : 0.0f;
	f = clampf(f, 0.0f, 1.0f);
	cgltf_accessor_read_float(s->output, o1, v1, n);

	if (n == 4) {
		/* quaternion: slerp with shortest arc */
		float dot = v0[0] * v1[0] + v0[1] * v1[1] + v0[2] * v1[2] + v0[3] * v1[3];
		float len;

		if (dot < 0.0f) {
			for (int k = 0; k < 4; k++)
				v1[k] = -v1[k];
			dot = -dot;
		}
		if (dot > 0.9995f) {
			for (int k = 0; k < 4; k++)
				out[k] = v0[k] + f * (v1[k] - v0[k]);
		} else {
			float theta = acosf(clampf(dot, -1.0f, 1.0f));
			float st = sinf(theta);
			float a = sinf((1.0f - f) * theta) / st;
			float b = sinf(f * theta) / st;

			for (int k = 0; k < 4; k++)
				out[k] = a * v0[k] + b * v1[k];
		}
		len = sqrtf(out[0] * out[0] + out[1] * out[1] +
			    out[2] * out[2] + out[3] * out[3]);
		if (len > 1e-6f) {
			for (int k = 0; k < 4; k++)
				out[k] /= len;
		}
	} else {
		for (int k = 0; k < n; k++)
			out[k] = v0[k] + f * (v1[k] - v0[k]);
	}
}

static float animation_duration(const cgltf_animation *anim)
{
	float dur = 0.0f;

	for (cgltf_size i = 0; i < anim->samplers_count; i++) {
		const cgltf_animation_sampler *s = &anim->samplers[i];
		float last = 0.0f;

		if (s->input && s->input->count > 0) {
			cgltf_accessor_read_float(s->input, s->input->count - 1, &last, 1);
			if (last > dur)
				dur = last;
		}
	}
	return dur;
}

/* Resolve a node-local matrix for every node, applying `anim` at `time`.
 * `trs` is scratch storage of TRS_STRIDE floats per node. */
static void pose_locals(const cgltf_data *data, const cgltf_animation *anim,
			float time, mat4 *locals, float *trs)
{
	cgltf_size nc = data->nodes_count;

	for (cgltf_size i = 0; i < nc; i++)
		trs_from_node(&data->nodes[i], trs + i * TRS_STRIDE);

	if (anim && anim->channels_count > 0) {
		float dur = animation_duration(anim);
		float t = 0.0f;

		if (dur > 0.0f) {
			t = fmodf(time, dur);
			if (t < 0.0f)
				t += dur;
		}
		for (cgltf_size ci = 0; ci < anim->channels_count; ci++) {
			const cgltf_animation_channel *ch = &anim->channels[ci];
			float *node_trs;
			int ni;

			if (!ch->target_node || !ch->sampler)
				continue;
			ni = node_index(data, ch->target_node);
			if (ni < 0 || (cgltf_size)ni >= nc)
				continue;
			node_trs = trs + (size_t)ni * TRS_STRIDE;
			if (ch->target_path == cgltf_animation_path_type_translation)
				sample_channel(ch->sampler, t, node_trs, 3);
			else if (ch->target_path == cgltf_animation_path_type_rotation)
				sample_channel(ch->sampler, t, node_trs + 3, 4);
			else if (ch->target_path == cgltf_animation_path_type_scale)
				sample_channel(ch->sampler, t, node_trs + 7, 3);
		}
	}

	for (cgltf_size i = 0; i < nc; i++) {
		if (data->nodes[i].has_matrix)
			node_local_matrix(&data->nodes[i], locals[i]);
		else
			local_from_trs(trs + i * TRS_STRIDE, locals[i]);
	}
}

/* Compose node-local matrices into world matrices exactly once per node. */
static void world_rec(const cgltf_data *data, mat4 *locals, mat4 *worlds,
		      unsigned char *done, int i)
{
	const cgltf_node *node = &data->nodes[i];
	int pi = node->parent ? node_index(data, node->parent) : -1;

	if (done[i])
		return;
	if (pi >= 0 && (cgltf_size)pi < data->nodes_count) {
		world_rec(data, locals, worlds, done, pi);
		glm_mat4_mul(worlds[pi], locals[i], worlds[i]);
	} else {
		glm_mat4_copy(locals[i], worlds[i]);
	}
	done[i] = 1;
}

static void pose_worlds(const cgltf_data *data, mat4 *locals, mat4 *worlds,
			unsigned char *done)
{
	for (cgltf_size i = 0; i < data->nodes_count; i++)
		done[i] = 0;
	for (cgltf_size i = 0; i < data->nodes_count; i++)
		world_rec(data, locals, worlds, done, (int)i);
}

static void build_joint_matrices(struct model *m, const cgltf_data *data,
				 mat4 *worlds, float *out)
{
	for (int j = 0; j < m->joint_count; j++) {
		mat4 jm;
		int ni = m->joint_node[j];

		glm_mat4_identity(jm);
		if (ni >= 0 && (cgltf_size)ni < data->nodes_count) {
			glm_mat4_mul(worlds[ni], m->inv_bind[j], jm);
			if (m->has_skin_inv) {
				mat4 tmp;

				glm_mat4_mul(m->skin_inv, jm, tmp);
				glm_mat4_copy(tmp, jm);
			}
		}
		memcpy(out + (size_t)j * 16, jm[0], sizeof(float) * 16);
	}
}

/* ------------------------------------------------------------------ */
/* Mesh loading                                                       */
/* ------------------------------------------------------------------ */

static void load_texture_from_primitive(struct model_prim *p, const cgltf_primitive *prim)
{
	p->has_tex = false;
	if (prim->material && prim->material->has_pbr_metallic_roughness) {
		const cgltf_pbr_metallic_roughness *pbr = &prim->material->pbr_metallic_roughness;

		p->color[0] = pbr->base_color_factor[0];
		p->color[1] = pbr->base_color_factor[1];
		p->color[2] = pbr->base_color_factor[2];
		p->color[3] = pbr->base_color_factor[3];
		if (pbr->base_color_texture.texture && pbr->base_color_texture.texture->image) {
			cgltf_image *img = pbr->base_color_texture.texture->image;

			if (img->buffer_view && img->buffer_view->buffer && img->buffer_view->buffer->data) {
				const unsigned char *bytes =
					(const unsigned char *)img->buffer_view->buffer->data +
					img->buffer_view->offset;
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
}

static void load_static_primitive(struct model *m, const cgltf_primitive *prim, mat4 world)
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
	p->skinned = false;
	if (!mesh_upload(&p->mesh, verts, (int)vcount, idx, (int)icount)) {
		free(verts); free(idx); return;
	}
	free(verts); free(idx);
	load_texture_from_primitive(p, prim);
	m->prim_count++;
}

static void load_skinned_primitive(struct model *m, const cgltf_primitive *prim)
{
	struct model_prim *p;
	const cgltf_accessor *apos = NULL;
	const cgltf_accessor *anrm = NULL;
	const cgltf_accessor *auv = NULL;
	const cgltf_accessor *aj = NULL;
	const cgltf_accessor *aw = NULL;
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
		else if (a->type == cgltf_attribute_type_joints && a->index == 0) aj = a->data;
		else if (a->type == cgltf_attribute_type_weights && a->index == 0) aw = a->data;
	}
	if (!apos || !aj || !aw) return;

	vcount = apos->count;
	verts = (float *)malloc(vcount * 16 * sizeof(float));
	if (!verts) return;

	for (size_t i = 0; i < vcount; i++) {
		float pos[3] = {0,0,0}, nrm[3] = {0,1,0}, uv[2] = {0,0};
		float weights[4] = {1,0,0,0};
		cgltf_uint joints[4] = {0,0,0,0};
		float sum;

		cgltf_accessor_read_float(apos, i, pos, 3);
		if (anrm) cgltf_accessor_read_float(anrm, i, nrm, 3);
		if (auv) cgltf_accessor_read_float(auv, i, uv, 2);
		cgltf_accessor_read_uint(aj, i, joints, 4);
		cgltf_accessor_read_float(aw, i, weights, 4);
		sum = weights[0]+weights[1]+weights[2]+weights[3];
		if (sum > 1e-6f) {
			weights[0]/=sum; weights[1]/=sum; weights[2]/=sum; weights[3]/=sum;
		} else {
			weights[0]=1; weights[1]=weights[2]=weights[3]=0;
		}
		for (int k = 0; k < 4; k++)
			if (joints[k] >= (cgltf_uint)m->joint_count)
				joints[k] = 0;
		verts[i*16+0] = pos[0];
		verts[i*16+1] = pos[1];
		verts[i*16+2] = pos[2];
		verts[i*16+3] = nrm[0];
		verts[i*16+4] = nrm[1];
		verts[i*16+5] = nrm[2];
		verts[i*16+6] = uv[0];
		verts[i*16+7] = uv[1];
		verts[i*16+8] = (float)joints[0];
		verts[i*16+9] = (float)joints[1];
		verts[i*16+10] = (float)joints[2];
		verts[i*16+11] = (float)joints[3];
		verts[i*16+12] = weights[0];
		verts[i*16+13] = weights[1];
		verts[i*16+14] = weights[2];
		verts[i*16+15] = weights[3];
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
	p->skinned = true;
	if (!mesh_upload_skinned(&p->mesh, verts, (int)vcount, idx, (int)icount)) {
		free(verts); free(idx); return;
	}
	free(verts); free(idx);
	load_texture_from_primitive(p, prim);
	m->prim_count++;
	m->skinned = true;
}

static void process_node(struct model *m, const cgltf_node *node)
{
	if (node->mesh) {
		if (node->skin) {
			for (cgltf_size i = 0; i < node->mesh->primitives_count; i++)
				load_skinned_primitive(m, &node->mesh->primitives[i]);
		} else {
			mat4 world;

			mat4_from_cgltf(world, node);
			for (cgltf_size i = 0; i < node->mesh->primitives_count; i++)
				load_static_primitive(m, &node->mesh->primitives[i], world);
		}
	}
	for (cgltf_size i = 0; i < node->children_count; i++)
		process_node(m, node->children[i]);
}

static void setup_skin(struct model *m, cgltf_data *data)
{
	cgltf_skin *skin;

	if (data->skins_count == 0)
		return;
	skin = &data->skins[0];
	m->joint_count = (int)skin->joints_count;
	if (m->joint_count > MODEL_MAX_JOINTS)
		m->joint_count = MODEL_MAX_JOINTS;
	for (int i = 0; i < m->joint_count; i++) {
		m->joint_node[i] = node_index(data, skin->joints[i]);
		glm_mat4_identity(m->inv_bind[i]);
		if (skin->inverse_bind_matrices) {
			cgltf_float mat[16];

			cgltf_accessor_read_float(skin->inverse_bind_matrices, (cgltf_size)i, mat, 16);
			memcpy(m->inv_bind[i][0], mat, sizeof(float) * 16);
		}
	}
}

/* Locate inverse world transform of the first skinned mesh node. */
static void setup_skin_node(struct model *m, cgltf_data *data)
{
	for (cgltf_size i = 0; i < data->nodes_count; i++) {
		mat4 world;

		if (data->nodes[i].mesh && data->nodes[i].skin) {
			mat4_from_cgltf(world, &data->nodes[i]);
			glm_mat4_inv(world, m->skin_inv);
			m->has_skin_inv = true;
			return;
		}
	}
}

static void compute_static_bounds(struct model *m, cgltf_data *data)
{
	float minx=FLT_MAX,miny=FLT_MAX,minz=FLT_MAX;
	float maxx=-FLT_MAX,maxy=-FLT_MAX,maxz=-FLT_MAX;

	for (cgltf_size ni = 0; ni < data->nodes_count; ni++) {
		cgltf_node *node = &data->nodes[ni];

		if (!node->mesh || node->skin) continue;
		{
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
					float pos[3] = {0,0,0};
					vec4 v = {0,0,0,1}, vt;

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
	}
	if (maxy > miny) {
		m->height = maxy - miny;
		m->pose_min[0] = minx;
		m->pose_min[1] = miny;
		m->pose_min[2] = minz;
		m->pose_max[0] = maxx;
		m->pose_max[1] = maxy;
		m->pose_max[2] = maxz;
	}
	/* Center static props on XZ and rest them on the ground. */
	if (m->prim_count > 0 && maxy > miny) {
		float cx = (minx + maxx) * 0.5f;
		float cz = (minz + maxz) * 0.5f;

		for (int i = 0; i < m->prim_count; i++) {
			glm_mat4_identity(m->prims[i].local);
			glm_translate(m->prims[i].local, (vec3){ -cx, -miny, -cz });
		}
	}
}

/* Compute bounds of the skinned mesh in the given animation (or bind pose). */
static bool compute_pose_bounds(struct model *m, const cgltf_data *data, int anim_index,
				vec3 out_min, vec3 out_max)
{
	const cgltf_animation *anim = NULL;
	float minx=FLT_MAX,miny=FLT_MAX,minz=FLT_MAX;
	float maxx=-FLT_MAX,maxy=-FLT_MAX,maxz=-FLT_MAX;
	bool any = false;

	if (!m->pose_locals || !m->pose_worlds || !m->pose_trs ||
	    !m->pose_done || !m->joint_mats || data->nodes_count == 0)
		return false;
	if (anim_index >= 0 && (cgltf_size)anim_index < data->animations_count)
		anim = &data->animations[anim_index];

	pose_locals(data, anim, 0.0f, m->pose_locals, m->pose_trs);
	pose_worlds(data, m->pose_locals, m->pose_worlds, m->pose_done);
	build_joint_matrices(m, data, m->pose_worlds, m->joint_mats);

	for (cgltf_size ni = 0; ni < data->nodes_count; ni++) {
		const cgltf_node *node = &data->nodes[ni];
		const cgltf_accessor *apos = NULL;
		const cgltf_accessor *aj = NULL;
		const cgltf_accessor *aw = NULL;

		if (!node->mesh || !node->skin) continue;
		for (cgltf_size pi = 0; pi < node->mesh->primitives_count; pi++) {
			const cgltf_primitive *prim = &node->mesh->primitives[pi];

			apos = aj = aw = NULL;
			for (cgltf_size ai = 0; ai < prim->attributes_count; ai++) {
				const cgltf_attribute *a = &prim->attributes[ai];

				if (a->type == cgltf_attribute_type_position) apos = a->data;
				else if (a->type == cgltf_attribute_type_joints && a->index == 0) aj = a->data;
				else if (a->type == cgltf_attribute_type_weights && a->index == 0) aw = a->data;
			}
			if (!apos || !aj || !aw) continue;
			for (cgltf_size vi = 0; vi < apos->count; vi++) {
				float pos[3] = {0,0,0}, weights[4] = {1,0,0,0};
				cgltf_uint joints[4] = {0,0,0,0};
				vec4 p, acc = {0,0,0,0};
				float wsum;

				cgltf_accessor_read_float(apos, vi, pos, 3);
				cgltf_accessor_read_uint(aj, vi, joints, 4);
				cgltf_accessor_read_float(aw, vi, weights, 4);
				wsum = weights[0]+weights[1]+weights[2]+weights[3];
				if (wsum <= 1e-6f) { weights[0] = 1; weights[1] = weights[2] = weights[3] = 0; wsum = 1; }
				p[0] = pos[0]; p[1] = pos[1]; p[2] = pos[2]; p[3] = 1.0f;
				for (int k = 0; k < 4; k++) {
					unsigned int j = joints[k];
					vec4 tmp;
					mat4 jm;

					if (weights[k] <= 0.0f) continue;
					if (j >= (unsigned int)m->joint_count) j = 0;
					memcpy(jm[0], m->joint_mats + (size_t)j * 16, sizeof(float) * 16);
					glm_mat4_mulv(jm, p, tmp);
					for (int c = 0; c < 4; c++)
						acc[c] += (weights[k] / wsum) * tmp[c];
				}
				if (acc[0] < minx) minx = acc[0];
				if (acc[0] > maxx) maxx = acc[0];
				if (acc[1] < miny) miny = acc[1];
				if (acc[1] > maxy) maxy = acc[1];
				if (acc[2] < minz) minz = acc[2];
				if (acc[2] > maxz) maxz = acc[2];
				any = true;
			}
		}
	}

	if (!any || maxy <= miny)
		return false;
	out_min[0] = minx; out_min[1] = miny; out_min[2] = minz;
	out_max[0] = maxx; out_max[1] = maxy; out_max[2] = maxz;
	return true;
}

/* Pick the pose used for scale/grounding: an idle-ish clip when available. */
static int pick_reference_anim(const cgltf_data *data)
{
	static const char *prefs[] = { "idle head center", "idle", "stand", "a pose" };

	for (size_t p = 0; p < sizeof(prefs) / sizeof(prefs[0]); p++) {
		for (cgltf_size i = 0; i < data->animations_count; i++) {
			const char *n = data->animations[i].name;

			if (!n) continue;
			{
				size_t nlen = strlen(n), plen = strlen(prefs[p]);

				if (plen == 0 || nlen < plen) continue;
				for (size_t s = 0; s + plen <= nlen; s++) {
					size_t k = 0;

					while (k < plen) {
						char a = n[s + k], b = prefs[p][k];

						if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
						if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
						if (a != b) break;
						k++;
					}
					if (k == plen)
						return (int)i;
				}
			}
		}
	}
	if (data->animations_count > 0)
		return 0;
	return -1;
}

static bool alloc_pose_scratch(struct model *m, cgltf_size node_count)
{
	if (node_count == 0)
		return false;
	m->node_count = (int)node_count;
	m->pose_locals = (mat4 *)calloc(node_count, sizeof(mat4));
	m->pose_worlds = (mat4 *)calloc(node_count, sizeof(mat4));
	m->pose_trs = (float *)calloc(node_count * TRS_STRIDE, sizeof(float));
	m->pose_done = (unsigned char *)calloc(node_count, 1);
	m->joint_mats = (float *)calloc((size_t)(m->joint_count > 0 ? m->joint_count : 1) * 16,
					sizeof(float));
	if (!m->pose_locals || !m->pose_worlds || !m->pose_trs ||
	    !m->pose_done || !m->joint_mats)
		return false;
	return true;
}

static void free_pose_scratch(struct model *m)
{
	free(m->pose_locals); m->pose_locals = NULL;
	free(m->pose_worlds); m->pose_worlds = NULL;
	free(m->pose_trs);    m->pose_trs = NULL;
	free(m->pose_done);   m->pose_done = NULL;
	free(m->joint_mats);  m->joint_mats = NULL;
	m->node_count = 0;
}

/* Release every loaded primitive's GPU resources (safe to call repeatedly). */
static void release_prims(struct model *m)
{
	for (int i = 0; i < m->prim_count; i++) {
		mesh_destroy(&m->prims[i].mesh);
		texture_destroy(&m->prims[i].tex);
	}
	m->prim_count = 0;
}

bool model_load(struct model *m, const char *path)
{
	cgltf_options options = {0};
	cgltf_data *data = NULL;
	cgltf_result res;

	if (!m || !path)
		return false;
	memset(m, 0, sizeof(*m));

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

	/* Skin must be set up before loading primitives so joint indices are
	 * not clamped to 0 by a not-yet-known joint_count. */
	setup_skin(m, data);
	setup_skin_node(m, data);

	if (data->scene) {
		for (cgltf_size i = 0; i < data->scene->nodes_count; i++)
			process_node(m, data->scene->nodes[i]);
	} else {
		for (cgltf_size i = 0; i < data->nodes_count; i++)
			if (data->nodes[i].parent == NULL)
				process_node(m, &data->nodes[i]);
	}

	if (m->prim_count == 0) {
		log_warn("model has no drawable primitives: %s", path);
		release_prims(m);
		cgltf_free(data);
		return false;
	}

	if (m->skinned) {
		if (!alloc_pose_scratch(m, data->nodes_count)) {
			log_warn("model pose scratch allocation failed: %s", path);
			free_pose_scratch(m);
			release_prims(m);
			cgltf_free(data);
			return false;
		}
		m->ref_anim = pick_reference_anim(data);
		if (!compute_pose_bounds(m, data, m->ref_anim, m->pose_min, m->pose_max))
			compute_static_bounds(m, data);
		else if (m->pose_max[1] > m->pose_min[1])
			m->height = m->pose_max[1] - m->pose_min[1];
		m->gltf = data;
		log_info("model loaded: %s (%d prims, height %.3f, skinned, joints=%d, anims=%zu, ref=%d)",
			 path, m->prim_count, m->height, m->joint_count,
			 data->animations_count, m->ref_anim);
	} else {
		compute_static_bounds(m, data);
		log_info("model loaded: %s (%d prims, height %.3f, static)",
			 path, m->prim_count, m->height);
		cgltf_free(data);
		m->gltf = NULL;
	}
	return true;
}

bool model_analyze(const char *path, struct model_info *out)
{
	cgltf_options options = {0};
	cgltf_data *data = NULL;
	cgltf_result res;
	struct model tmp;
	int ref;

	if (!path || !out)
		return false;
	memset(out, 0, sizeof(*out));
	memset(&tmp, 0, sizeof(tmp));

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

	tmp.gltf = data;
	setup_skin(&tmp, data);
	setup_skin_node(&tmp, data);

	for (cgltf_size i = 0; i < data->nodes_count; i++) {
		if (!data->nodes[i].mesh) continue;
		out->prim_count += (int)data->nodes[i].mesh->primitives_count;
		if (data->nodes[i].skin)
			out->skinned = true;
	}
	out->joint_count = tmp.joint_count;
	out->anim_count = (int)data->animations_count;
	ref = pick_reference_anim(data);
	out->ref_anim = ref;

	if (tmp.joint_count > 0 && out->prim_count > 0) {
		if (alloc_pose_scratch(&tmp, data->nodes_count) &&
		    compute_pose_bounds(&tmp, data, ref, tmp.pose_min, tmp.pose_max)) {
			tmp.height = tmp.pose_max[1] - tmp.pose_min[1];
			glm_vec3_copy(tmp.pose_min, out->bounds_min);
			glm_vec3_copy(tmp.pose_max, out->bounds_max);
			out->height = tmp.height;
		}
		/* Exercise every clip at its start pose so broken data is caught early. */
		if (tmp.pose_locals) {
			for (cgltf_size a = 0; a < data->animations_count; a++) {
				vec3 mn, mx;
				bool ok = compute_pose_bounds(&tmp, data, (int)a, mn, mx);

				if (!ok)
					continue;
				if (!isfinite(mn[0]) || !isfinite(mn[1]) || !isfinite(mn[2]) ||
				    !isfinite(mx[0]) || !isfinite(mx[1]) || !isfinite(mx[2]))
					continue;
				if (mx[1] - mn[1] < 0.01f)
					continue;
				out->anims_ok++;
			}
			out->anims_checked = (int)data->animations_count;
		}
		free_pose_scratch(&tmp);
	} else if (tmp.prim_count == 0) {
		/* static model: reuse the bounds helper (no GL required) */
		tmp.prim_count = 0;
		compute_static_bounds(&tmp, data);
		glm_vec3_copy(tmp.pose_min, out->bounds_min);
		glm_vec3_copy(tmp.pose_max, out->bounds_max);
		out->height = tmp.height;
	}

	cgltf_free(data);
	return out->prim_count > 0 && out->height > 0.0f;
}

void model_use_pose(struct model *m, int anim)
{
	cgltf_data *data;

	if (!m || !m->gltf)
		return;
	data = (cgltf_data *)m->gltf;
	if (!compute_pose_bounds(m, data, anim, m->pose_min, m->pose_max))
		return;
	if (m->pose_max[1] > m->pose_min[1])
		m->height = m->pose_max[1] - m->pose_min[1];
	m->ref_anim = anim;
}

void model_free(struct model *m)
{
	if (!m) return;
	release_prims(m);
	if (m->gltf) {
		cgltf_free((cgltf_data *)m->gltf);
		m->gltf = NULL;
	}
	free_pose_scratch(m);
	m->prim_count = 0;
	m->skinned = false;
	m->joint_count = 0;
	m->height = 0.0f;
	m->has_skin_inv = false;
}

void model_set_orientation(struct model *m, float rot_x, float rot_y, float rot_z)
{
	if (!m) return;
	m->rot[0] = rot_x;
	m->rot[1] = rot_y;
	m->rot[2] = rot_z;
}

static bool name_contains_ci(const char *hay, const char *needle)
{
	size_t nlen;

	if (!hay || !needle) return false;
	nlen = strlen(needle);
	if (nlen == 0) return true;
	for (const char *p = hay; *p; p++) {
		size_t i = 0;

		while (needle[i] && p[i]) {
			char a = p[i], b = needle[i];

			if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
			if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
			if (a != b) break;
			i++;
		}
		if (i == nlen) return true;
	}
	return false;
}

int model_find_anim(struct model *m, const char *name)
{
	cgltf_data *data;

	if (!m || !m->gltf || !name) return -1;
	data = (cgltf_data *)m->gltf;
	for (cgltf_size i = 0; i < data->animations_count; i++) {
		const char *n = data->animations[i].name ? data->animations[i].name : "";

		if (strlen(n) == strlen(name) && name_contains_ci(n, name))
			return (int)i;
	}
	for (cgltf_size i = 0; i < data->animations_count; i++) {
		const char *n = data->animations[i].name ? data->animations[i].name : "";

		if (name_contains_ci(n, name))
			return (int)i;
	}
	return -1;
}

float model_anim_duration(const struct model *m, int anim)
{
	const cgltf_data *data;

	if (!m || !m->gltf || anim < 0)
		return 0.0f;
	data = (const cgltf_data *)m->gltf;
	if ((cgltf_size)anim >= data->animations_count)
		return 0.0f;
	return animation_duration(&data->animations[anim]);
}

void model_draw_animated(struct renderer *r, struct model *m, vec3 pos,
			 float facing, float scale, int anim, float anim_time,
			 vec3 tint_mul)
{
	if (!m) return;

	if (m->skinned && m->gltf && m->pose_locals) {
		cgltf_data *data = (cgltf_data *)m->gltf;
		const cgltf_animation *a = NULL;
		mat4 modelm, offset;
		float cx, cz;

		if (anim >= 0 && (cgltf_size)anim < data->animations_count)
			a = &data->animations[anim];

		pose_locals(data, a, anim_time, m->pose_locals, m->pose_trs);
		pose_worlds(data, m->pose_locals, m->pose_worlds, m->pose_done);
		build_joint_matrices(m, data, m->pose_worlds, m->joint_mats);
		renderer_set_joints(r, m->joint_mats, m->joint_count);

		/* Ground the reference pose at pos and center it on X/Z. */
		cx = (m->pose_min[0] + m->pose_max[0]) * 0.5f;
		cz = (m->pose_min[2] + m->pose_max[2]) * 0.5f;
		glm_translate_make(offset, (vec3){ -cx, -m->pose_min[1], -cz });

		glm_mat4_identity(modelm);
		glm_translate(modelm, pos);
		glm_rotate_y(modelm, facing, modelm);
		if (m->rot[0] != 0.0f) glm_rotate_x(modelm, m->rot[0], modelm);
		if (m->rot[1] != 0.0f) glm_rotate_y(modelm, m->rot[1], modelm);
		if (m->rot[2] != 0.0f) glm_rotate_z(modelm, m->rot[2], modelm);
		glm_scale_uni(modelm, scale);
		glm_mat4_mul(modelm, offset, modelm);

		for (int i = 0; i < m->prim_count; i++) {
			struct model_prim *p = &m->prims[i];
			vec3 tint = { p->color[0] * tint_mul[0], p->color[1] * tint_mul[1], p->color[2] * tint_mul[2] };

			if (p->skinned) {
				renderer_mesh_skinned(r, &p->mesh, modelm, &p->tex, tint);
			} else {
				mat4 tmp;

				glm_mat4_mul(modelm, p->local, tmp);
				renderer_mesh(r, &p->mesh, tmp, &p->tex, tint);
			}
		}
		return;
	}

	/* static draw */
	for (int i = 0; i < m->prim_count; i++) {
		struct model_prim *p = &m->prims[i];
		mat4 modelm, tmp;
		vec3 tint = { p->color[0] * tint_mul[0], p->color[1] * tint_mul[1], p->color[2] * tint_mul[2] };

		glm_mat4_identity(modelm);
		glm_translate(modelm, pos);
		glm_rotate_y(modelm, facing, modelm);
		if (m->rot[0] != 0.0f) glm_rotate_x(modelm, m->rot[0], modelm);
		if (m->rot[1] != 0.0f) glm_rotate_y(modelm, m->rot[1], modelm);
		if (m->rot[2] != 0.0f) glm_rotate_z(modelm, m->rot[2], modelm);
		glm_scale_uni(modelm, scale);
		glm_mat4_mul(modelm, p->local, tmp);
		renderer_mesh(r, &p->mesh, tmp, &p->tex, tint);
	}
}
