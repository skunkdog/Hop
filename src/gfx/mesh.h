#ifndef MESH_H
#define MESH_H

#include <stdbool.h>

struct mesh {
	unsigned int vao;
	unsigned int vbo;
	unsigned int ebo;
	int index_count;
};

bool mesh_upload(struct mesh *m, const float *vertices, int vertex_count,
		 const unsigned int *indices, int index_count);
bool mesh_upload_skinned(struct mesh *m, const float *vertices, int vertex_count,
			 const unsigned int *indices, int index_count);
bool mesh_upload_skinned(struct mesh *m, const float *vertices, int vertex_count,
			 const unsigned int *indices, int index_count);
bool mesh_cube(struct mesh *m);
void mesh_draw(const struct mesh *m);
void mesh_destroy(struct mesh *m);

#endif
