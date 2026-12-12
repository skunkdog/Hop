#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_easy_font.h"
#pragma GCC diagnostic pop

#include "core/log.h"
#include "gfx/debug_text.h"
#include "gfx/gl.h"
#include "gfx/shader.h"

static const char *text_vert =
	"#version 330 core\n"
	"layout(location = 0) in vec2 a_pos;\n"
	"uniform vec2 u_screen;\n"
	"void main()\n"
	"{\n"
	"	vec2 p = a_pos / u_screen;\n"
	"	gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);\n"
	"}\n";

static const char *text_frag =
	"#version 330 core\n"
	"out vec4 frag_color;\n"
	"void main()\n"
	"{\n"
	"	frag_color = vec4(1.0, 1.0, 1.0, 0.85);\n"
	"}\n";

bool debug_text_init(struct debug_text *t)
{
	t->capacity = 2048; /* quads */
	t->count = 0;
	stb_easy_font_spacing(-0.5f);
	t->verts = malloc((size_t)t->capacity * 6 * 2 * sizeof(float));
	if (!t->verts || !shader_compile(&t->shader, text_vert, text_frag))
		return false;

	glGenVertexArrays(1, &t->vao);
	glGenBuffers(1, &t->vbo);
	glBindVertexArray(t->vao);
	glBindBuffer(GL_ARRAY_BUFFER, t->vbo);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);
	glBindVertexArray(0);
	return true;
}

void debug_text_begin(struct debug_text *t, int width, int height)
{
	t->width = (float)width;
	t->height = (float)height;
	t->count = 0;
}

void debug_text_add(struct debug_text *t, float x, float y, float scale, const char *fmt, ...)
{
	char line[256];
	char quads[256 * 16 * 4];
	unsigned char color[4] = { 255, 255, 255, 255 };
	va_list ap;
	int n;

	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);

	n = stb_easy_font_print(x, y, line, color, quads, sizeof(quads));
	for (int i = 0; i < n && t->count < t->capacity; i++) {
		const float *q = (const float *)(quads + (size_t)i * 4 * 16);
		float *out = t->verts + (size_t)t->count * 12;
		int order[6] = { 0, 1, 2, 0, 2, 3 };

		for (int k = 0; k < 6; k++) {
			out[k * 2 + 0] = x + (q[order[k] * 4 + 0] - x) * scale;
			out[k * 2 + 1] = y + (q[order[k] * 4 + 1] - y) * scale;
		}
		t->count++;
	}
}

void debug_text_end(struct debug_text *t)
{
	if (t->count == 0)
		return;

	shader_use(&t->shader);
	glUniform2f(glGetUniformLocation(t->shader.program, "u_screen"),
		    t->width, t->height);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glBindVertexArray(t->vao);
	glBindBuffer(GL_ARRAY_BUFFER, t->vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)t->count * 6 * 2 * sizeof(float),
		     t->verts, GL_DYNAMIC_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, t->count * 6);
	glBindVertexArray(0);

	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glEnable(GL_DEPTH_TEST);
}

void debug_text_shutdown(struct debug_text *t)
{
	glDeleteBuffers(1, &t->vbo);
	glDeleteVertexArrays(1, &t->vao);
	shader_destroy(&t->shader);
	free(t->verts);
	t->verts = NULL;
}
