#include "game/character.h"

#include <stddef.h>

static const struct character_def CHARACTERS[CHAR_COUNT] = {
	{
		.kind = CHAR_ROOK,
		.name = "Rook",
		.tagline = "Balanced all-rounder",
		.weight = ROOK_WEIGHT,
		.speed = ROOK_SPEED,
		.gravity = ROOK_GRAVITY,
		.jump = ROOK_JUMP,
		.scale = ROOK_SCALE,
		.preferred_range = ROOK_PREFERRED_RANGE,
		.normal_window = ROOK_NORMAL_COMBO_WINDOW,
		.tint = { 0.35f, 0.78f, 0.92f },
		.normal_moves = { MOVE_IDX_ROOK_JAB1, MOVE_IDX_ROOK_JAB2, MOVE_IDX_ROOK_JAB3 },
		.normal_count = 3,
		.strong_move = MOVE_IDX_ROOK_STRONG,
		.special_move = MOVE_IDX_ROOK_ORB,
		.recovery_move = MOVE_IDX_ROOK_RECOVERY
	},
	{
		.kind = CHAR_VESPER,
		.name = "Vesper",
		.tagline = "Fast rushdown",
		.weight = VESPER_WEIGHT,
		.speed = VESPER_SPEED,
		.gravity = VESPER_GRAVITY,
		.jump = VESPER_JUMP,
		.scale = VESPER_SCALE,
		.preferred_range = VESPER_PREFERRED_RANGE,
		.normal_window = 0.0f,
		.tint = { 0.93f, 0.38f, 0.72f },
		.normal_moves = { MOVE_IDX_VESPER_STRIKE, 0, 0 },
		.normal_count = 1,
		.strong_move = MOVE_IDX_VESPER_DASH,
		.special_move = MOVE_IDX_VESPER_BOLT,
		.recovery_move = MOVE_IDX_VESPER_RECOVERY
	},
	{
		.kind = CHAR_KESTREL,
		.name = "Kestrel",
		.tagline = "Sword spacing / counter",
		.weight = KESTREL_WEIGHT,
		.speed = KESTREL_SPEED,
		.gravity = KESTREL_GRAVITY,
		.jump = KESTREL_JUMP,
		.scale = KESTREL_SCALE,
		.preferred_range = KESTREL_PREFERRED_RANGE,
		.normal_window = KESTREL_NORMAL_COMBO_WINDOW,
		.tint = { 0.96f, 0.82f, 0.32f },
		.normal_moves = { MOVE_IDX_KESTREL_ARC1, MOVE_IDX_KESTREL_ARC2, MOVE_IDX_KESTREL_ARC3 },
		.normal_count = 3,
		.strong_move = MOVE_IDX_KESTREL_LUNGE,
		.special_move = MOVE_IDX_KESTREL_COUNTER,
		.recovery_move = MOVE_IDX_KESTREL_RECOVERY
	},
	{
		.kind = CHAR_BOULDER,
		.name = "Boulder",
		.tagline = "Heavy grappler",
		.weight = BOULDER_WEIGHT,
		.speed = BOULDER_SPEED,
		.gravity = BOULDER_GRAVITY,
		.jump = BOULDER_JUMP,
		.scale = BOULDER_SCALE,
		.preferred_range = BOULDER_PREFERRED_RANGE,
		.normal_window = BOULDER_NORMAL_COMBO_WINDOW,
		.tint = { 0.88f, 0.52f, 0.25f },
		.normal_moves = { MOVE_IDX_BOULDER_HIT1, MOVE_IDX_BOULDER_HIT2, 0 },
		.normal_count = 2,
		.strong_move = MOVE_IDX_BOULDER_CHARGE,
		.special_move = MOVE_IDX_BOULDER_SLAM,
		.recovery_move = MOVE_IDX_BOULDER_RECOVERY
	}
};

const struct character_def *character_get(enum char_kind kind)
{
	if ((int)kind < 0 || kind >= CHAR_COUNT)
		return &CHARACTERS[0];
	return &CHARACTERS[kind];
}

const char *character_name(enum char_kind kind)
{
	return character_get(kind)->name;
}

const struct move_def *character_normal_move(const struct character_def *def, int step)
{
	if (!def || def->normal_count <= 0 || step < 0 || step >= def->normal_count)
		return NULL;
	return move_get((enum move_index)def->normal_moves[step]);
}

const struct move_def *character_slot_move(const struct character_def *def,
					   enum move_slot slot, int step)
{
	if (!def)
		return NULL;
	switch (slot) {
	case MOVE_SLOT_NORMAL:
		return character_normal_move(def, step);
	case MOVE_SLOT_STRONG:
		return move_get((enum move_index)def->strong_move);
	case MOVE_SLOT_SPECIAL:
		return move_get((enum move_index)def->special_move);
	case MOVE_SLOT_RECOVERY:
		return move_get((enum move_index)def->recovery_move);
	default:
		return NULL;
	}
}
