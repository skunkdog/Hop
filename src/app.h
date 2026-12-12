#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include "core/input.h"
#include "gfx/camera.h"
#include "gfx/debug_text.h"
#include "gfx/renderer.h"
#include "platform/window.h"

struct app {
	struct window window;
	struct input input;
	struct camera camera;
	struct renderer renderer;
	struct debug_text text;
	bool headless;
	double sim_time;
	double accum;
	long frame;
	float fps;
};

int app_init(struct app *a, bool headless);
void app_run(struct app *a, long max_frames);
void app_shutdown(struct app *a);

#endif
