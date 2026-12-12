#define _POSIX_C_SOURCE 199309L

#include <time.h>

#include "core/time.h"

double time_now(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
