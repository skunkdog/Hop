#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>

enum key {
	KEY_UNKNOWN = 0,
	KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J,
	KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T,
	KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z,
	KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9,
	KEY_SPACE, KEY_ESCAPE, KEY_TAB, KEY_ENTER,
	KEY_LEFT_SHIFT, KEY_LEFT_CONTROL, KEY_LEFT_ALT,
	KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
	KEY_COUNT
};

enum mouse_button {
	MOUSE_LEFT,
	MOUSE_RIGHT,
	MOUSE_MIDDLE,
	MOUSE_COUNT
};

#define INPUT_SCANCODE_MAX 512

struct input {
	bool keys[KEY_COUNT];
	bool prev_keys[KEY_COUNT];
	bool mouse[MOUSE_COUNT];
	bool prev_mouse[MOUSE_COUNT];
	float mouse_dx;
	float mouse_dy;
	float scroll;
	int cursor_x;
	int cursor_y;
	bool captured;
	/* Physical scancode -> logical key mapping so key release is matched
	 * even if the OS keyboard layout changes between press and release. */
	unsigned char scancode_key[INPUT_SCANCODE_MAX];
};

void input_end_frame(struct input *in);
bool input_down(const struct input *in, enum key key);
bool input_pressed(const struct input *in, enum key key);
bool input_mouse_down(const struct input *in, enum mouse_button button);
bool input_mouse_pressed(const struct input *in, enum mouse_button button);

#endif
