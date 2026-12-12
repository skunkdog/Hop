#include "core/rng.h"

/* PCG32: small, fast, and reproducible across machines. */
void rng_seed(struct rng *r, uint64_t seed)
{
	r->state = 0;
	r->inc = (seed << 1u) | 1u;
	rng_u32(r);
	r->state += seed;
	rng_u32(r);
}

uint32_t rng_u32(struct rng *r)
{
	uint64_t old = r->state;
	uint32_t xorshifted, rot;

	r->state = old * 6364136223846793005ULL + r->inc;
	xorshifted = (uint32_t)(((old >> 18u) ^ old) >> 27u);
	rot = (uint32_t)(old >> 59u);
	return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
}

float rng_float(struct rng *r, float min, float max)
{
	return min + (max - min) * (float)(rng_u32(r) >> 8) / 16777216.0f;
}
