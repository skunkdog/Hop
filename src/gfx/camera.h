#ifndef CAMERA_H
#define CAMERA_H

#include <cglm/cglm.h>

struct camera {
	vec3 pos;
	float yaw;    /* radians, 0 looks down -Z */
	float pitch;  /* radians, positive looks up */
	float pitch_min;
	float pitch_max;
	float fov;    /* radians */
	float aspect;
	vec3 forward;
	vec3 right;
	vec3 up;
};

void camera_init(struct camera *cam, vec3 pos, float aspect);
void camera_update(struct camera *cam);
void camera_mouse(struct camera *cam, float dx, float dy);
void camera_view(const struct camera *cam, mat4 out);
void camera_projection(const struct camera *cam, mat4 out);

#endif
