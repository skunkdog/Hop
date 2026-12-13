#include <math.h>
#include <stddef.h>

#include "gfx/gl.h"
#include "gfx/mesh.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const float cube_vertices[] = {
	/* +X */
	 0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f, 1.0f, 0.0f,
	 0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f, 0.0f, 0.0f,
	 0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f, 0.0f, 1.0f,
	 0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f, 1.0f, 1.0f,
	/* -X */
	-0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f, 1.0f, 0.0f,
	-0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f, 0.0f, 0.0f,
	-0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f, 0.0f, 1.0f,
	-0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f, 1.0f, 1.0f,
	/* +Y */
	-0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f, 0.0f, 0.0f,
	 0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f, 1.0f, 0.0f,
	 0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f, 1.0f, 1.0f,
	-0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f, 0.0f, 1.0f,
	/* -Y */
	-0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f, 0.0f, 1.0f,
	 0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f, 1.0f, 1.0f,
	 0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f, 1.0f, 0.0f,
	-0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f, 0.0f, 0.0f,
	/* +Z */
	-0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f, 0.0f, 0.0f,
	 0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f, 1.0f, 0.0f,
	 0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f, 1.0f, 1.0f,
	-0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f, 0.0f, 1.0f,
	/* -Z */
	 0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f, 0.0f, 0.0f,
	-0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f, 1.0f, 0.0f,
	-0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f, 1.0f, 1.0f,
	 0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f, 0.0f, 1.0f,
};

static const unsigned int cube_indices[] = {
	 0,  1,  2,  0,  2,  3,
	 4,  5,  6,  4,  6,  7,
	 8,  9, 10,  8, 10, 11,
	12, 13, 14, 12, 14, 15,
	16, 17, 18, 16, 18, 19,
	20, 21, 22, 20, 22, 23,
};

bool mesh_upload(struct mesh *m, const float *vertices, int vertex_count,
		 const unsigned int *indices, int index_count)
{
	const GLsizei stride = 8 * sizeof(float);

	glGenVertexArrays(1, &m->vao);
	glGenBuffers(1, &m->vbo);
	glGenBuffers(1, &m->ebo);

	glBindVertexArray(m->vao);
	glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertex_count * 8 * sizeof(float)),
		     vertices, GL_STATIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(index_count * sizeof(unsigned int)),
		     indices, GL_STATIC_DRAW);

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void *)(6 * sizeof(float)));
	glBindVertexArray(0);

	m->index_count = index_count;
	return true;
}

bool mesh_upload_skinned(struct mesh *m, const float *vertices, int vertex_count,
			 const unsigned int *indices, int index_count)
{
	const GLsizei stride = 16 * sizeof(float);

	glGenVertexArrays(1, &m->vao);
	glGenBuffers(1, &m->vbo);
	glGenBuffers(1, &m->ebo);

	glBindVertexArray(m->vao);
	glBindBuffer(GL_ARRAY_BUFFER, m->vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertex_count * 16 * sizeof(float)),
		     vertices, GL_STATIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m->ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(index_count * sizeof(unsigned int)),
		     indices, GL_STATIC_DRAW);

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void *)(6 * sizeof(float)));
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (void *)(8 * sizeof(float)));
	glEnableVertexAttribArray(4);
	glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, stride, (void *)(12 * sizeof(float)));
	glBindVertexArray(0);

	m->index_count = index_count;
	return true;
}

bool mesh_cube(struct mesh *m)
{
	return mesh_upload(m, cube_vertices, 24, cube_indices, 36);
}

bool mesh_disc(struct mesh *m, int segments)
{
	float verts[8 * (64 + 1)];
	unsigned int idx[3 * 64];
	int i;

	if (segments < 3)
		segments = 3;
	if (segments > 64)
		segments = 64;

	/* center */
	verts[0] = 0.0f; verts[1] = 0.0f; verts[2] = 0.0f;
	verts[3] = 0.0f; verts[4] = 1.0f; verts[5] = 0.0f;
	verts[6] = 0.5f; verts[7] = 0.5f;

	for (i = 0; i <= segments; i++) {
		float a = (float)i / (float)segments * 2.0f * (float)M_PI;
		float c = cosf(a);
		float s = sinf(a);
		int v = (i + 1) * 8;

		verts[v + 0] = c * 0.5f;
		verts[v + 1] = 0.0f;
		verts[v + 2] = s * 0.5f;
		verts[v + 3] = 0.0f;
		verts[v + 4] = 1.0f;
		verts[v + 5] = 0.0f;
		verts[v + 6] = 0.5f + c * 0.5f;
		verts[v + 7] = 0.5f + s * 0.5f;
	}

	for (i = 0; i < segments; i++) {
		idx[i * 3 + 0] = 0;
		idx[i * 3 + 1] = (unsigned int)(i + 1);
		idx[i * 3 + 2] = (unsigned int)(i + 2);
	}

	return mesh_upload(m, verts, segments + 2, idx, segments * 3);
}

void mesh_draw(const struct mesh *m)
{
	glBindVertexArray(m->vao);
	glDrawElements(GL_TRIANGLES, m->index_count, GL_UNSIGNED_INT, NULL);
	glBindVertexArray(0);
}

void mesh_destroy(struct mesh *m)
{
	if (m->ebo) glDeleteBuffers(1, &m->ebo);
	if (m->vbo) glDeleteBuffers(1, &m->vbo);
	if (m->vao) glDeleteVertexArrays(1, &m->vao);
	m->vao = m->vbo = m->ebo = 0;
	m->index_count = 0;
}
