#include <math.h>

#include "config.h"
#include "gfx/camera.h"

void camera_init(struct camera *cam, vec3 pos, float aspect)
{
	cam->yaw = 0.0f;
	cam->pitch = 0.0f;
	cam->pitch_min = -PITCH_LIMIT;
	cam->pitch_max = PITCH_LIMIT;
	cam->fov = glm_rad(CAMERA_FOV);
	cam->aspect = aspect;
	glm_vec3_copy(pos, cam->pos);
	camera_update(cam);
}

void camera_update(struct camera *cam)
{
	float cp = cosf(cam->pitch);
	float sp = sinf(cam->pitch);
	float cy = cosf(cam->yaw);
	float sy = sinf(cam->yaw);

	cam->forward[0] = -sy * cp;
	cam->forward[1] = sp;
	cam->forward[2] = -cy * cp;

	cam->right[0] = cy;
	cam->right[1] = 0.0f;
	cam->right[2] = -sy;

	glm_vec3_cross(cam->right, cam->forward, cam->up);
	glm_vec3_normalize(cam->forward);
	glm_vec3_normalize(cam->right);
	glm_vec3_normalize(cam->up);
}

void camera_mouse(struct camera *cam, float dx, float dy)
{
	cam->yaw -= dx * MOUSE_SENS;
	cam->pitch -= dy * MOUSE_SENS;
	if (cam->pitch > cam->pitch_max)
		cam->pitch = cam->pitch_max;
	if (cam->pitch < cam->pitch_min)
		cam->pitch = cam->pitch_min;
	camera_update(cam);
}

void camera_view(const struct camera *cam, mat4 out)
{
	vec3 eye, target, up;

	eye[0] = cam->pos[0];
	eye[1] = cam->pos[1];
	eye[2] = cam->pos[2];
	up[0] = cam->up[0];
	up[1] = cam->up[1];
	up[2] = cam->up[2];
	target[0] = eye[0] + cam->forward[0];
	target[1] = eye[1] + cam->forward[1];
	target[2] = eye[2] + cam->forward[2];
	glm_lookat(eye, target, up, out);
}

void camera_projection(const struct camera *cam, mat4 out)
{
	float fov = cam->fov;

	/* Guard against unit mistakes (degrees fed where radians are expected):
	 * an out-of-range fovy can flip or collapse the perspective matrix. */
	if (!(fov >= CAMERA_FOV_MIN_RAD))
		fov = CAMERA_FOV_MIN_RAD;
	if (fov > CAMERA_FOV_MAX_RAD)
		fov = CAMERA_FOV_MAX_RAD;
	glm_perspective(fov, cam->aspect, CAMERA_NEAR, CAMERA_FAR, out);
}
