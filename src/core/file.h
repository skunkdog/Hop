#ifndef FILE_H
#define FILE_H

#include <stddef.h>

/* Reads a whole file into a NUL-terminated buffer. Free with free(). */
char *file_read(const char *path, size_t *len);

#endif
