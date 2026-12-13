#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wtype-limits"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#pragma GCC diagnostic pop

#include "config.h"
#include "core/file.h"
#include "core/log.h"
#include "gfx/debug_text.h"
#include "gfx/gl.h"
#include "gfx/shader.h"

static const char *text_vert =
	"#version 330 core\n"
	"layout(location = 0) in vec2 a_pos;\n"
	"layout(location = 1) in vec2 a_uv;\n"
	"layout(location = 2) in vec4 a_color;\n"
	"out vec2 v_uv;\n"
	"out vec4 v_color;\n"
	"uniform vec2 u_screen;\n"
	"void main()\n"
	"{\n"
	"	vec2 p = a_pos / u_screen;\n"
	"	gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);\n"
	"	v_uv = a_uv;\n"
	"	v_color = a_color;\n"
	"}\n";

static const char *text_frag =
	"#version 330 core\n"
	"in vec2 v_uv;\n"
	"in vec4 v_color;\n"
	"out vec4 frag_color;\n"
	"uniform sampler2D u_tex;\n"
	"void main()\n"
	"{\n"
	"	float cov = 1.0;\n"
	"	if (v_uv.x >= -0.5) cov = texture(u_tex, v_uv).r;\n"
	"	frag_color = vec4(v_color.rgb, v_color.a * cov);\n"
	"}\n";

static bool load_font(struct debug_text *t)
{
	size_t size = 0;
	unsigned char *font = (unsigned char *)file_read(FONT_PATH, &size);
	unsigned char *bitmap;
	stbtt_bakedchar *cdata;
	int res;
	int ascent, descent, line_gap;

	t->font_ready = false;
	t->texture = 0;
	t->cdata = NULL;
	if (!font || size == 0) {
		log_error("font read failed: %s", FONT_PATH);
		free(font);
		return false;
	}

	bitmap = (unsigned char *)malloc((size_t)FONT_ATLAS_W * (size_t)FONT_ATLAS_H);
	cdata = (stbtt_bakedchar *)malloc(sizeof(stbtt_bakedchar) * DEBUG_TEXT_NUM_CHARS);
	if (!bitmap || !cdata) {
		free(bitmap);
		free(cdata);
		free(font);
		return false;
	}
	memset(bitmap, 0, (size_t)FONT_ATLAS_W * (size_t)FONT_ATLAS_H);

	res = stbtt_BakeFontBitmap(font, 0, FONT_BAKE_SIZE, bitmap,
				   FONT_ATLAS_W, FONT_ATLAS_H,
				   DEBUG_TEXT_FIRST_CHAR, DEBUG_TEXT_NUM_CHARS, cdata);
	if (res <= 0) {
		log_error("font bake failed: %s (res=%d, atlas too small?)", FONT_PATH, res);
		free(bitmap);
		free(cdata);
		free(font);
		return false;
	}

	/* Store font metrics for baseline alignment. */
	{
		stbtt_fontinfo info;
		float scale;

		if (stbtt_InitFont(&info, font, stbtt_GetFontOffsetForIndex(font, 0))) {
			scale = stbtt_ScaleForPixelHeight(&info, FONT_BAKE_SIZE);
			stbtt_GetFontVMetrics(&info, &ascent, &descent, &line_gap);
			t->ascent = (float)ascent * scale;
			t->descent = (float)descent * scale;
			t->line_gap = (float)line_gap * scale;
		} else {
			t->ascent = FONT_BAKE_SIZE * 0.8f;
			t->descent = -FONT_BAKE_SIZE * 0.2f;
			t->line_gap = 0.0f;
		}
	}

	glGenTextures(1, &t->texture);
	glBindTexture(GL_TEXTURE_2D, t->texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FONT_ATLAS_W, FONT_ATLAS_H, 0,
		     GL_RED, GL_UNSIGNED_BYTE, bitmap);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

	free(bitmap);
	free(font);
	t->cdata = cdata;
	t->bake_size = FONT_BAKE_SIZE;
	t->font_ready = true;
	log_info("font loaded: %s (bake %.0fpx, atlas %dx%d)", FONT_PATH, FONT_BAKE_SIZE, FONT_ATLAS_W, FONT_ATLAS_H);
	return true;
}

bool debug_text_init(struct debug_text *t)
{
	t->capacity = 4096; /* quads */
	t->count = 0;
	t->verts = (float *)malloc((size_t)t->capacity * 6 * 8 * sizeof(float));
	if (!t->verts)
		return false;
	if (!shader_compile(&t->shader, text_vert, text_frag)) {
		free(t->verts);
		t->verts = NULL;
		return false;
	}

	if (!load_font(t)) {
		/* Keep running (rects still work); text will be skipped. */
		unsigned char white = 255;
		log_error("debug_text: font unavailable, text disabled");
		glGenTextures(1, &t->texture);
		glBindTexture(GL_TEXTURE_2D, t->texture);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 1, 1, 0, GL_RED, GL_UNSIGNED_BYTE, &white);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glBindTexture(GL_TEXTURE_2D, 0);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	}

	glGenVertexArrays(1, &t->vao);
	glGenBuffers(1, &t->vbo);
	glBindVertexArray(t->vao);
	glBindBuffer(GL_ARRAY_BUFFER, t->vbo);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void *)(2 * sizeof(float)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void *)(4 * sizeof(float)));
	glBindVertexArray(0);
	return true;
}

void debug_text_begin(struct debug_text *t, int width, int height)
{
	t->width = (float)width;
	t->height = (float)height;
	t->count = 0;
}

static void push_quad_uv(struct debug_text *t, const float *xy, const float *uv,
			 float r, float g, float b, float a)
{
	static const int order[6] = { 0, 1, 2, 0, 2, 3 };
	float *out;
	int k;

	if (t->count >= t->capacity)
		return;
	out = t->verts + (size_t)t->count * 48;
	for (k = 0; k < 6; k++) {
		int idx = order[k];
		out[k * 8 + 0] = xy[idx * 2 + 0];
		out[k * 8 + 1] = xy[idx * 2 + 1];
		out[k * 8 + 2] = uv[idx * 2 + 0];
		out[k * 8 + 3] = uv[idx * 2 + 1];
		out[k * 8 + 4] = r;
		out[k * 8 + 5] = g;
		out[k * 8 + 6] = b;
		out[k * 8 + 7] = a;
	}
	t->count++;
}

void debug_text_rect(struct debug_text *t, float x, float y, float w, float h,
		     float r, float g, float b, float a)
{
	float xy[8] = { x, y, x + w, y, x + w, y + h, x, y + h };
	float uv[8] = { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };

	push_quad_uv(t, xy, uv, r, g, b, a);
}

static void add_text(struct debug_text *t, float x, float y, float scale,
		     float r, float g, float b, float a, const char *line)
{
	const stbtt_bakedchar *cdata = (const stbtt_bakedchar *)t->cdata;
	float s;
	float pen_x;
	float pen_y;
	float line_h;
	const unsigned char *p;

	if (!t->font_ready || !cdata || !line)
		return;
	s = scale / t->bake_size;
	if (s <= 0.0f)
		s = 1.0f;

	pen_x = 0.0f;
	pen_y = t->ascent;
	line_h = t->ascent - t->descent + t->line_gap;

	for (p = (const unsigned char *)line; *p; p++) {
		int ch = *p;
		stbtt_aligned_quad q;
		float xy[8];
		float uv[8];

		if (ch == '\n') {
			pen_x = 0.0f;
			pen_y += line_h;
			continue;
		}
		if (ch < DEBUG_TEXT_FIRST_CHAR || ch >= DEBUG_TEXT_FIRST_CHAR + DEBUG_TEXT_NUM_CHARS)
			ch = '?';

		stbtt_GetBakedQuad(cdata, FONT_ATLAS_W, FONT_ATLAS_H,
				   ch - DEBUG_TEXT_FIRST_CHAR, &pen_x, &pen_y, &q, 1);

		xy[0] = x + q.x0 * s; xy[1] = y + q.y0 * s;
		xy[2] = x + q.x1 * s; xy[3] = y + q.y0 * s;
		xy[4] = x + q.x1 * s; xy[5] = y + q.y1 * s;
		xy[6] = x + q.x0 * s; xy[7] = y + q.y1 * s;

		uv[0] = q.s0; uv[1] = q.t0;
		uv[2] = q.s1; uv[3] = q.t0;
		uv[4] = q.s1; uv[5] = q.t1;
		uv[6] = q.s0; uv[7] = q.t1;

		push_quad_uv(t, xy, uv, r, g, b, a);
	}
}

void debug_text_add_color(struct debug_text *t, float x, float y, float scale,
			  float r, float g, float b, float a, const char *fmt, ...)
{
	char line[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	add_text(t, x, y, scale, r, g, b, a, line);
}

float debug_text_measure(struct debug_text *t, float scale, const char *text)
{
	const stbtt_bakedchar *cdata = (const stbtt_bakedchar *)t->cdata;
	float s;
	float pen_x = 0.0f;
	float pen_y;
	const unsigned char *p;

	if (!t->font_ready || !cdata || !text)
		return 0.0f;
	s = scale / t->bake_size;
	if (s <= 0.0f)
		s = 1.0f;
	pen_y = t->ascent;
	for (p = (const unsigned char *)text; *p; p++) {
		int ch = *p;
		stbtt_aligned_quad q;

		if (ch == '\n')
			break;
		if (ch < DEBUG_TEXT_FIRST_CHAR || ch >= DEBUG_TEXT_FIRST_CHAR + DEBUG_TEXT_NUM_CHARS)
			ch = '?';
		stbtt_GetBakedQuad(cdata, FONT_ATLAS_W, FONT_ATLAS_H,
				   ch - DEBUG_TEXT_FIRST_CHAR, &pen_x, &pen_y, &q, 1);
	}
	return pen_x * s;
}

void debug_text_add(struct debug_text *t, float x, float y, float scale, const char *fmt, ...)
{
	char line[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(line, sizeof(line), fmt, ap);
	va_end(ap);
	add_text(t, x, y, scale, 1.0f, 1.0f, 1.0f, 0.92f, line);
}

void debug_text_end(struct debug_text *t)
{
	if (t->count == 0)
		return;

	shader_use(&t->shader);
	glUniform2f(glGetUniformLocation(t->shader.program, "u_screen"), t->width, t->height);
	glUniform1i(glGetUniformLocation(t->shader.program, "u_tex"), 0);

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	if (t->texture) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, t->texture);
	}

	glBindVertexArray(t->vao);
	glBindBuffer(GL_ARRAY_BUFFER, t->vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)t->count * 6 * 8 * sizeof(float),
		     t->verts, GL_DYNAMIC_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, t->count * 6);
	glBindVertexArray(0);

	glBindTexture(GL_TEXTURE_2D, 0);
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glEnable(GL_DEPTH_TEST);
}

void debug_text_shutdown(struct debug_text *t)
{
	if (t->texture) {
		glDeleteTextures(1, &t->texture);
		t->texture = 0;
	}
	glDeleteBuffers(1, &t->vbo);
	glDeleteVertexArrays(1, &t->vao);
	shader_destroy(&t->shader);
	free(t->cdata);
	t->cdata = NULL;
	free(t->verts);
	t->verts = NULL;
	t->font_ready = false;
}
