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
	KEY_BACKSPACE,
	KEY_COUNT
};

enum mouse_button {
	MOUSE_LEFT,
	MOUSE_RIGHT,
	MOUSE_MIDDLE,
	MOUSE_COUNT
};

#define INPUT_SCANCODE_MAX 512

enum pad_button {
	PAD_BUTTON_A,
	PAD_BUTTON_B,
	PAD_BUTTON_X,
	PAD_BUTTON_Y,
	PAD_BUTTON_LB,
	PAD_BUTTON_RB,
	PAD_BUTTON_BACK,
	PAD_BUTTON_START,
	PAD_BUTTON_DPAD_UP,
	PAD_BUTTON_DPAD_RIGHT,
	PAD_BUTTON_DPAD_DOWN,
	PAD_BUTTON_DPAD_LEFT,
	PAD_BUTTON_COUNT
};

enum pad_axis {
	PAD_AXIS_LEFT_X,
	PAD_AXIS_LEFT_Y,
	PAD_AXIS_RIGHT_X,
	PAD_AXIS_RIGHT_Y,
	PAD_AXIS_LT,
	PAD_AXIS_RT,
	PAD_AXIS_COUNT
};

/* Raw controller state. Triggers use GLFW's -1 (rest) .. +1 (pressed) range. */
struct pad_state {
	bool connected;
	bool buttons[PAD_BUTTON_COUNT];
	bool prev_buttons[PAD_BUTTON_COUNT];
	float axes[PAD_AXIS_COUNT];
};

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
	struct pad_state pad;
	/* Text typed since the UI last consumed it (for LAN address entry). */
	char text[32];
	int text_len;
};

void input_end_frame(struct input *in);
void input_apply_gamepad(struct input *in, const struct pad_state *pad, float dt);
bool input_down(const struct input *in, enum key key);
bool input_pressed(const struct input *in, enum key key);
bool input_mouse_down(const struct input *in, enum mouse_button button);
bool input_mouse_pressed(const struct input *in, enum mouse_button button);
bool input_pad_down(const struct input *in, enum pad_button button);
bool input_pad_pressed(const struct input *in, enum pad_button button);
void input_text_push(struct input *in, unsigned int codepoint);
void input_text_clear(struct input *in);

#endif
