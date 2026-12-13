#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

#include "core/log.h"
#include "gfx/gl.h"
#include "gfx/texture.h"

static bool upload(struct texture *t, int width, int height, const unsigned char *pixels)
{
	glGenTextures(1, &t->id);
	glBindTexture(GL_TEXTURE_2D, t->id);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
		     GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	glGenerateMipmap(GL_TEXTURE_2D);

	t->width = width;
	t->height = height;
	return true;
}

static bool load_pixels(struct texture *t, unsigned char *pixels, int width, int height,
			const char *name)
{
	if (!pixels) {
		log_error("cannot load texture %s: %s", name, stbi_failure_reason());
		return false;
	}
	upload(t, width, height, pixels);
	stbi_image_free(pixels);
	return true;
}

bool texture_load(struct texture *t, const char *path)
{
	int width, height, channels;
	unsigned char *pixels;

	stbi_set_flip_vertically_on_load(1);
	pixels = stbi_load(path, &width, &height, &channels, 4);
	return load_pixels(t, pixels, width, height, path);
}

bool texture_from_memory(struct texture *t, const unsigned char *bytes, size_t len)
{
	int width, height, channels;
	unsigned char *pixels;

	stbi_set_flip_vertically_on_load(0);
	pixels = stbi_load_from_memory(bytes, (int)len, &width, &height, &channels, 4);
	return load_pixels(t, pixels, width, height, "<memory>");
}

bool texture_white(struct texture *t)
{
	static const unsigned char pixel[] = { 255, 255, 255, 255 };

	return upload(t, 1, 1, pixel);
}

bool texture_checker(struct texture *t, int size, int cells)
{
	unsigned char *pixels = malloc((size_t)size * (size_t)size * 4);
	int cell;

	if (!pixels)
		return false;
	if (cells < 1)
		cells = 1;
	cell = size / cells;
	if (cell < 1)
		cell = 1;

	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			int odd = ((x / cell) + (y / cell)) & 1;
			unsigned char *p = pixels + ((size_t)y * (size_t)size + (size_t)x) * 4;

			p[0] = odd ? 70 : 200;
			p[1] = odd ? 140 : 210;
			p[2] = odd ? 90 : 220;
			p[3] = 255;
		}
	}

	upload(t, size, size, pixels);
	free(pixels);
	return true;
}

void texture_bind(const struct texture *t, int unit)
{
	glActiveTexture(GL_TEXTURE0 + unit);
	glBindTexture(GL_TEXTURE_2D, t->id);
}

void texture_destroy(struct texture *t)
{
	glDeleteTextures(1, &t->id);
	t->id = 0;
}
