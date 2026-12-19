#include <math.h>
#include <string.h>

#include "config.h"
#include "core/input.h"

/* Call after the frame's events have been consumed; mouse deltas belong to
   exactly one frame. */
void input_end_frame(struct input *in)
{
	memcpy(in->prev_keys, in->keys, sizeof(in->keys));
	memcpy(in->prev_mouse, in->mouse, sizeof(in->mouse));
	memcpy(in->pad.prev_buttons, in->pad.buttons, sizeof(in->pad.buttons));
	in->mouse_dx = 0.0f;
	in->mouse_dy = 0.0f;
	in->scroll = 0.0f;
}

static void radial_deadzone(float x, float y, float deadzone,
			    float *out_x, float *out_y)
{
	float mag = sqrtf(x * x + y * y);
	float scaled;

	if (mag <= deadzone || mag < 1e-6f) {
		*out_x = 0.0f;
		*out_y = 0.0f;
		return;
	}
	scaled = (mag - deadzone) / (1.0f - deadzone);
	if (scaled > 1.0f)
		scaled = 1.0f;
	*out_x = (x / mag) * scaled;
	*out_y = (y / mag) * scaled;
}

static bool trigger_down(const struct pad_state *pad, enum pad_axis axis)
{
	float v = (pad->axes[axis] + 1.0f) * 0.5f;
	if (v < 0.0f) v = 0.0f;
	if (v > 1.0f) v = 1.0f;
	return v >= PAD_TRIGGER_THRESHOLD;
}

/* Merge a gamepad into the virtual keyboard/mouse state used by gameplay.
 * Keyboard and mouse polling runs first; controller actions OR on top so
 * both devices work at the same time. */
void input_apply_gamepad(struct input *in, const struct pad_state *pad, float dt)
{
	float lx, ly, rx, ry;
	bool left, right, up, down;

	if (!pad->connected) {
		in->pad.connected = false;
		memset(in->pad.buttons, 0, sizeof(in->pad.buttons));
		memset(in->pad.axes, 0, sizeof(in->pad.axes));
		return;
	}

	in->pad.connected = true;
	memcpy(in->pad.buttons, pad->buttons, sizeof(in->pad.buttons));
	memcpy(in->pad.axes, pad->axes, sizeof(in->pad.axes));

	radial_deadzone(pad->axes[PAD_AXIS_LEFT_X], pad->axes[PAD_AXIS_LEFT_Y],
			PAD_STICK_DEADZONE, &lx, &ly);
	radial_deadzone(pad->axes[PAD_AXIS_RIGHT_X], pad->axes[PAD_AXIS_RIGHT_Y],
			PAD_STICK_DEADZONE, &rx, &ry);

	left = lx < -0.10f || pad->buttons[PAD_BUTTON_DPAD_LEFT];
	right = lx > 0.10f || pad->buttons[PAD_BUTTON_DPAD_RIGHT];
	up = ly < -0.10f || pad->buttons[PAD_BUTTON_DPAD_UP];
	down = ly > 0.10f || pad->buttons[PAD_BUTTON_DPAD_DOWN];

	if (left) in->keys[KEY_A] = true;
	if (right) in->keys[KEY_D] = true;
	if (up) in->keys[KEY_W] = true;
	if (down) in->keys[KEY_S] = true;

	if (pad->buttons[PAD_BUTTON_A]) in->keys[KEY_SPACE] = true;
	if (pad->buttons[PAD_BUTTON_X]) in->mouse[MOUSE_LEFT] = true;
	if (pad->buttons[PAD_BUTTON_Y]) in->mouse[MOUSE_RIGHT] = true;
	if (pad->buttons[PAD_BUTTON_B] ||
	    trigger_down(pad, PAD_AXIS_LT) ||
	    trigger_down(pad, PAD_AXIS_RT))
		in->keys[KEY_F] = true;
	if (pad->buttons[PAD_BUTTON_RB]) in->keys[KEY_E] = true;
	if (pad->buttons[PAD_BUTTON_LB]) in->keys[KEY_Q] = true;
	if (pad->buttons[PAD_BUTTON_START]) in->keys[KEY_ESCAPE] = true;
	if (pad->buttons[PAD_BUTTON_BACK]) in->keys[KEY_R] = true;

	/* Right stick maps to the same mouse-delta camera path. */
	in->mouse_dx += rx * PAD_LOOK_SPEED * dt;
	in->mouse_dy += ry * PAD_LOOK_SPEED * PAD_LOOK_Y_SCALE * dt;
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

bool input_pad_down(const struct input *in, enum pad_button button)
{
	return in->pad.buttons[button];
}

bool input_pad_pressed(const struct input *in, enum pad_button button)
{
	return in->pad.buttons[button] && !in->pad.prev_buttons[button];
}

void input_text_push(struct input *in, unsigned int codepoint)
{
	if (!in || codepoint < 32 || codepoint > 126)
		return;
	if (in->text_len < (int)sizeof(in->text) - 1) {
		in->text[in->text_len++] = (char)codepoint;
		in->text[in->text_len] = '\0';
	}
}

void input_text_clear(struct input *in)
{
	if (!in)
		return;
	in->text_len = 0;
	in->text[0] = '\0';
}
