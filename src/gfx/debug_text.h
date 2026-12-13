#ifndef DEBUG_TEXT_H
#define DEBUG_TEXT_H

#include <stdbool.h>

#include "gfx/shader.h"

struct debug_text {
	struct shader shader;
	unsigned int vao;
	unsigned int vbo;
	float width;
	float height;
	int capacity;
	int count;
	float *verts; /* 6 floats per vert: x,y,r,g,b,a; 6 verts per quad */
};

bool debug_text_init(struct debug_text *t);
void debug_text_begin(struct debug_text *t, int width, int height);
void debug_text_add(struct debug_text *t, float x, float y, float scale, const char *fmt, ...);
void debug_text_add_color(struct debug_text *t, float x, float y, float scale,
			  float r, float g, float b, float a, const char *fmt, ...);
void debug_text_rect(struct debug_text *t, float x, float y, float w, float h,
		     float r, float g, float b, float a);
void debug_text_end(struct debug_text *t);
void debug_text_shutdown(struct debug_text *t);

#endif
