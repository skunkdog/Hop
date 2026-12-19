#include "game/intro.h"

#include <math.h>

#include "config.h"
#include "game/level.h"

void intro_init(struct intro *in)
{
	in->phase = INTRO_LETTER;
	in->time = 0.0f;
	in->total_time = 0.0f;
}

void intro_tick(struct intro *in, float dt)
{
	if (dt < 0.0f) dt = 0.0f;
	in->time += dt;
	in->total_time += dt;

	while (in->phase == INTRO_LETTER && in->time >= INTRO_LETTER_TIME) {
		in->time -= INTRO_LETTER_TIME;
		in->phase = INTRO_TOUR;
	}
	while (in->phase == INTRO_TOUR && in->time >= INTRO_TOUR_TIME) {
		in->time -= INTRO_TOUR_TIME;
		in->phase = INTRO_TITLE;
	}
}

bool intro_skip(struct intro *in)
{
	if (in->phase == INTRO_LETTER) {
		in->phase = INTRO_TOUR;
		in->time = 0.0f;
		return false;
	}
	if (in->phase == INTRO_TOUR) {
		in->phase = INTRO_TITLE;
		in->time = 0.0f;
		return false;
	}
	return true;
}

void intro_scene_bounds(const struct level *lvl, vec3 center, float *radius)
{
	vec3 mn = { -8.0f, 0.0f, -8.0f };
	vec3 mx = { 8.0f, 4.0f, 8.0f };
	float ex, ey, ez, r;

	if (lvl && lvl->count > 0) {
		for (int i = 0; i < 3; i++) {
			mn[i] = lvl->boxes[0].min[i];
			mx[i] = lvl->boxes[0].max[i];
		}
		for (int i = 1; i < lvl->count; i++) {
			for (int a = 0; a < 3; a++) {
				if (lvl->boxes[i].min[a] < mn[a]) mn[a] = lvl->boxes[i].min[a];
				if (lvl->boxes[i].max[a] > mx[a]) mx[a] = lvl->boxes[i].max[a];
			}
		}
	}
	for (int a = 0; a < 3; a++)
		center[a] = (mn[a] + mx[a]) * 0.5f;
	ex = (mx[0] - mn[0]) * 0.5f;
	ey = (mx[1] - mn[1]) * 0.5f;
	ez = (mx[2] - mn[2]) * 0.5f;
	r = sqrtf(ex * ex + ez * ez);
	if (ey > r) r = ey;
	if (r < INTRO_CAM_MIN_RADIUS) r = INTRO_CAM_MIN_RADIUS;
	if (radius) *radius = r;
}

void intro_camera(const struct intro *in, vec3 center, float radius, float aspect,
		  struct camera *cam)
{
	float ct;
	float angle, rad, height, px, py, pz, tx, ty, tz, dx, dy, dz, horiz;

	if (radius < INTRO_CAM_MIN_RADIUS) radius = INTRO_CAM_MIN_RADIUS;

	/* Continue the tour orbit seamlessly through the title phase. */
	if (in->phase == INTRO_LETTER)
		ct = in->time * 0.35f;
	else if (in->phase == INTRO_TOUR)
		ct = in->time;
	else
		ct = INTRO_TOUR_TIME + in->time;

	/* Swoop down from a wide establishing orbit to a closer hero orbit. */
	{
		float k = ct / (INTRO_TOUR_TIME + 4.0f);
		float rmult = 1.28f - 0.38f * (k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k));
		rmult += 0.06f * sinf(ct * 0.62f);
		rad = radius * rmult * INTRO_CAM_RADIUS_MULT;
	}
	angle = INTRO_CAM_START_ANGLE + ct * INTRO_CAM_SPEED + 0.16f * sinf(ct * 0.33f);
	height = radius * (0.42f + 0.14f * cosf(ct * 0.41f));

	px = center[0] + cosf(angle) * rad;
	pz = center[2] + sinf(angle) * rad;
	py = center[1] + height + 1.2f;

	tx = center[0] + sinf(ct * 0.29f) * radius * 0.10f;
	ty = center[1] + radius * 0.03f * sinf(ct * 0.47f);
	tz = center[2] + cosf(ct * 0.23f) * radius * 0.10f;

	dx = tx - px;
	dy = ty - py;
	dz = tz - pz;
	horiz = sqrtf(dx * dx + dz * dz);
	if (horiz < 1e-5f) horiz = 1e-5f;

	cam->pos[0] = px;
	cam->pos[1] = py;
	cam->pos[2] = pz;
	cam->yaw = atan2f(-dx, -dz);
	cam->pitch = atan2f(dy, horiz);
	cam->pitch_min = -1.45f;
	cam->pitch_max = 1.45f;
	cam->fov = INTRO_CAM_FOV;
	cam->aspect = aspect;
	camera_update(cam);
}

void intro_logo_motion(float t, float *scale, float *offset_y)
{
	const float back = 1.70158f;
	float p = t / INTRO_LOGO_TIME;
	float e, bob;

	if (p < 0.0f) p = 0.0f;
	if (p > 1.0f) p = 1.0f;
	/* easeOutBack gives the logo an elastic drop-and-settle bounce. */
	e = 1.0f + (back + 1.0f) * powf(p - 1.0f, 3.0f) +
	    back * powf(p - 1.0f, 2.0f);
	bob = sinf(t * 2.2f) * 3.0f * p;
	if (scale) *scale = 0.35f + 0.65f * e;
	if (offset_y) *offset_y = -(1.0f - e) * 180.0f + bob;
}
