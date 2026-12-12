#include <cglm/cglm.h>

#include "config.h"
#include "core/log.h"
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

void renderer_draw(const struct renderer *r, const struct camera *cam, double time)
{
	mat4 proj, view, model;

	glViewport(0, 0, r->width, r->height);
	glClearColor(0.35f, 0.55f, 0.75f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	shader_use(&r->lit);
	shader_set_vec3(&r->lit, "u_light_dir", -0.4f, -1.0f, -0.35f);
	shader_set_vec3(&r->lit, "u_light_color", 0.85f, 0.82f, 0.75f);
	shader_set_float(&r->lit, "u_ambient", 0.35f);
	texture_bind(&r->checker, 0);
	shader_set_int(&r->lit, "u_tex", 0);

	/* Ground slab. */
	glm_mat4_identity(model);
	glm_translate(model, (vec3){ 0.0f, -0.5f, 0.0f });
	glm_scale(model, (vec3){ 40.0f, 1.0f, 40.0f });
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	mesh_draw(&r->cube);

	/* Floating reference cube. */
	glm_mat4_identity(model);
	glm_translate(model, (vec3){ 0.0f, 2.0f, 0.0f });
	glm_rotate_y(model, (float)time * 0.6f, model);
	glm_scale(model, (vec3){ 0.8f, 0.8f, 0.8f });
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	mesh_draw(&r->cube);

	camera_view(cam, view);
	camera_projection(cam, proj);
	shader_set_mat4(&r->lit, "u_view", &view[0][0]);
	shader_set_mat4(&r->lit, "u_proj", &proj[0][0]);
}

void renderer_shutdown(struct renderer *r)
{
	texture_destroy(&r->checker);
	mesh_destroy(&r->cube);
	shader_destroy(&r->lit);
}
