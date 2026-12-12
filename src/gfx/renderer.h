#ifndef RENDERER_H
#define RENDERER_H

#include <stdbool.h>

#include "gfx/camera.h"
#include "gfx/mesh.h"
#include "gfx/shader.h"
#include "gfx/texture.h"

struct renderer {
	struct shader lit;
	struct mesh cube;
	struct texture checker;
	int width;
	int height;
};

bool renderer_init(struct renderer *r, int width, int height);
void renderer_resize(struct renderer *r, int width, int height);
void renderer_draw(const struct renderer *r, const struct camera *cam, double time);
void renderer_shutdown(struct renderer *r);

#endif
