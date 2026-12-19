#include <math.h>

#include "config.h"
#include "core/input.h"
#include "game/level.h"
#include "game/player.h"

void player_init(struct player *p, vec3 pos)
{
	glm_vec3_copy(pos, p->pos);
	glm_vec3_zero(p->vel);
	p->radius = PLAYER_RADIUS;
	p->height = PLAYER_HEIGHT;
	p->grounded = false;
	p->coyote = 0.0f;
	p->jump_buffer = 0.0f;
	p->jump_sustain = 0.0f;
	p->jumping = false;
	p->jump_cut = false;
	p->is_sliding = false;
	glm_vec3_zero(p->slide_normal);
	p->ledge_hanging = false;
	p->ledge_climbing = false;
	p->ledge_time = 0.0f;
	p->ledge_cooldown = 0.0f;
	glm_vec3_zero(p->ledge_normal);
	p->ledge_top_y = 0.0f;
	glm_vec3_zero(p->ledge_climb_start);
	glm_vec3_zero(p->ledge_climb_target);
	p->speed_mult = 1.0f;
	p->gravity_mult = 1.0f;
	p->jump_mult = 1.0f;
	p->control_locked = false;
	p->hit_wall_this_frame = false;
	glm_vec3_zero(p->wall_normal);
}

static void bounds(const struct player *p, vec3 min, vec3 max)
{
	min[0] = p->pos[0] - p->radius;
	min[1] = p->pos[1];
	min[2] = p->pos[2] - p->radius;
	max[0] = p->pos[0] + p->radius;
	max[1] = p->pos[1] + p->height;
	max[2] = p->pos[2] + p->radius;
}

static bool overlaps(const struct box *b, vec3 min, vec3 max)
{
	return min[0] < b->max[0] && max[0] > b->min[0] &&
	       min[1] < b->max[1] && max[1] > b->min[1] &&
	       min[2] < b->max[2] && max[2] > b->min[2];
}

bool player_blocked_at(const struct player *p, const struct level *lvl, vec3 pos)
{
	vec3 min, max;
	min[0] = pos[0] - p->radius;
	min[1] = pos[1];
	min[2] = pos[2] - p->radius;
	max[0] = pos[0] + p->radius;
	max[1] = pos[1] + p->height;
	max[2] = pos[2] + p->radius;
	for (int i = 0; i < lvl->count; i++) {
		if (overlaps(&lvl->boxes[i], min, max))
			return true;
	}
	return false;
}

static void resolve_axis(struct player *p, const struct level *lvl, int axis)
{
	vec3 min, max;

	for (int i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];

		bounds(p, min, max);
		if (!overlaps(b, min, max))
			continue;

		if (axis == 1) {
			if (p->vel[1] > 0.0f) {
				p->pos[1] = b->min[1] - p->height;
			} else {
				p->pos[1] = b->max[1];
				p->grounded = true;
			}
		} else if (p->vel[axis] > 0.0f) {
			p->pos[axis] = b->min[axis] - p->radius;
			p->hit_wall_this_frame = true;
			glm_vec3_zero(p->wall_normal);
			p->wall_normal[axis] = -1.0f;
		} else if (p->vel[axis] < 0.0f) {
			p->pos[axis] = b->max[axis] + p->radius;
			p->hit_wall_this_frame = true;
			glm_vec3_zero(p->wall_normal);
			p->wall_normal[axis] = 1.0f;
		} else {
			continue;
		}
		p->vel[axis] = 0.0f;
	}
}

static bool player_space_clear(const struct player *p, const struct level *lvl, vec3 pos,
				const struct box *ignore)
{
	vec3 min, max;

	min[0] = pos[0] - p->radius;
	min[1] = pos[1];
	min[2] = pos[2] - p->radius;
	max[0] = pos[0] + p->radius;
	max[1] = pos[1] + p->height;
	max[2] = pos[2] + p->radius;
	for (int i = 0; i < lvl->count; i++) {
		if (&lvl->boxes[i] == ignore)
			continue;
		if (overlaps(&lvl->boxes[i], min, max))
			return false;
	}
	return true;
}

static bool try_ledge_grab(struct player *p, const struct level *lvl, vec3 wish)
{
	float hand_y;
	float best_d = 1e9f;
	bool found = false;
	vec3 best_pos = { 0 };
	vec3 best_normal = { 0 };
	float best_top = 0.0f;

	if (p->grounded || p->ledge_hanging || p->ledge_climbing)
		return false;
	if (p->ledge_cooldown > 0.0f)
		return false;
	if (p->vel[1] > LEDGE_GRAB_MAX_VY || p->vel[1] < LEDGE_GRAB_MIN_VY)
		return false;

	hand_y = p->pos[1] + p->height * 0.92f;

	for (int i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		float top = b->max[1];
		float min_hand = p->pos[1] + p->height * LEDGE_GRAB_MIN_NORM_Y;
		float max_hand = p->pos[1] + p->height * LEDGE_GRAB_MAX_NORM_Y;
		float dx_min, dx_max, dz_min, dz_max;
		float d;

		if (top < min_hand || top > max_hand)
			continue;
		/* Must be above the player's feet (real ledge, not a floor). */
		if (top < p->pos[1] + p->height * 0.45f)
			continue;
		/* Horizontal overlap with box footprint expanded by reach. */
		if (p->pos[0] < b->min[0] - p->radius - LEDGE_GRAB_REACH ||
		    p->pos[0] > b->max[0] + p->radius + LEDGE_GRAB_REACH ||
		    p->pos[2] < b->min[2] - p->radius - LEDGE_GRAB_REACH ||
		    p->pos[2] > b->max[2] + p->radius + LEDGE_GRAB_REACH)
			continue;

		/* Distance to each face (positive = outside the box). */
		dx_min = b->min[0] - p->pos[0]; /* player is left of box */
		dx_max = p->pos[0] - b->max[0]; /* player is right of box */
		dz_min = b->min[2] - p->pos[2]; /* player is in front (-Z side) */
		dz_max = p->pos[2] - b->max[2]; /* player is behind (+Z side) */

		/* Try each face: player must be outside that face, close to it,
		 * and within the box span on the other axis. */
		{
			struct {
				float dist;
				float normal[3];
				float axis_span_min;
				float axis_span_max;
				float axis_pos;
				float face_coord;
				int axis; /* 0=x,2=z */
				float sign; /* +1 means player on + side */
			} faces[4] = {
				{ dx_min, {-1,0,0}, b->min[2], b->max[2], p->pos[2], b->min[0], 0, -1 },
				{ dx_max, { 1,0,0}, b->min[2], b->max[2], p->pos[2], b->max[0], 0,  1 },
				{ dz_min, {0,0,-1}, b->min[0], b->max[0], p->pos[0], b->min[2], 2, -1 },
				{ dz_max, {0,0, 1}, b->min[0], b->max[0], p->pos[0], b->max[2], 2,  1 },
			};
			int fi;

			for (fi = 0; fi < 4; fi++) {
				vec3 n = { faces[fi].normal[0], 0.0f, faces[fi].normal[2] };
				vec3 hang_pos;
				vec3 climb_pos;
				float want;

				d = faces[fi].dist;
				if (d < p->radius - 0.05f || d > p->radius + LEDGE_GRAB_REACH)
					continue;
				if (faces[fi].axis_pos < faces[fi].axis_span_min - p->radius * 0.5f ||
				    faces[fi].axis_pos > faces[fi].axis_span_max + p->radius * 0.5f)
					continue;

				/* Must be moving/pressing toward the wall (into -normal). */
				want = -(wish[0] * n[0] + wish[2] * n[2]);
				if (want < 0.15f && p->vel[1] > -1.0f)
					continue;

				/* Candidate hang position: outside face, snapped to ledge height. */
				glm_vec3_copy(p->pos, hang_pos);
				if (faces[fi].axis == 0)
					hang_pos[0] = faces[fi].face_coord + n[0] * (p->radius + LEDGE_HANG_WALL_DIST);
				else
					hang_pos[2] = faces[fi].face_coord + n[2] * (p->radius + LEDGE_HANG_WALL_DIST);
				hang_pos[1] = top - p->height * LEDGE_HANG_Y_OFFSET;

				/* Space for the hang pose must be clear. If the ideal hang
				 * position clips a floor below, nudge up slightly but keep
				 * hands near the ledge top. */
				if (!player_space_clear(p, lvl, hang_pos, b)) {
					float nudge;
					bool ok = false;

					for (nudge = 0.05f; nudge <= 1.2f; nudge += 0.05f) {
						vec3 trypos;

						glm_vec3_copy(hang_pos, trypos);
						trypos[1] = hang_pos[1] + nudge;
						/* Hands must stay near the ledge top. */
						if (trypos[1] + p->height * 0.90f > top + 0.55f)
							break;
						if (player_space_clear(p, lvl, trypos, b)) {
							glm_vec3_copy(trypos, hang_pos);
							ok = true;
							break;
						}
					}
					if (!ok)
						continue;
				}

				/* Space on top of ledge must be clear for climb. */
				glm_vec3_copy(hang_pos, climb_pos);
				if (faces[fi].axis == 0)
					climb_pos[0] = faces[fi].face_coord - n[0] * (p->radius + 0.05f);
				else
					climb_pos[2] = faces[fi].face_coord - n[2] * (p->radius + 0.05f);
				climb_pos[1] = top;
				if (!player_space_clear(p, lvl, climb_pos, b))
					continue;

				/* Prefer the closest ledge face. */
				{
					float score = fabsf(d - p->radius) + fabsf(hand_y - top) * 0.5f;

					if (!found || score < best_d) {
						best_d = score;
						glm_vec3_copy(hang_pos, best_pos);
						glm_vec3_copy(n, best_normal);
						best_top = top;
						found = true;
					}
				}
			}
		}
		(void)hand_y;
	}

	if (!found)
		return false;

	p->ledge_hanging = true;
	p->ledge_climbing = false;
	p->ledge_time = 0.0f;
	p->ledge_top_y = best_top;
	glm_vec3_copy(best_normal, p->ledge_normal);
	glm_vec3_copy(best_pos, p->pos);
	glm_vec3_copy(best_pos, p->ledge_climb_start);
	glm_vec3_copy(best_pos, p->ledge_climb_target);
	/* Climb target: on top of the ledge, slightly inward from the edge. */
	p->ledge_climb_target[0] -= best_normal[0] * (p->radius + LEDGE_CLIMB_FORWARD);
	p->ledge_climb_target[2] -= best_normal[2] * (p->radius + LEDGE_CLIMB_FORWARD);
	p->ledge_climb_target[1] = best_top;
	glm_vec3_zero(p->vel);
	p->grounded = false;
	p->jumping = false;
	p->jump_cut = false;
	p->jump_sustain = 0.0f;
	p->jump_buffer = 0.0f;
	p->coyote = 0.0f;
	return true;
}

void player_update(struct player *p, const struct level *lvl,
		   const struct input *in, bool jump, float cam_yaw, float dt)
{
	vec3 wish = { 0.0f, 0.0f, 0.0f };
	vec3 forward = { -sinf(cam_yaw), 0.0f, -cosf(cam_yaw) };
	vec3 right = { cosf(cam_yaw), 0.0f, -sinf(cam_yaw) };
	float fwd = (float)input_down(in, KEY_W) - (float)input_down(in, KEY_S);
	float side = (float)input_down(in, KEY_D) - (float)input_down(in, KEY_A);
	float max_speed;
	float accel;
	float k;
	bool drop_ledge = false;

	p->hit_wall_this_frame = false;

	if (p->ledge_cooldown > 0.0f) {
		p->ledge_cooldown -= dt;
		if (p->ledge_cooldown < 0.0f)
			p->ledge_cooldown = 0.0f;
	}

	wish[0] = forward[0] * fwd + right[0] * side;
	wish[2] = forward[2] * fwd + right[2] * side;
	if (glm_vec3_norm2(wish) > 1e-6f)
		glm_vec3_normalize(wish);

	/* Ledge climb: interpolate from hang point to top of ledge. */
	if (p->ledge_climbing) {
		float t;

		p->ledge_time += dt;
		t = p->ledge_time / LEDGE_CLIMB_TIME;
		if (t > 1.0f)
			t = 1.0f;
		/* Ease out: fast start, gentle finish. */
		t = 1.0f - (1.0f - t) * (1.0f - t);
		glm_vec3_mix(p->ledge_climb_start, p->ledge_climb_target, t, p->pos);
		glm_vec3_zero(p->vel);
		if (p->ledge_time >= LEDGE_CLIMB_TIME) {
			glm_vec3_copy(p->ledge_climb_target, p->pos);
			p->ledge_climbing = false;
			p->ledge_hanging = false;
			p->grounded = true;
			p->coyote = COYOTE_TIME;
			p->jumping = false;
			p->jump_cut = false;
			p->ledge_cooldown = LEDGE_GRAB_COOLDOWN;
		}
		return;
	}

	/* Ledge hang: hold still until jump (climb) or pull back/drop. */
	if (p->ledge_hanging) {
		p->ledge_time += dt;
		glm_vec3_zero(p->vel);
		p->grounded = false;

		/* Drop: press S while not pressing W, or hold away from the ledge. */
		{
			float toward = wish[0] * (-p->ledge_normal[0]) + wish[2] * (-p->ledge_normal[2]);

			if (input_down(in, KEY_S) && !input_down(in, KEY_W))
				drop_ledge = true;
			if (toward < -0.55f)
				drop_ledge = true;
		}

		if (jump) {
			p->ledge_hanging = false;
			p->ledge_climbing = true;
			p->ledge_time = 0.0f;
			glm_vec3_copy(p->pos, p->ledge_climb_start);
			return;
		}

		if (drop_ledge) {
			p->ledge_hanging = false;
			p->ledge_climbing = false;
			p->ledge_cooldown = LEDGE_GRAB_COOLDOWN;
			p->vel[1] = -1.0f;
			return;
		}
		return;
	}

	max_speed = RUN_SPEED * p->speed_mult;

	if (!p->control_locked) {
		if (jump)
			p->jump_buffer = JUMP_BUFFER;
		else if (p->jump_buffer > 0.0f)
			p->jump_buffer -= dt;
	} else {
		p->jump_buffer = 0.0f;
	}

	if (p->coyote > 0.0f)
		p->coyote -= dt;

	if (!p->control_locked && p->jump_buffer > 0.0f &&
	    (p->grounded || p->coyote > 0.0f)) {
		bool coyote_jump = !p->grounded;

		p->vel[1] = JUMP_SPEED * p->jump_mult;
		p->grounded = false;
		p->coyote = 0.0f;
		p->jump_buffer = 0.0f;
		/* Only shorten jumps the player actually started holding Space for;
		 * a buffered jump (pressed early, already released) must not be cut. */
		p->jump_cut = input_down(in, KEY_SPACE);
		/* Coyote jumps skip sustain boost so late ledge jumps feel controlled. */
		p->jump_sustain = coyote_jump ? JUMP_SUSTAIN_TIME : 0.0f;
		p->jumping = true;
	}

	/* Variable jump height: releasing Space while rising shortens the jump. */
	if (!p->control_locked && p->jumping && p->jump_cut && !input_down(in, KEY_SPACE) && p->vel[1] > 0.0f) {
		float cut = JUMP_SPEED * JUMP_CUT_MULT * p->jump_mult;

		if (p->vel[1] > cut)
			p->vel[1] = cut;
		p->jump_cut = false;
	}

	/* Jump sustain: holding Space briefly after jump start gives one small boost. */
	if (!p->control_locked && p->jumping && input_down(in, KEY_SPACE)) {
		if (p->jump_sustain < JUMP_SUSTAIN_TIME) {
			p->jump_sustain += dt;
			if (p->jump_sustain >= JUMP_SUSTAIN_TIME) {
				p->jump_sustain = JUMP_SUSTAIN_TIME;
				p->vel[1] += JUMP_SUSTAIN_IMPULSE * p->jump_mult;
			}
		}
		/* After the sustain window elapses, do nothing (prevents repeated boosts). */
	} else if (!input_down(in, KEY_SPACE)) {
		p->jump_sustain = 0.0f;
	}

	/* (stamina removed: abilities use charges/energy instead) */

	accel = p->grounded ? GROUND_ACCEL : AIR_ACCEL;
	k = 1.0f - expf(-accel * dt);
	if (!p->control_locked) {
		p->vel[0] += (wish[0] * max_speed - p->vel[0]) * k;
		p->vel[2] += (wish[2] * max_speed - p->vel[2]) * k;
	}

	{
		bool was_grounded = (p->coyote > 0.0f);
		p->grounded = false;
		p->vel[1] -= GRAVITY * p->gravity_mult * dt;
		if (p->vel[1] < TERMINAL_VEL * p->gravity_mult)
			p->vel[1] = TERMINAL_VEL * p->gravity_mult;

		/* X with step-up for small bumps/slopes */
		{
			float old_x = p->pos[0];
			float old_vx = p->vel[0];
			p->pos[0] += p->vel[0] * dt;
			resolve_axis(p, lvl, 0);
			if (was_grounded && old_vx != 0.0f && p->vel[0] == 0.0f && fabsf(p->pos[0] - (old_x + old_vx * dt)) > 0.0001f) {
				vec3 try_pos;
				float step;
				bool stepped = false;
				for (step = 0.05f; step <= STEP_UP_MAX; step += 0.05f) {
					glm_vec3_copy(p->pos, try_pos);
					try_pos[0] = old_x + old_vx * dt;
					try_pos[1] = p->pos[1] + step;
					if (player_blocked_at(p, lvl, try_pos))
						continue;
					/* also make sure original raised position is clear */
					{
						vec3 up_pos;
						glm_vec3_copy(p->pos, up_pos);
						up_pos[1] = p->pos[1] + step;
						if (player_blocked_at(p, lvl, up_pos))
							continue;
					}
					p->pos[0] = try_pos[0];
					p->pos[1] = try_pos[1];
					p->vel[0] = old_vx;
					stepped = true;
					break;
				}
				(void)stepped;
			}
		}

		/* Z with step-up for small bumps/slopes */
		{
			float old_z = p->pos[2];
			float old_vz = p->vel[2];
			p->pos[2] += p->vel[2] * dt;
			resolve_axis(p, lvl, 2);
			if (was_grounded && old_vz != 0.0f && p->vel[2] == 0.0f && fabsf(p->pos[2] - (old_z + old_vz * dt)) > 0.0001f) {
				vec3 try_pos;
				float step;
				for (step = 0.05f; step <= STEP_UP_MAX; step += 0.05f) {
					glm_vec3_copy(p->pos, try_pos);
					try_pos[2] = old_z + old_vz * dt;
					try_pos[1] = p->pos[1] + step;
					if (player_blocked_at(p, lvl, try_pos))
						continue;
					{
						vec3 up_pos;
						glm_vec3_copy(p->pos, up_pos);
						up_pos[1] = p->pos[1] + step;
						if (player_blocked_at(p, lvl, up_pos))
							continue;
					}
					p->pos[2] = try_pos[2];
					p->pos[1] = try_pos[1];
					p->vel[2] = old_vz;
					break;
				}
			}
		}

		p->pos[1] += p->vel[1] * dt;
		resolve_axis(p, lvl, 1);
	}

	/* Air damping: gradually reduce horizontal velocity when airborne
	 * with no movement input, making jump arcs more predictable. */
	if (!p->grounded && !p->control_locked
	    && !input_down(in, KEY_W) && !input_down(in, KEY_S)
	    && !input_down(in, KEY_A) && !input_down(in, KEY_D)) {
		if (p->vel[0] != 0.0f || p->vel[2] != 0.0f) {
			float damp = 1.0f - expf(-AIR_DAMP * dt);

			p->vel[0] *= 1.0f - damp;
			p->vel[2] *= 1.0f - damp;
		}
	}

	if (p->grounded) {
		p->coyote = COYOTE_TIME;
		p->jumping = false;
		p->jump_cut = false;
	}

	/* Try ledge grab after movement/collision (only when airborne). */
	if (!p->grounded && !p->control_locked)
		try_ledge_grab(p, lvl, wish);
}
