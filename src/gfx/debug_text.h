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
	float *verts;
};

bool debug_text_init(struct debug_text *t);
void debug_text_begin(struct debug_text *t, int width, int height);
void debug_text_add(struct debug_text *t, float x, float y, float scale, const char *fmt, ...);
void debug_text_end(struct debug_text *t);
void debug_text_shutdown(struct debug_text *t);

#endif
