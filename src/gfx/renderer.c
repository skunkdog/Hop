#include <stdio.h>

#include <cglm/cglm.h>

#include "config.h"
#include "gfx/gl.h"
#include "gfx/renderer.h"

bool renderer_init(struct renderer *r, int width, int height)
{
	r->width = width;
	r->height = height;

	if (!shader_load(&r->lit, SHADER_DIR "/lit.vert", SHADER_DIR "/lit.frag"))
		return false;
	if (!mesh_cube(&r->cube))
		return false;
	if (!mesh_disc(&r->disc, 24))
		return false;
	if (!texture_checker(&r->checker, 64, 8))
		return false;

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);
	glEnable(GL_MULTISAMPLE);
	return true;
}

void renderer_resize(struct renderer *r, int width, int height)
{
	if (width < 1)
		width = 1;
	if (height < 1)
		height = 1;
	r->width = width;
	r->height = height;
}

void renderer_begin(const struct renderer *r, const struct camera *cam)
{
	mat4 proj, view;

	glViewport(0, 0, r->width, r->height);
	glClearColor(0.45f, 0.65f, 0.85f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	shader_use(&r->lit);
	camera_view(cam, view);
	camera_projection(cam, proj);
	shader_set_mat4(&r->lit, "u_view", &view[0][0]);
	shader_set_mat4(&r->lit, "u_proj", &proj[0][0]);

	shader_set_vec3(&r->lit, "u_light_dir", -0.4f, -1.0f, -0.35f);
	shader_set_vec3(&r->lit, "u_light_color", 0.85f, 0.82f, 0.75f);
	shader_set_float(&r->lit, "u_ambient", 0.35f);
	shader_set_int(&r->lit, "u_skinned", 0);
	texture_bind(&r->checker, 0);
	shader_set_int(&r->lit, "u_tex", 0);
}

void renderer_box(const struct renderer *r, vec3 center, vec3 half, vec3 tint)
{
	mat4 model;
	/* The unit cube spans +/-0.5, so scale by the full extent. */
	vec3 size = { half[0] * 2.0f, half[1] * 2.0f, half[2] * 2.0f };

	glm_mat4_identity(model);
	glm_translate(model, center);
	glm_scale(model, size);

	shader_set_int(&r->lit, "u_skinned", 0);
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	shader_set_vec3(&r->lit, "u_tint", tint[0], tint[1], tint[2]);
	texture_bind(&r->checker, 0);
	mesh_draw(&r->cube);
}

void renderer_disc(const struct renderer *r, vec3 center, float radius, vec3 tint)
{
	mat4 model;
	vec3 scale = { radius * 2.0f, 1.0f, radius * 2.0f };

	glm_mat4_identity(model);
	glm_translate(model, center);
	glm_scale(model, scale);

	shader_set_int(&r->lit, "u_skinned", 0);
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	shader_set_vec3(&r->lit, "u_tint", tint[0], tint[1], tint[2]);
	texture_bind(&r->checker, 0);
	mesh_draw(&r->disc);
}

void renderer_mesh(const struct renderer *r, const struct mesh *mesh, mat4 model,
		   const struct texture *texture, vec3 tint)
{
	shader_set_int(&r->lit, "u_skinned", 0);
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	shader_set_vec3(&r->lit, "u_tint", tint[0], tint[1], tint[2]);
	texture_bind(texture, 0);
	glDisable(GL_CULL_FACE);
	mesh_draw(mesh);
	glEnable(GL_CULL_FACE);
}

void renderer_set_joints(const struct renderer *r, const float *joint_mats, int joint_count)
{
	if (!joint_mats || joint_count <= 0)
		return;
	if (joint_count > 64)
		joint_count = 64;
	shader_set_mat4_array(&r->lit, "u_joints[0]", joint_mats, joint_count);
}

void renderer_mesh_skinned(const struct renderer *r, const struct mesh *mesh, mat4 model,
			   const struct texture *texture, vec3 tint)
{
	shader_set_int(&r->lit, "u_skinned", 1);
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	shader_set_vec3(&r->lit, "u_tint", tint[0], tint[1], tint[2]);
	shader_set_int(&r->lit, "u_tex", 0);
	texture_bind(texture, 0);
	glDisable(GL_CULL_FACE);
	mesh_draw(mesh);
	glEnable(GL_CULL_FACE);
}

void renderer_shutdown(struct renderer *r)
{
	texture_destroy(&r->checker);
	mesh_destroy(&r->disc);
	mesh_destroy(&r->cube);
	shader_destroy(&r->lit);
}
