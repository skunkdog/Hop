#ifndef SHADER_H
#define SHADER_H

#include <stdbool.h>

struct shader {
	unsigned int program;
};

bool shader_load(struct shader *s, const char *vert_path, const char *frag_path);
bool shader_compile(struct shader *s, const char *vert_src, const char *frag_src);
void shader_use(const struct shader *s);
void shader_set_mat4(const struct shader *s, const char *name, const float *m);
void shader_set_vec3(const struct shader *s, const char *name, float x, float y, float z);
void shader_set_int(const struct shader *s, const char *name, int v);
void shader_set_float(const struct shader *s, const char *name, float v);
void shader_set_mat4_array(const struct shader *s, const char *name, const float *m, int count);
void shader_destroy(struct shader *s);

#endif
