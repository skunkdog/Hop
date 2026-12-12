#include <stdio.h>
#include <stdlib.h>

#include "core/file.h"
#include "core/log.h"

char *file_read(const char *path, size_t *len)
{
	FILE *f;
	long size;
	char *buf;

	f = fopen(path, "rb");
	if (!f) {
		log_error("cannot open %s", path);
		return NULL;
	}
	if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0 ||
	    fseek(f, 0, SEEK_SET) != 0) {
		log_error("cannot size %s", path);
		fclose(f);
		return NULL;
	}

	buf = malloc((size_t)size + 1);
	if (!buf) {
		log_error("out of memory reading %s", path);
		fclose(f);
		return NULL;
	}

	if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
		log_error("short read on %s", path);
		free(buf);
		fclose(f);
		return NULL;
	}
	fclose(f);
	buf[size] = '\0';
	if (len)
		*len = (size_t)size;
	return buf;
}
