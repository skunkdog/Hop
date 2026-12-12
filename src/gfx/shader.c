#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/file.h"
#include "core/log.h"
#include "gfx/gl.h"
#include "gfx/shader.h"

static unsigned int compile_stage(unsigned int type, const char *src, const char *name)
{
	unsigned int stage = glCreateShader(type);
	int ok = 0;

	glShaderSource(stage, 1, &src, NULL);
	glCompileShader(stage);
	glGetShaderiv(stage, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[2048];

		glGetShaderInfoLog(stage, sizeof(log), NULL, log);
		log_error("%s: %s", name, log);
		glDeleteShader(stage);
		return 0;
	}
	return stage;
}

bool shader_compile(struct shader *s, const char *vert_src, const char *frag_src)
{
	unsigned int vert, frag;
	int ok = 0;

	vert = compile_stage(GL_VERTEX_SHADER, vert_src, "vertex shader");
	if (!vert)
		return false;
	frag = compile_stage(GL_FRAGMENT_SHADER, frag_src, "fragment shader");
	if (!frag) {
		glDeleteShader(vert);
		return false;
	}

	s->program = glCreateProgram();
	glAttachShader(s->program, vert);
	glAttachShader(s->program, frag);
	glLinkProgram(s->program);
	glGetProgramiv(s->program, GL_LINK_STATUS, &ok);
	glDeleteShader(vert);
	glDeleteShader(frag);
	if (!ok) {
		char log[2048];

		glGetProgramInfoLog(s->program, sizeof(log), NULL, log);
		log_error("link: %s", log);
		glDeleteProgram(s->program);
		s->program = 0;
		return false;
	}
	return true;
}

bool shader_load(struct shader *s, const char *vert_path, const char *frag_path)
{
	char *vert_src, *frag_src;
	bool ok;

	vert_src = file_read(vert_path, NULL);
	if (!vert_src)
		return false;
	frag_src = file_read(frag_path, NULL);
	if (!frag_src) {
		free(vert_src);
		return false;
	}

	ok = shader_compile(s, vert_src, frag_src);
	free(vert_src);
	free(frag_src);
	return ok;
}

void shader_use(const struct shader *s)
{
	glUseProgram(s->program);
}

void shader_set_mat4(const struct shader *s, const char *name, const float *m)
{
	glUniformMatrix4fv(glGetUniformLocation(s->program, name), 1, GL_FALSE, m);
}

void shader_set_vec3(const struct shader *s, const char *name, float x, float y, float z)
{
	glUniform3f(glGetUniformLocation(s->program, name), x, y, z);
}

void shader_set_int(const struct shader *s, const char *name, int v)
{
	glUniform1i(glGetUniformLocation(s->program, name), v);
}

void shader_set_float(const struct shader *s, const char *name, float v)
{
	glUniform1f(glGetUniformLocation(s->program, name), v);
}

void shader_set_mat4_array(const struct shader *s, const char *name, const float *m, int count)
{
	glUniformMatrix4fv(glGetUniformLocation(s->program, name), count, GL_FALSE, m);
}

void shader_destroy(struct shader *s)
{
	glDeleteProgram(s->program);
	s->program = 0;
}
