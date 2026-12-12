#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"

static void usage(const char *argv0)
{
	fprintf(stderr,
		"usage: %s [--headless] [--frames N] [--verbose]\n"
		"  --headless   run the simulation without a window\n"
		"  --frames N   stop after N frames\n"
		"  --verbose    log debug messages\n",
		argv0);
}

int main(int argc, char **argv)
{
	struct app app;
	bool headless = false;
	bool verbose = false;
	long frames = 0;
	int status;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--headless")) {
			headless = true;
		} else if (!strcmp(argv[i], "--verbose")) {
			verbose = true;
		} else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
			frames = strtol(argv[++i], NULL, 10);
		} else if (!strcmp(argv[i], "--help")) {
			usage(argv[0]);
			return 0;
		} else {
			log_error("unknown option: %s", argv[i]);
			usage(argv[0]);
			return 2;
		}
	}

	if (verbose)
		log_set_level(LOG_DEBUG);

	status = app_init(&app, headless);
	if (status != 0) {
		log_error("failed to start");
		return 1;
	}

	app_run(&app, frames);
	app_shutdown(&app);
	return 0;
}
