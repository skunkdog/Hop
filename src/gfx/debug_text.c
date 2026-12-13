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
	"layout(location = 1) in vec4 a_color;\n"
	"out vec4 v_color;\n"
	"uniform vec2 u_screen;\n"
	"void main()\n"
	"{\n"
	"	vec2 p = a_pos / u_screen;\n"
	"	gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);\n"
	"	v_color = a_color;\n"
	"}\n";

static const char *text_frag =
	"#version 330 core\n"
	"in vec4 v_color;\n"
	"out vec4 frag_color;\n"
	"void main()\n"
	"{\n"
	"	frag_color = v_color;\n"
	"}\n";

bool debug_text_init(struct debug_text *t)
{
	t->capacity = 4096; /* quads */
	t->count = 0;
	stb_easy_font_spacing(-0.5f);
	t->verts = malloc((size_t)t->capacity * 6 * 6 * sizeof(float));
	if (!t->verts || !shader_compile(&t->shader, text_vert, text_frag))
		return false;

	glGenVertexArrays(1, &t->vao);
	glGenBuffers(1, &t->vbo);
	glBindVertexArray(t->vao);
	glBindBuffer(GL_ARRAY_BUFFER, t->vbo);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(2 * sizeof(float)));
	glBindVertexArray(0);
	return true;
}

void debug_text_begin(struct debug_text *t, int width, int height)
{
	t->width = (float)width;
	t->height = (float)height;
	t->count = 0;
}

static void push_quad(struct debug_text *t, const float *xy, float r, float g, float b, float a)
{
	static const int order[6] = { 0, 1, 2, 0, 2, 3 };
	float *out;
	int k;

	if (t->count >= t->capacity)
		return;
	out = t->verts + (size_t)t->count * 36;
	for (k = 0; k < 6; k++) {
		int idx = order[k];
		out[k * 6 + 0] = xy[idx * 2 + 0];
		out[k * 6 + 1] = xy[idx * 2 + 1];
		out[k * 6 + 2] = r;
		out[k * 6 + 3] = g;
		out[k * 6 + 4] = b;
		out[k * 6 + 5] = a;
	}
	t->count++;
}

void debug_text_rect(struct debug_text *t, float x, float y, float w, float h,
		     float r, float g, float b, float a)
{
	float xy[8] = {
		x, y,
		x + w, y,
		x + w, y + h,
		x, y + h
	};
	push_quad(t, xy, r, g, b, a);
}

void debug_text_add_color(struct debug_text *t, float x, float y, float scale,
			  float r, float g, float b, float a, const char *fmt, ...)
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
		float xy[8];
		int order_in[4] = { 0, 1, 2, 3 };
		int oi;

		for (oi = 0; oi < 4; oi++) {
			xy[oi * 2 + 0] = x + (q[order_in[oi] * 4 + 0] - x) * scale;
			xy[oi * 2 + 1] = y + (q[order_in[oi] * 4 + 1] - y) * scale;
		}
		push_quad(t, xy, r, g, b, a);
	}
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
		float xy[8];
		int oi;

		for (oi = 0; oi < 4; oi++) {
			xy[oi * 2 + 0] = x + (q[oi * 4 + 0] - x) * scale;
			xy[oi * 2 + 1] = y + (q[oi * 4 + 1] - y) * scale;
		}
		push_quad(t, xy, 1.0f, 1.0f, 1.0f, 0.85f);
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
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)t->count * 6 * 6 * sizeof(float),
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
