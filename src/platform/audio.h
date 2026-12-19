#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>
#include <sys/types.h>

enum sfx_id {
	SFX_JUMP = 0,
	SFX_LAND,
	SFX_HIT,
	SFX_SHIELD,
	SFX_GRAB,
	SFX_THROW,
	SFX_SHOOT,
	SFX_KO,
	SFX_MENU_MOVE,
	SFX_MENU_SELECT,
	SFX_DODGE,
	SFX_RESPAWN,
	SFX_ROUND_WIN,
	SFX_ROUND_LOSE,
	SFX_COUNT
};

enum music_id {
	MUSIC_NONE = 0,
	MUSIC_MENU,
	MUSIC_FIGHT,
	MUSIC_COUNT
};

struct audio {
	bool enabled;
	bool available;
	char dir[256];
	char paths[SFX_COUNT][320];
	char music_paths[MUSIC_COUNT][320];
	pid_t music_pid;
	enum music_id music_current;
	float sfx_cooldowns[SFX_COUNT];
};

bool audio_init(struct audio *a, bool enabled);
void audio_update(struct audio *a, float dt);
void audio_play(struct audio *a, enum sfx_id id);
void audio_play_cooldown(struct audio *a, enum sfx_id id, float cooldown);
void audio_music_set(struct audio *a, enum music_id id);
void audio_shutdown(struct audio *a);

#endif
