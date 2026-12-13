#ifndef DEBUG_TEXT_H
#define DEBUG_TEXT_H

#include <stdbool.h>

#include "gfx/shader.h"

#define DEBUG_TEXT_FIRST_CHAR 32
#define DEBUG_TEXT_NUM_CHARS 95

struct debug_text {
	struct shader shader;
	unsigned int vao;
	unsigned int vbo;
	unsigned int texture;
	float width;
	float height;
	int capacity; /* quads */
	int count;
	float *verts; /* 8 floats per vert: x,y,u,v,r,g,b,a; 6 verts per quad */
	/* baked glyph metrics (stbtt_bakedchar) */
	void *cdata;
	float bake_size;
	float ascent;
	float descent;
	float line_gap;
	bool font_ready;
};

bool debug_text_init(struct debug_text *t);
void debug_text_begin(struct debug_text *t, int width, int height);
void debug_text_add(struct debug_text *t, float x, float y, float scale, const char *fmt, ...);
void debug_text_add_color(struct debug_text *t, float x, float y, float scale,
			  float r, float g, float b, float a, const char *fmt, ...);
float debug_text_measure(struct debug_text *t, float scale, const char *text);
void debug_text_rect(struct debug_text *t, float x, float y, float w, float h,
		     float r, float g, float b, float a);
void debug_text_end(struct debug_text *t);
void debug_text_shutdown(struct debug_text *t);

#endif
