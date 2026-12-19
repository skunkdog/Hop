#ifndef CHARACTER_H
#define CHARACTER_H

#include <cglm/cglm.h>

#include "game/moves.h"

enum char_kind {
	CHAR_ROOK = 0,
	CHAR_VESPER,
	CHAR_KESTREL,
	CHAR_BOULDER,
	CHAR_COUNT
};

struct character_def {
	enum char_kind kind;
	const char *name;
	const char *tagline;
	float weight;
	float speed;
	float gravity;
	float jump;
	float scale;
	float preferred_range;
	float normal_window;
	vec3 tint;
	int normal_moves[MOVE_MAX_CHAIN];
	int normal_count;
	int strong_move;
	int special_move;
	int recovery_move;
};

const struct character_def *character_get(enum char_kind kind);
const char *character_name(enum char_kind kind);
const struct move_def *character_normal_move(const struct character_def *def, int step);
const struct move_def *character_slot_move(const struct character_def *def,
					   enum move_slot slot, int step);

#endif
