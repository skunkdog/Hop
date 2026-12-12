#ifndef MESH_H
#define MESH_H

#include <stdbool.h>

struct mesh {
	unsigned int vao;
	unsigned int vbo;
	unsigned int ebo;
	int index_count;
};

/* Unit cube centred on the origin, with normals and UVs. */
bool mesh_cube(struct mesh *m);
void mesh_draw(const struct mesh *m);
void mesh_destroy(struct mesh *m);

#endif
