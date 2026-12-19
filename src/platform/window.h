#ifndef WINDOW_H
#define WINDOW_H

#include <stdbool.h>

#include "core/input.h"

struct window {
	void *handle;
	struct input *input;
	int width;
	int height;
	int fb_width;
	int fb_height;
};

bool window_init(struct window *w, struct input *in, int width, int height);
void window_poll(struct window *w, float dt);
bool window_open(const struct window *w);
void window_swap(struct window *w);
void window_capture(struct window *w, bool on);
void window_shutdown(struct window *w);

#endif
