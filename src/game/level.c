#include <math.h>
#include <string.h>

#include "config.h"
#include "core/log.h"
#include "game/level.h"

void level_init(struct level *lvl)
{
	memset(lvl, 0, sizeof(*lvl));
	lvl->player_spawn[0] = SPAWN_X;
	lvl->player_spawn[1] = SPAWN_Y;
	lvl->player_spawn[2] = SPAWN_Z;
	lvl->player_facing = PLAYER_START_FACING;
	lvl->bot_spawn[0] = BOT_SPAWN_X;
	lvl->bot_spawn[1] = BOT_SPAWN_Y;
	lvl->bot_spawn[2] = BOT_SPAWN_Z;
	lvl->bot_facing = BOT_SPAWN_FACING;
	lvl->bot_spacing_x = BOT_SPAWN_SPACING_X;
	lvl->bot_spacing_z = BOT_SPAWN_SPACING_Z;
}

bool level_add_box(struct level *lvl, vec3 min, vec3 max)
{
	if (lvl->count >= LEVEL_MAX_BOXES) {
		log_error("level box limit reached");
		return false;
	}
	glm_vec3_copy(min, lvl->boxes[lvl->count].min);
	glm_vec3_copy(max, lvl->boxes[lvl->count].max);
	lvl->count++;
	return true;
}

void level_init_test(struct level *lvl)
{
	level_init(lvl);

	/* Start/ground platform (spawn is at 0,1,6). */
	level_add_box(lvl, (vec3){ -6.0f, -1.0f, -2.0f },
		      (vec3){  6.0f,  0.0f, 10.0f });

	/* Warm-up steps forward (-Z). */
	level_add_box(lvl, (vec3){ -2.0f, 0.0f, -5.0f },
		      (vec3){  2.0f, 1.0f, -2.0f });
	level_add_box(lvl, (vec3){ -2.0f, 1.0f, -8.5f },
		      (vec3){  2.0f, 2.0f, -5.5f });

	/* Gap jump to a mid platform. */
	level_add_box(lvl, (vec3){ -2.5f, 1.5f, -13.5f },
		      (vec3){  2.5f, 2.5f, -10.0f });

	/* Side branch to the right (teaches camera/movement). */
	level_add_box(lvl, (vec3){ 4.5f, 2.0f, -14.0f },
		      (vec3){ 8.0f, 3.0f, -10.5f });
	level_add_box(lvl, (vec3){ 9.5f, 3.0f, -16.0f },
		      (vec3){ 12.5f, 4.0f, -12.5f });

	/* Climb back toward center. */
	level_add_box(lvl, (vec3){ 5.0f, 4.0f, -19.0f },
		      (vec3){ 8.5f, 5.0f, -15.5f });
	level_add_box(lvl, (vec3){ -0.5f, 4.5f, -21.5f },
		      (vec3){ 3.5f, 5.5f, -17.5f });

	/* Small landing pad below goal path (forgiveness). */
	level_add_box(lvl, (vec3){ -4.0f, -0.5f, -18.0f },
		      (vec3){  4.0f,  0.5f, -14.5f });

	/* Final elevated goal platform (last = tinted gold by renderer). */
	level_add_box(lvl, (vec3){ -3.0f, 5.5f, -27.0f },
		      (vec3){  3.0f, 6.5f, -22.5f });
}

static void add_box(struct level *lvl, float x0,float y0,float z0,float x1,float y1,float z1)
{
	level_add_box(lvl, (vec3){x0,y0,z0}, (vec3){x1,y1,z1});
}

static void add_tree(struct level *lvl, float x, float z, float trunk_h, float crown_y, float crown_h)
{
	/* trunk */
	add_box(lvl, x - 0.35f, 0.0f, z - 0.35f, x + 0.35f, trunk_h, z + 0.35f);
	/* canopy (boxy stylized) */
	add_box(lvl, x - 1.4f, crown_y, z - 1.4f, x + 1.4f, crown_y + crown_h, z + 1.4f);
}

void level_init_forest(struct level *lvl)
{
	level_init(lvl);

	/* Main ground / clearings */
	add_box(lvl, -18.0f, -1.0f, -18.0f, 18.0f, 0.0f, 18.0f);

	/* Central arena bump (small hill) */
	add_box(lvl, -3.0f, 0.0f, -3.0f, 3.0f, 0.6f, 3.0f);
	add_box(lvl, -1.5f, 0.6f, -1.5f, 1.5f, 1.1f, 1.5f);

	/* Spawn side platforms / stumps */
	add_box(lvl, -8.5f, 0.0f, -2.0f, -5.5f, 1.0f, 2.0f);   /* Krisp side stump */
	add_box(lvl,  5.5f, 0.0f, -2.0f,  8.5f, 1.0f, 2.0f);   /* Dummy side stump */

	/* Logs/bridges */
	add_box(lvl, -5.5f, 0.35f, -0.8f, -3.0f, 0.75f, 0.8f);
	add_box(lvl,  3.0f, 0.35f, -0.8f,  5.5f, 0.75f, 0.8f);

	/* Side routes */
	add_box(lvl, -10.0f, 0.0f,  5.0f, -6.0f, 1.4f, 8.0f);
	add_box(lvl,  -8.0f, 1.4f,  6.0f, -4.5f, 2.0f, 8.0f);
	add_box(lvl,   6.0f, 0.0f, -8.0f, 10.0f, 1.4f, -5.0f);
	add_box(lvl,   4.5f, 1.4f, -8.0f,  8.0f, 2.0f, -6.0f);

	/* Elevated lookout platforms */
	add_box(lvl, -12.0f, 0.0f, -10.0f, -9.0f, 2.4f, -7.0f);
	add_box(lvl,   9.0f, 0.0f,   7.0f, 12.0f, 2.4f, 10.0f);
	add_box(lvl, -11.5f, 2.4f, -9.5f, -9.5f, 2.8f, -7.5f);
	add_box(lvl,   9.5f, 2.4f,  7.5f, 11.5f, 2.8f,  9.5f);

	/* Cover rocks / fallen logs */
	add_box(lvl, -2.5f, 0.0f,  6.0f,  0.5f, 1.0f, 7.2f);
	add_box(lvl,  1.5f, 0.0f, -7.5f,  4.5f, 1.0f, -6.2f);
	add_box(lvl, -0.8f, 0.0f, -10.5f, 0.8f, 1.8f, -9.0f);
	add_box(lvl, -0.8f, 0.0f,  9.0f,  0.8f, 1.8f, 10.5f);

	/* Border trees (visual + collision cover), keep inside bounds */
	add_tree(lvl, -15.0f, -15.0f, 2.8f, 2.6f, 1.8f);
	add_tree(lvl, -15.0f,  -8.0f, 2.6f, 2.4f, 1.8f);
	add_tree(lvl, -15.0f,   0.0f, 3.0f, 2.8f, 1.8f);
	add_tree(lvl, -15.0f,   8.0f, 2.6f, 2.4f, 1.8f);
	add_tree(lvl, -15.0f,  15.0f, 2.8f, 2.6f, 1.8f);

	add_tree(lvl,  15.0f, -15.0f, 2.8f, 2.6f, 1.8f);
	add_tree(lvl,  15.0f,  -8.0f, 2.6f, 2.4f, 1.8f);
	add_tree(lvl,  15.0f,   0.0f, 3.0f, 2.8f, 1.8f);
	add_tree(lvl,  15.0f,   8.0f, 2.6f, 2.4f, 1.8f);
	add_tree(lvl,  15.0f,  15.0f, 2.8f, 2.6f, 1.8f);

	add_tree(lvl, -8.0f, -15.0f, 2.7f, 2.5f, 1.8f);
	add_tree(lvl,  0.0f, -15.0f, 3.1f, 2.9f, 1.8f);
	add_tree(lvl,  8.0f, -15.0f, 2.7f, 2.5f, 1.8f);

	add_tree(lvl, -8.0f,  15.0f, 2.7f, 2.5f, 1.8f);
	add_tree(lvl,  0.0f,  15.0f, 3.1f, 2.9f, 1.8f);
	add_tree(lvl,  8.0f,  15.0f, 2.7f, 2.5f, 1.8f);

	/* Inner trees for forest feel / lanes */
	add_tree(lvl, -9.0f, -4.0f, 2.4f, 2.2f, 1.6f);
	add_tree(lvl,  9.0f,  4.0f, 2.4f, 2.2f, 1.6f);
}

void level_init_battlefield(struct level *lvl)
{
	level_init(lvl);

	/* Main stage slab with a stepped floating-island underside. */
	add_box(lvl, -8.0f, -0.8f, -7.0f, 8.0f, 0.0f, 7.0f);
	add_box(lvl, -6.0f, -1.5f, -5.0f, 6.0f, -0.8f, 5.0f);
	add_box(lvl, -3.5f, -2.5f, -3.0f, 3.5f, -1.5f, 3.0f);

	/* Melee-style Battlefield layout adapted to 3D: left/right lower
	 * platforms and one high center platform, all jump-reachable with hop's
	 * single jump. */
	add_box(lvl, -7.6f, 0.8f, -1.6f, -3.6f, 1.2f, 1.6f);
	add_box(lvl,  3.6f, 0.8f, -1.6f,  7.6f, 1.2f, 1.6f);
	add_box(lvl, -2.2f, 1.9f, -1.4f,  2.2f, 2.3f, 1.4f);

	lvl->player_spawn[0] = BATTLEFIELD_PLAYER_SPAWN_X;
	lvl->player_spawn[1] = BATTLEFIELD_PLAYER_SPAWN_Y;
	lvl->player_spawn[2] = BATTLEFIELD_PLAYER_SPAWN_Z;
	lvl->player_facing = BATTLEFIELD_PLAYER_FACING;
	lvl->bot_spawn[0] = BATTLEFIELD_BOT_SPAWN_X;
	lvl->bot_spawn[1] = BATTLEFIELD_BOT_SPAWN_Y;
	lvl->bot_spawn[2] = BATTLEFIELD_BOT_SPAWN_Z;
	lvl->bot_facing = BATTLEFIELD_BOT_FACING;
	lvl->bot_spacing_x = BATTLEFIELD_BOT_SPACING_X;
	lvl->bot_spacing_z = BATTLEFIELD_BOT_SPACING_Z;
}

const char *level_map_name(int map_id)
{
	(void)map_id;
	return "Battlefield Space";
}

int level_map_count(void)
{
	return 1;
}

void level_init_by_id(struct level *lvl, int map_id)
{
	(void)map_id;
	level_init_battlefield(lvl);
}

void level_player_spawn(const struct level *lvl, vec3 out, float *facing)
{
	glm_vec3_copy((float *)lvl->player_spawn, out);
	if (facing)
		*facing = lvl->player_facing;
}

void level_bot_spawn(const struct level *lvl, int idx, vec3 out, float *facing)
{
	out[0] = lvl->bot_spawn[0] + (float)(idx % 2) * lvl->bot_spacing_x;
	out[1] = lvl->bot_spawn[1];
	out[2] = lvl->bot_spawn[2] - (float)idx * lvl->bot_spacing_z;
	if (facing)
		*facing = lvl->bot_facing;
}


float level_ray_distance(const struct level *lvl, vec3 origin, vec3 dir,
			 float max_dist, float pad)
{
	float best = max_dist;

	for (int i = 0; i < lvl->count; i++) {
		const struct box *b = &lvl->boxes[i];
		float tmin = 0.0f;
		float tmax = best;
		bool miss = false;

		for (int a = 0; a < 3 && !miss; a++) {
			float lo = b->min[a] - pad;
			float hi = b->max[a] + pad;

			if (fabsf(dir[a]) < 1e-6f) {
				if (origin[a] < lo || origin[a] > hi)
					miss = true;
			} else {
				float inv = 1.0f / dir[a];
				float t1 = (lo - origin[a]) * inv;
				float t2 = (hi - origin[a]) * inv;

				if (t1 > t2) {
					float tmp = t1;

					t1 = t2;
					t2 = tmp;
				}
				if (t1 > tmin) tmin = t1;
				if (t2 < tmax) tmax = t2;
				if (tmin > tmax)
					miss = true;
			}
		}
		/* tmin == 0 means the ray starts inside the box; ignore it. */
		if (!miss && tmin > 0.0f && tmin < best)
			best = tmin;
	}
	return best;
}
