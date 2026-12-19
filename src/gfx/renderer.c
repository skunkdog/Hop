#include <stdio.h>

#include <cglm/cglm.h>

#include "config.h"
#include "core/log.h"
#include "gfx/gl.h"
#include "gfx/renderer.h"

static void scene_target_destroy(struct renderer *r)
{
	if (r->scene_msaa_fbo)
		glDeleteFramebuffers(1, &r->scene_msaa_fbo);
	if (r->scene_fbo)
		glDeleteFramebuffers(1, &r->scene_fbo);
	if (r->scene_msaa_color)
		glDeleteRenderbuffers(1, &r->scene_msaa_color);
	if (r->scene_msaa_depth)
		glDeleteRenderbuffers(1, &r->scene_msaa_depth);
	if (r->scene_depth)
		glDeleteRenderbuffers(1, &r->scene_depth);
	if (r->scene_color)
		glDeleteTextures(1, &r->scene_color);
	r->scene_msaa_fbo = 0;
	r->scene_fbo = 0;
	r->scene_msaa_color = 0;
	r->scene_msaa_depth = 0;
	r->scene_depth = 0;
	r->scene_color = 0;
	r->scene_draw_fbo = 0;
	r->scene_samples = 0;
	r->scene_ready = false;
}

static bool scene_target_create(struct renderer *r, int width, int height)
{
	GLint max_samples = 0;
	int samples;
	bool ok;

	if (width < 1) width = 1;
	if (height < 1) height = 1;
	scene_target_destroy(r);

	glGenTextures(1, &r->scene_color);
	glBindTexture(GL_TEXTURE_2D, r->scene_color);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0,
		     GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);

	glGenRenderbuffers(1, &r->scene_depth);
	glBindRenderbuffer(GL_RENDERBUFFER, r->scene_depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);

	glGenFramebuffers(1, &r->scene_fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, r->scene_fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
			       GL_TEXTURE_2D, r->scene_color, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
				  GL_RENDERBUFFER, r->scene_depth);
	ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

	glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
	samples = CRT_SCENE_SAMPLES;
	if (samples > max_samples) samples = max_samples;
	if (ok && samples > 1) {
		glGenFramebuffers(1, &r->scene_msaa_fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, r->scene_msaa_fbo);
		glGenRenderbuffers(1, &r->scene_msaa_color);
		glBindRenderbuffer(GL_RENDERBUFFER, r->scene_msaa_color);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8,
						 width, height);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
					  GL_RENDERBUFFER, r->scene_msaa_color);
		glGenRenderbuffers(1, &r->scene_msaa_depth);
		glBindRenderbuffer(GL_RENDERBUFFER, r->scene_msaa_depth);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24,
						 width, height);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
					  GL_RENDERBUFFER, r->scene_msaa_depth);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
			glDeleteFramebuffers(1, &r->scene_msaa_fbo);
			glDeleteRenderbuffers(1, &r->scene_msaa_color);
			glDeleteRenderbuffers(1, &r->scene_msaa_depth);
			r->scene_msaa_fbo = 0;
			r->scene_msaa_color = 0;
			r->scene_msaa_depth = 0;
			samples = 0;
		}
	}
	glBindRenderbuffer(GL_RENDERBUFFER, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	if (!ok) {
		scene_target_destroy(r);
		return false;
	}
	r->scene_samples = samples;
	r->scene_draw_fbo = r->scene_msaa_fbo ? r->scene_msaa_fbo : r->scene_fbo;
	r->scene_ready = true;
	return true;
}

static bool post_quad_create(struct renderer *r)
{
	static const float verts[] = {
		-1.0f, -1.0f, 0.0f, 0.0f,
		 1.0f, -1.0f, 1.0f, 0.0f,
		 1.0f,  1.0f, 1.0f, 1.0f,
		-1.0f, -1.0f, 0.0f, 0.0f,
		 1.0f,  1.0f, 1.0f, 1.0f,
		-1.0f,  1.0f, 0.0f, 1.0f,
	};

	glGenVertexArrays(1, &r->post_vao);
	glGenBuffers(1, &r->post_vbo);
	glBindVertexArray(r->post_vao);
	glBindBuffer(GL_ARRAY_BUFFER, r->post_vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(verts), verts, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
			      (void *)(2 * sizeof(float)));
	glBindVertexArray(0);
	return true;
}

bool renderer_init(struct renderer *r, int width, int height)
{
	r->width = width;
	r->height = height;
	r->scene_fbo = 0;
	r->scene_color = 0;
	r->scene_depth = 0;
	r->scene_msaa_fbo = 0;
	r->scene_msaa_color = 0;
	r->scene_msaa_depth = 0;
	r->scene_draw_fbo = 0;
	r->post_vao = 0;
	r->post_vbo = 0;
	r->scene_samples = 0;
	r->scene_ready = false;

	if (!shader_load(&r->lit, SHADER_DIR "/lit.vert", SHADER_DIR "/lit.frag"))
		return false;
	if (!shader_load(&r->fx, SHADER_DIR "/fx.vert", SHADER_DIR "/fx.frag"))
		return false;
	if (!shader_load(&r->post, SHADER_DIR "/post.vert", SHADER_DIR "/post.frag"))
		return false;
	if (!mesh_cube(&r->cube))
		return false;
	if (!mesh_disc(&r->disc, 24))
		return false;
	if (!texture_checker(&r->checker, 64, 8))
		return false;
	if (!texture_white(&r->white))
		return false;
	if (!post_quad_create(r))
		return false;
	if (!scene_target_create(r, width, height))
		log_warn("post-process scene target unavailable; drawing directly");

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
	if (r->post.program) {
		if (!scene_target_create(r, width, height))
			log_warn("post-process scene target unavailable after resize");
	}
}

void renderer_begin(const struct renderer *r, const struct camera *cam)
{
	mat4 proj, view;

	glBindFramebuffer(GL_FRAMEBUFFER, r->scene_ready ? r->scene_draw_fbo : 0);
	glViewport(0, 0, r->width, r->height);
	glClearColor(0.02f, 0.02f, 0.06f, 1.0f);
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

void renderer_present(struct renderer *r, bool crt_enabled, float curvature, float time)
{
	if (!r->scene_ready)
		return;

	if (r->scene_msaa_fbo) {
		glBindFramebuffer(GL_READ_FRAMEBUFFER, r->scene_msaa_fbo);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, r->scene_fbo);
		glBlitFramebuffer(0, 0, r->width, r->height,
				  0, 0, r->width, r->height,
				  GL_COLOR_BUFFER_BIT, GL_NEAREST);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, r->width, r->height);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);

	shader_use(&r->post);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, r->scene_color);
	shader_set_int(&r->post, "u_scene", 0);
	shader_set_float(&r->post, "u_enabled", crt_enabled ? 1.0f : 0.0f);
	shader_set_float(&r->post, "u_time", time);
	shader_set_float(&r->post, "u_scanline_count", CRT_SCANLINE_COUNT);
	shader_set_float(&r->post, "u_scanline_strength", CRT_SCANLINE_STRENGTH);
	shader_set_float(&r->post, "u_curvature", curvature);
	shader_set_float(&r->post, "u_vignette", CRT_VIGNETTE_STRENGTH);
	shader_set_float(&r->post, "u_aberration", CRT_ABERRATION);
	shader_set_float(&r->post, "u_noise", CRT_NOISE_STRENGTH);
	shader_set_float(&r->post, "u_flicker", CRT_FLICKER_STRENGTH);
	shader_set_float(&r->post, "u_flicker_speed", CRT_FLICKER_SPEED);
	glUniform3f(glGetUniformLocation(r->post.program, "u_tint"),
		    CRT_TINT_R, CRT_TINT_G, CRT_TINT_B);

	glBindVertexArray(r->post_vao);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D, 0);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);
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

void renderer_box_flat(const struct renderer *r, vec3 center, vec3 half, vec3 tint)
{
	mat4 model;
	vec3 size = { half[0] * 2.0f, half[1] * 2.0f, half[2] * 2.0f };

	glm_mat4_identity(model);
	glm_translate(model, center);
	glm_scale(model, size);

	shader_set_int(&r->lit, "u_skinned", 0);
	shader_set_mat4(&r->lit, "u_model", &model[0][0]);
	shader_set_vec3(&r->lit, "u_tint", tint[0], tint[1], tint[2]);
	texture_bind(&r->white, 0);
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

void renderer_fx_begin(const struct renderer *r, const struct camera *cam)
{
	mat4 view;
	mat4 proj;

	camera_view(cam, view);
	camera_projection(cam, proj);

	shader_use(&r->fx);
	shader_set_mat4(&r->fx, "u_view", &view[0][0]);
	shader_set_mat4(&r->fx, "u_proj", &proj[0][0]);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
}

void renderer_fx_end(const struct renderer *r)
{
	(void)r;
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void renderer_fx_box(const struct renderer *r, vec3 center, vec3 half, vec4 color)
{
	mat4 model;
	vec3 size = { half[0] * 2.0f, half[1] * 2.0f, half[2] * 2.0f };
	int loc;

	glm_mat4_identity(model);
	glm_translate(model, center);
	glm_scale(model, size);

	shader_use(&r->fx);
	shader_set_mat4(&r->fx, "u_model", &model[0][0]);
	loc = glGetUniformLocation(r->fx.program, "u_color");
	glUniform4f(loc, color[0], color[1], color[2], color[3]);
	mesh_draw(&r->cube);
}

void renderer_fx_beam(const struct renderer *r, vec3 start, vec3 end, float thickness, vec4 color)
{
	mat4 model;
	vec3 dir, mid, xaxis, yaxis, zaxis, up;
	float len;
	int loc;

	glm_vec3_sub(end, start, dir);
	len = glm_vec3_norm(dir);
	if (len < 0.0001f)
		return;
	glm_vec3_scale(dir, 1.0f / len, zaxis);
	glm_vec3_copy((vec3){0.0f, 1.0f, 0.0f}, up);
	if (fabsf(glm_vec3_dot(zaxis, up)) > 0.99f)
		glm_vec3_copy((vec3){1.0f, 0.0f, 0.0f}, up);
	glm_vec3_cross(up, zaxis, xaxis);
	glm_vec3_normalize(xaxis);
	glm_vec3_cross(zaxis, xaxis, yaxis);
	glm_vec3_normalize(yaxis);

	glm_vec3_add(start, end, mid);
	glm_vec3_scale(mid, 0.5f, mid);

	glm_mat4_identity(model);
	model[0][0] = xaxis[0]; model[0][1] = xaxis[1]; model[0][2] = xaxis[2];
	model[1][0] = yaxis[0]; model[1][1] = yaxis[1]; model[1][2] = yaxis[2];
	model[2][0] = zaxis[0]; model[2][1] = zaxis[1]; model[2][2] = zaxis[2];
	model[3][0] = mid[0];   model[3][1] = mid[1];   model[3][2] = mid[2];
	glm_scale(model, (vec3){ thickness * 2.0f, thickness * 2.0f, len });

	shader_use(&r->fx);
	shader_set_mat4(&r->fx, "u_model", &model[0][0]);
	loc = glGetUniformLocation(r->fx.program, "u_color");
	glUniform4f(loc, color[0], color[1], color[2], color[3]);
	mesh_draw(&r->cube);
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
	scene_target_destroy(r);
	if (r->post_vbo)
		glDeleteBuffers(1, &r->post_vbo);
	if (r->post_vao)
		glDeleteVertexArrays(1, &r->post_vao);
	r->post_vbo = 0;
	r->post_vao = 0;
	shader_destroy(&r->post);
	texture_destroy(&r->white);
	texture_destroy(&r->checker);
	mesh_destroy(&r->disc);
	mesh_destroy(&r->cube);
	shader_destroy(&r->fx);
	shader_destroy(&r->lit);
}
