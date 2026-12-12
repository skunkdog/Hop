#ifndef RNG_H
#define RNG_H

#include <stdint.h>

struct rng {
	uint64_t state;
	uint64_t inc;
};

void rng_seed(struct rng *r, uint64_t seed);
uint32_t rng_u32(struct rng *r);
float rng_float(struct rng *r, float min, float max);

#endif
