#ifndef TEXTURE_H
#define TEXTURE_H

#include <stdbool.h>
#include <stddef.h>

struct texture {
	unsigned int id;
	int width;
	int height;
};

bool texture_load(struct texture *t, const char *path);
bool texture_from_memory(struct texture *t, const unsigned char *bytes, size_t len);
bool texture_white(struct texture *t);
bool texture_checker(struct texture *t, int size, int cells);
void texture_bind(const struct texture *t, int unit);
void texture_destroy(struct texture *t);

#endif
