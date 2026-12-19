#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "config.h"
#include "core/log.h"

static void usage(const char *argv0)
{
	fprintf(stderr,
		"usage: %s [--headless] [--frames N] [--verbose] [--check-model]\n"
		"  --headless     run the simulation without a window\n"
		"  --frames N     stop after N frames\n"
		"  --verbose      log debug messages\n"
		"  --check-model  validate the player model asset and exit\n",
		argv0);
}

int main(int argc, char **argv)
{
	struct app app = {0};
	bool headless = false;
	bool verbose = false;
	bool check_model = false;
	long frames = 0;
	int status;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--headless")) {
			headless = true;
		} else if (!strcmp(argv[i], "--verbose")) {
			verbose = true;
		} else if (!strcmp(argv[i], "--check-model")) {
			check_model = true;
		} else if (!strcmp(argv[i], "--frames")) {
			char *end = NULL;
			long value;

			if (i + 1 >= argc) {
				log_error("--frames needs a value");
				usage(argv[0]);
				return 2;
			}
			value = strtol(argv[++i], &end, 10);
			if (!end || *end != '\0' || value < 1) {
				log_error("--frames needs a positive integer");
				return 2;
			}
			frames = value;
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

	/* Headless has no window to close, so bound the run by default. */
	if (headless && frames <= 0)
		frames = HEADLESS_DEFAULT_FRAMES;

	if (check_model) {
		struct model_info info;

		if (!model_analyze(PLAYER_MODEL, &info)) {
			log_error("player model check failed: %s", PLAYER_MODEL);
			return 1;
		}
		printf("model: %s\n", PLAYER_MODEL);
		printf("  prims: %d  joints: %d  anims: %d  ref_anim: %d  skinned: %s\n",
		       info.prim_count, info.joint_count, info.anim_count, info.ref_anim,
		       info.skinned ? "yes" : "no");
		if (info.anims_checked > 0)
			printf("  clips posing geometry: %d/%d\n", info.anims_ok, info.anims_checked);
		printf("  height: %.3f  bounds: [%.2f %.2f %.2f] .. [%.2f %.2f %.2f]\n",
		       info.height,
		       info.bounds_min[0], info.bounds_min[1], info.bounds_min[2],
		       info.bounds_max[0], info.bounds_max[1], info.bounds_max[2]);
		printf("  scale for %.2f m player: %.3f\n",
		       (double)PLAYER_HEIGHT, (double)(PLAYER_HEIGHT / info.height));
		if (info.height < 0.01f || info.joint_count <= 0 || info.anim_count <= 0)
			return 1;
		return 0;
	}

	status = app_init(&app, headless);
	if (status != 0) {
		log_error("failed to start");
		return 1;
	}

	app_run(&app, frames);
	app_shutdown(&app);
	return 0;
}
