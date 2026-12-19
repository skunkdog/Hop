#include <stddef.h>
#include <string.h>

#include <GLFW/glfw3.h>

#include "core/input.h"
#include "core/log.h"
#include "gfx/gl.h"
#include "platform/window.h"

static void on_glfw_error(int code, const char *description)
{
	log_error("glfw %d: %s", code, description);
}

static enum key key_from_glfw(int key)
{
	static const struct {
		int glfw;
		enum key key;
	} map[] = {
		{ GLFW_KEY_SPACE, KEY_SPACE },
		{ GLFW_KEY_ESCAPE, KEY_ESCAPE },
		{ GLFW_KEY_TAB, KEY_TAB },
		{ GLFW_KEY_ENTER, KEY_ENTER },
		{ GLFW_KEY_LEFT_SHIFT, KEY_LEFT_SHIFT },
		{ GLFW_KEY_LEFT_CONTROL, KEY_LEFT_CONTROL },
		{ GLFW_KEY_LEFT_ALT, KEY_LEFT_ALT },
		{ GLFW_KEY_UP, KEY_UP },
		{ GLFW_KEY_DOWN, KEY_DOWN },
		{ GLFW_KEY_LEFT, KEY_LEFT },
		{ GLFW_KEY_RIGHT, KEY_RIGHT },
		{ GLFW_KEY_BACKSPACE, KEY_BACKSPACE },
	};

	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
		if (map[i].glfw == key)
			return map[i].key;

	if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
		return (enum key)(KEY_A + key - GLFW_KEY_A);
	if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
		return (enum key)(KEY_0 + key - GLFW_KEY_0);
	return KEY_UNKNOWN;
}

static void on_key(GLFWwindow *handle, int key, int scancode, int action, int mods)
{
	struct window *w = glfwGetWindowUserPointer(handle);
	enum key k = key_from_glfw(key);
	enum key k_scan = KEY_UNKNOWN;

	(void)mods;

	if (action == GLFW_REPEAT)
		return;

	if (scancode >= 0 && scancode < INPUT_SCANCODE_MAX)
		k_scan = (enum key)w->input->scancode_key[scancode];

	if (action == GLFW_PRESS) {
		if (k == KEY_UNKNOWN)
			return;
		w->input->keys[k] = true;
		if (scancode >= 0 && scancode < INPUT_SCANCODE_MAX)
			w->input->scancode_key[scancode] = (unsigned char)k;
		return;
	}

	/* Release: clear by logical key and by scancode mapping so layout
	 * switches between press/release don't leave movement stuck. */
	if (k == KEY_UNKNOWN)
		k = k_scan;
	if (k != KEY_UNKNOWN)
		w->input->keys[k] = false;
	if (k_scan != KEY_UNKNOWN)
		w->input->keys[k_scan] = false;
	if (scancode >= 0 && scancode < INPUT_SCANCODE_MAX)
		w->input->scancode_key[scancode] = KEY_UNKNOWN;
}

static void on_mouse_button(GLFWwindow *handle, int button, int action, int mods)
{
	struct window *w = glfwGetWindowUserPointer(handle);

	(void)mods;

	if (button < 0 || button >= MOUSE_COUNT)
		return;
	w->input->mouse[button] = action == GLFW_PRESS;
}

static void on_cursor(GLFWwindow *handle, double x, double y)
{
	struct window *w = glfwGetWindowUserPointer(handle);
	struct input *in = w->input;

	in->mouse_dx += (float)x - (float)in->cursor_x;
	in->mouse_dy += (float)y - (float)in->cursor_y;
	in->cursor_x = (int)x;
	in->cursor_y = (int)y;
}

static void on_char(GLFWwindow *handle, unsigned int codepoint)
{
	struct window *w = glfwGetWindowUserPointer(handle);

	input_text_push(w->input, codepoint);
}

static void on_scroll(GLFWwindow *handle, double dx, double dy)
{
	struct window *w = glfwGetWindowUserPointer(handle);

	(void)dx;
	w->input->scroll += (float)dy;
}

bool window_init(struct window *w, struct input *in, int width, int height)
{
	GLFWwindow *handle;

	w->input = in;
	w->width = width;
	w->height = height;

	glfwSetErrorCallback(on_glfw_error);
	if (!glfwInit())
		return false;

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
	glfwWindowHint(GLFW_SAMPLES, 4);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	handle = glfwCreateWindow(width, height, "hop", NULL, NULL);
	if (!handle) {
		glfwTerminate();
		return false;
	}

	w->handle = handle;
	glfwSetWindowUserPointer(handle, w);
	glfwMakeContextCurrent(handle);
	glfwSwapInterval(1);

	glfwSetKeyCallback(handle, on_key);
	glfwSetMouseButtonCallback(handle, on_mouse_button);
	glfwSetCursorPosCallback(handle, on_cursor);
	glfwSetScrollCallback(handle, on_scroll);
	glfwSetCharCallback(handle, on_char);

	glfwGetWindowSize(handle, &w->width, &w->height);
	glfwGetFramebufferSize(handle, &w->fb_width, &w->fb_height);
	{
		double cx, cy;

		glfwGetCursorPos(handle, &cx, &cy);
		in->cursor_x = (int)cx;
		in->cursor_y = (int)cy;
	}

	window_capture(w, true);
	log_info("opengl %s", (const char *)glGetString(GL_VERSION));
	log_info("renderer %s", (const char *)glGetString(GL_RENDERER));
	return true;
}

static void poll_keys(struct window *w)
{
	GLFWwindow *handle = (GLFWwindow *)w->handle;
	struct input *in = w->input;
	static const struct { int glfw; enum key key; } map[] = {
		{ GLFW_KEY_SPACE, KEY_SPACE },
		{ GLFW_KEY_ESCAPE, KEY_ESCAPE },
		{ GLFW_KEY_TAB, KEY_TAB },
		{ GLFW_KEY_ENTER, KEY_ENTER },
		{ GLFW_KEY_LEFT_SHIFT, KEY_LEFT_SHIFT },
		{ GLFW_KEY_LEFT_CONTROL, KEY_LEFT_CONTROL },
		{ GLFW_KEY_LEFT_ALT, KEY_LEFT_ALT },
		{ GLFW_KEY_UP, KEY_UP },
		{ GLFW_KEY_DOWN, KEY_DOWN },
		{ GLFW_KEY_LEFT, KEY_LEFT },
		{ GLFW_KEY_RIGHT, KEY_RIGHT },
		{ GLFW_KEY_BACKSPACE, KEY_BACKSPACE },
	};
	size_t i;
	int k;

	for (i = 0; i < sizeof(map) / sizeof(map[0]); i++)
		in->keys[map[i].key] = glfwGetKey(handle, map[i].glfw) == GLFW_PRESS;
	for (k = GLFW_KEY_A; k <= GLFW_KEY_Z; k++)
		in->keys[KEY_A + (k - GLFW_KEY_A)] = glfwGetKey(handle, k) == GLFW_PRESS;
	for (k = GLFW_KEY_0; k <= GLFW_KEY_9; k++)
		in->keys[KEY_0 + (k - GLFW_KEY_0)] = glfwGetKey(handle, k) == GLFW_PRESS;
	for (k = 0; k < MOUSE_COUNT; k++)
		in->mouse[k] = glfwGetMouseButton(handle, k) == GLFW_PRESS;
}

static void poll_gamepad(struct input *in, float dt)
{
	struct pad_state pad;
	int joystick;

	memset(&pad, 0, sizeof(pad));
	for (joystick = GLFW_JOYSTICK_1; joystick <= GLFW_JOYSTICK_LAST; joystick++) {
		GLFWgamepadstate state;
		int i;

		if (!glfwJoystickIsGamepad(joystick))
			continue;
		if (!glfwGetGamepadState(joystick, &state))
			continue;
		pad.connected = true;
		{
			static const struct { int glfw; enum pad_button pad; } buttons[] = {
				{ GLFW_GAMEPAD_BUTTON_A, PAD_BUTTON_A },
				{ GLFW_GAMEPAD_BUTTON_B, PAD_BUTTON_B },
				{ GLFW_GAMEPAD_BUTTON_X, PAD_BUTTON_X },
				{ GLFW_GAMEPAD_BUTTON_Y, PAD_BUTTON_Y },
				{ GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, PAD_BUTTON_LB },
				{ GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, PAD_BUTTON_RB },
				{ GLFW_GAMEPAD_BUTTON_BACK, PAD_BUTTON_BACK },
				{ GLFW_GAMEPAD_BUTTON_START, PAD_BUTTON_START },
				{ GLFW_GAMEPAD_BUTTON_DPAD_UP, PAD_BUTTON_DPAD_UP },
				{ GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, PAD_BUTTON_DPAD_RIGHT },
				{ GLFW_GAMEPAD_BUTTON_DPAD_DOWN, PAD_BUTTON_DPAD_DOWN },
				{ GLFW_GAMEPAD_BUTTON_DPAD_LEFT, PAD_BUTTON_DPAD_LEFT },
			};
			for (i = 0; i < (int)(sizeof(buttons) / sizeof(buttons[0])); i++)
				pad.buttons[buttons[i].pad] =
					state.buttons[buttons[i].glfw] == GLFW_PRESS;
		}
		pad.axes[PAD_AXIS_LEFT_X] = state.axes[GLFW_GAMEPAD_AXIS_LEFT_X];
		pad.axes[PAD_AXIS_LEFT_Y] = state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y];
		pad.axes[PAD_AXIS_RIGHT_X] = state.axes[GLFW_GAMEPAD_AXIS_RIGHT_X];
		pad.axes[PAD_AXIS_RIGHT_Y] = state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y];
		pad.axes[PAD_AXIS_LT] = state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER];
		pad.axes[PAD_AXIS_RT] = state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER];
		break;
	}
	input_apply_gamepad(in, &pad, dt);
}

void window_poll(struct window *w, float dt)
{
	glfwPollEvents();
	poll_keys(w);
	poll_gamepad(w->input, dt);
	glfwGetFramebufferSize((GLFWwindow *)w->handle, &w->fb_width, &w->fb_height);
}

bool window_open(const struct window *w)
{
	return !glfwWindowShouldClose((GLFWwindow *)w->handle);
}

void window_swap(struct window *w)
{
	glfwSwapBuffers((GLFWwindow *)w->handle);
}

void window_capture(struct window *w, bool on)
{
	GLFWwindow *handle = (GLFWwindow *)w->handle;
	double cx, cy;

	glfwSetInputMode(handle, GLFW_CURSOR,
			 on ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
	if (glfwRawMouseMotionSupported())
		glfwSetInputMode(handle, GLFW_RAW_MOUSE_MOTION, on ? GLFW_TRUE : GLFW_FALSE);
	/* Re-sync cursor tracking so toggling capture does not spin the camera. */
	glfwGetCursorPos(handle, &cx, &cy);
	w->input->cursor_x = (int)cx;
	w->input->cursor_y = (int)cy;
	w->input->mouse_dx = 0.0f;
	w->input->mouse_dy = 0.0f;
	w->input->captured = on;
}

void window_shutdown(struct window *w)
{
	if (w->handle)
		glfwDestroyWindow((GLFWwindow *)w->handle);
	glfwTerminate();
	w->handle = NULL;
}
