#include <string.h>

#include "core/input.h"

/* Call after the frame's events have been consumed; mouse deltas belong to
   exactly one frame. */
void input_end_frame(struct input *in)
{
	memcpy(in->prev_keys, in->keys, sizeof(in->keys));
	memcpy(in->prev_mouse, in->mouse, sizeof(in->mouse));
	in->mouse_dx = 0.0f;
	in->mouse_dy = 0.0f;
	in->scroll = 0.0f;
}

bool input_down(const struct input *in, enum key key)
{
	return in->keys[key];
}

bool input_pressed(const struct input *in, enum key key)
{
	return in->keys[key] && !in->prev_keys[key];
}

bool input_mouse_down(const struct input *in, enum mouse_button button)
{
	return in->mouse[button];
}

bool input_mouse_pressed(const struct input *in, enum mouse_button button)
{
	return in->mouse[button] && !in->prev_mouse[button];
}
