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
	p->sprinting = false;
	p->sprint_exhausted = false;
	p->stamina = STAMINA_MAX;
	p->is_sliding = false;
	glm_vec3_zero(p->slide_normal);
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
		} else if (p->vel[axis] < 0.0f) {
			p->pos[axis] = b->max[axis] + p->radius;
		} else {
			continue;
		}
		p->vel[axis] = 0.0f;
	}
}

void player_update(struct player *p, const struct level *lvl,
		   const struct input *in, bool jump, float cam_yaw, float dt)
{
	vec3 wish = { 0.0f, 0.0f, 0.0f };
	vec3 forward = { -sinf(cam_yaw), 0.0f, -cosf(cam_yaw) };
	vec3 right = { cosf(cam_yaw), 0.0f, -sinf(cam_yaw) };
	float fwd = (float)input_down(in, KEY_W) - (float)input_down(in, KEY_S);
	float side = (float)input_down(in, KEY_D) - (float)input_down(in, KEY_A);
	bool moving = (fwd != 0.0f || side != 0.0f);
	bool want_sprint = moving && input_down(in, KEY_LEFT_SHIFT);
	bool sprinting;
	float max_speed;
	float accel;
	float k;

	/* Sprint hysteresis: once stamina runs dry, sprinting stays off until a
	 * little stamina has regenerated. Without this the speed limit flickers
	 * between run and sprint every frame while the shift key is held. */
	if (p->stamina <= 0.0f)
		p->sprint_exhausted = true;
	else if (p->stamina >= STAMINA_SPRINT_MIN)
		p->sprint_exhausted = false;
	sprinting = want_sprint && !p->sprint_exhausted;
	p->sprinting = sprinting;
	max_speed = sprinting ? SPRINT_SPEED : RUN_SPEED;

	wish[0] = forward[0] * fwd + right[0] * side;
	wish[2] = forward[2] * fwd + right[2] * side;
	if (glm_vec3_norm2(wish) > 1e-6f)
		glm_vec3_normalize(wish);

	if (jump)
		p->jump_buffer = JUMP_BUFFER;
	else if (p->jump_buffer > 0.0f)
		p->jump_buffer -= dt;

	if (p->coyote > 0.0f)
		p->coyote -= dt;

	if (p->jump_buffer > 0.0f && (p->grounded || p->coyote > 0.0f)) {
		bool coyote_jump = !p->grounded;
		p->vel[1] = JUMP_SPEED;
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

	// Variable jump height: releasing Space while rising shortens the jump.
	if (p->jumping && p->jump_cut && !input_down(in, KEY_SPACE) && p->vel[1] > 0.0f) {
		float cut = JUMP_SPEED * JUMP_CUT_MULT;

		if (p->vel[1] > cut)
			p->vel[1] = cut;
		p->jump_cut = false;
	}

	// Jump sustain: holding Space briefly after jump start gives one small boost.
	if (p->jumping && input_down(in, KEY_SPACE)) {
		if (p->jump_sustain < JUMP_SUSTAIN_TIME) {
			p->jump_sustain += dt;
			if (p->jump_sustain >= JUMP_SUSTAIN_TIME) {
				p->jump_sustain = JUMP_SUSTAIN_TIME;
				p->vel[1] += JUMP_SUSTAIN_IMPULSE;
			}
		}
		/* After the sustain window elapses, do nothing (prevents repeated boosts). */
	} else if (!input_down(in, KEY_SPACE)) {
		p->jump_sustain = 0.0f;
	}

	/* Stamina drains whenever the sprint is actually active (ground or air),
	 * so holding shift mid-jump cannot refill the meter for free. */
	if (sprinting) {
		p->stamina -= STAMINA_DRAIN_RATE * dt;
		if (p->stamina < 0.0f)
			p->stamina = 0.0f;
	} else {
		float regen = STAMINA_REGEN_RATE;
		if (!moving)
			regen *= STAMINA_IDLE_REGEN_MULT;
		p->stamina += regen * dt;
		if (p->stamina > STAMINA_MAX)
			p->stamina = STAMINA_MAX;
	}

	accel = p->grounded ? GROUND_ACCEL : AIR_ACCEL;
	k = 1.0f - expf(-accel * dt);
	p->vel[0] += (wish[0] * max_speed - p->vel[0]) * k;
	p->vel[2] += (wish[2] * max_speed - p->vel[2]) * k;

	p->grounded = false;
	p->vel[1] -= GRAVITY * dt;
	if (p->vel[1] < TERMINAL_VEL)
		p->vel[1] = TERMINAL_VEL;

	p->pos[0] += p->vel[0] * dt;
	resolve_axis(p, lvl, 0);
	p->pos[2] += p->vel[2] * dt;
	resolve_axis(p, lvl, 2);
	p->pos[1] += p->vel[1] * dt;
	resolve_axis(p, lvl, 1);

	/* Air damping: gradually reduce horizontal velocity when airborne
	 * with no movement input, making jump arcs more predictable. */
	if (!p->grounded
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
}
