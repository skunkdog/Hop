#include <math.h>

#include "config.h"
#include "gfx/camera.h"

void camera_init(struct camera *cam, vec3 pos, float aspect)
{
	cam->yaw = 0.0f;
	cam->pitch = 0.0f;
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
	if (cam->pitch > PITCH_LIMIT)
		cam->pitch = PITCH_LIMIT;
	if (cam->pitch < -PITCH_LIMIT)
		cam->pitch = -PITCH_LIMIT;
	camera_update(cam);
}

void camera_move(struct camera *cam, const struct input *in, float dt)
{
	vec3 move = { 0.0f, 0.0f, 0.0f };
	vec3 step;
	float speed = input_down(in, KEY_LEFT_SHIFT) ? SPRINT_SPEED : MOVE_SPEED;

	if (input_down(in, KEY_W))
		glm_vec3_add(move, cam->forward, move);
	if (input_down(in, KEY_S))
		glm_vec3_sub(move, cam->forward, move);
	if (input_down(in, KEY_D))
		glm_vec3_add(move, cam->right, move);
	if (input_down(in, KEY_A))
		glm_vec3_sub(move, cam->right, move);
	if (input_down(in, KEY_SPACE))
		move[1] += 1.0f;
	if (input_down(in, KEY_LEFT_CONTROL))
		move[1] -= 1.0f;

	if (glm_vec3_norm2(move) > 1e-6f) {
		glm_vec3_normalize(move);
		glm_vec3_scale(move, speed * dt, step);
		glm_vec3_add(cam->pos, step, cam->pos);
	}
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
	glm_perspective(cam->fov, cam->aspect, CAMERA_NEAR, CAMERA_FAR, out);
}
