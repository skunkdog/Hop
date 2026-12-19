#define _POSIX_C_SOURCE 200809L
#include "platform/audio.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct wav_spec {
	int sample_rate;
	int frames;
	float freq;
	float freq2;
	float decay;
	float volume;
	float noise;
	float sweep;
	float attack;
	float shape; /* 0 sine, 1 square-ish, 2 triangle-ish */
};

static void write_u16le(FILE *f, uint16_t v) { fputc(v & 0xff, f); fputc((v >> 8) & 0xff, f); }
static void write_u32le(FILE *f, uint32_t v)
{
	fputc((int)(v & 0xff), f);
	fputc((int)((v >> 8) & 0xff), f);
	fputc((int)((v >> 16) & 0xff), f);
	fputc((int)((v >> 24) & 0xff), f);
}

static float clampf(float v, float lo, float hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static float osc_shape(float phase, float shape)
{
	float s = sinf(phase);
	if (shape < 0.5f) return s;
	if (shape < 1.5f) return s >= 0.0f ? 1.0f : -1.0f;
	/* triangle */
	{
		float t = fmodf(phase / (2.0f * (float)M_PI), 1.0f);
		if (t < 0.0f) t += 1.0f;
		return 4.0f * fabsf(t - 0.5f) - 1.0f;
	}
}

static bool write_wav(const char *path, const struct wav_spec *s)
{
	FILE *f = fopen(path, "wb");
	uint32_t data_size;
	uint32_t riff_size;
	int i;
	if (!f) return false;
	data_size = (uint32_t)s->frames * 2u; /* mono 16-bit */
	riff_size = 36u + data_size;
	fwrite("RIFF", 1, 4, f);
	write_u32le(f, riff_size);
	fwrite("WAVE", 1, 4, f);
	fwrite("fmt ", 1, 4, f);
	write_u32le(f, 16u); /* PCM chunk size */
	write_u16le(f, 1u); /* PCM */
	write_u16le(f, 1u); /* mono */
	write_u32le(f, (uint32_t)s->sample_rate);
	write_u32le(f, (uint32_t)s->sample_rate * 2u); /* byte rate */
	write_u16le(f, 2u); /* block align */
	write_u16le(f, 16u); /* bits */
	fwrite("data", 1, 4, f);
	write_u32le(f, data_size);

	for (i = 0; i < s->frames; i++) {
		float t = (float)i / (float)s->sample_rate;
		float env = expf(-t * s->decay);
		float attack = s->attack > 0.0001f ? clampf(t / s->attack, 0.0f, 1.0f) : 1.0f;
		float phase = 2.0f * (float)M_PI * (s->freq + s->sweep * t) * t;
		float v = osc_shape(phase, s->shape);
		if (s->freq2 > 0.0f)
			v += 0.45f * sinf(2.0f * (float)M_PI * s->freq2 * t);
		if (s->noise > 0.0f) {
			uint32_t x = (uint32_t)i * 1103515245u + 12345u;
			float n = ((float)((x >> 16) & 0x7fff) / 16384.0f) - 1.0f;
			v += n * s->noise;
		}
		v *= env * attack * s->volume;
		v = clampf(v, -1.0f, 1.0f);
		{
			int16_t s16 = (int16_t)(v * 32767.0f);
			fputc((int)(s16 & 0xff), f);
			fputc((int)((s16 >> 8) & 0xff), f);
		}
	}
	fclose(f);
	return true;
}

static const char *pick_player(void)
{
	if (access("/usr/bin/aplay", X_OK) == 0) return "/usr/bin/aplay";
	if (access("/usr/bin/paplay", X_OK) == 0) return "/usr/bin/paplay";
	return NULL;
}

static float note_hz(int midi)
{
	return 440.0f * powf(2.0f, ((float)midi - 69.0f) / 12.0f);
}

static bool write_music_wav(const char *path, enum music_id id)
{
	FILE *f;
	int sample_rate = 22050;
	int seconds = (id == MUSIC_FIGHT) ? 24 : 28;
	int frames = sample_rate * seconds;
	uint32_t data_size;
	uint32_t riff_size;
	int i;
	/* C minor-ish pentatonic */
	static const int menu_notes[] = { 60, 63, 67, 70, 67, 63, 58, 62 };
	static const int fight_notes[] = { 48, 48, 55, 51, 48, 48, 58, 55 };
	const int *notes = (id == MUSIC_FIGHT) ? fight_notes : menu_notes;
	int note_count = 8;
	float bpm = (id == MUSIC_FIGHT) ? 132.0f : 96.0f;
	float step = 60.0f / bpm / 2.0f; /* 8th notes */

	if (!path || id == MUSIC_NONE) return false;
	f = fopen(path, "wb");
	if (!f) return false;
	data_size = (uint32_t)frames * 2u;
	riff_size = 36u + data_size;
	fwrite("RIFF", 1, 4, f);
	write_u32le(f, riff_size);
	fwrite("WAVE", 1, 4, f);
	fwrite("fmt ", 1, 4, f);
	write_u32le(f, 16u);
	write_u16le(f, 1u);
	write_u16le(f, 1u);
	write_u32le(f, (uint32_t)sample_rate);
	write_u32le(f, (uint32_t)sample_rate * 2u);
	write_u16le(f, 2u);
	write_u16le(f, 16u);
	fwrite("data", 1, 4, f);
	write_u32le(f, data_size);

	for (i = 0; i < frames; i++) {
		float t = (float)i / (float)sample_rate;
		int step_i = (int)(t / step);
		int note = notes[step_i % note_count];
		float step_t = t - (float)step_i * step;
		float env = expf(-step_t * (id == MUSIC_FIGHT ? 7.0f : 4.5f));
		float bass_note = (id == MUSIC_FIGHT) ? ((step_i % 4 == 0) ? 36.0f : 43.0f) : ((step_i % 4 == 0) ? 48.0f : 55.0f);
		float bass = osc_shape(2.0f * (float)M_PI * bass_note * 1.0f * t, 2.0f) * 0.18f;
		float arp = osc_shape(2.0f * (float)M_PI * note_hz(note + ((step_i % 16 == 7) ? 12 : 0)) * t, (id == MUSIC_FIGHT) ? 1.0f : 0.0f);
		float pad = sinf(2.0f * (float)M_PI * note_hz(note - 12) * t) * 0.05f;
		float hat = 0.0f;
		if ((step_i % 2) == 1) {
			uint32_t x = (uint32_t)i * 1664525u + 1013904223u;
			float n = ((float)((x >> 16) & 0x7fff) / 16384.0f) - 1.0f;
			hat = n * expf(-step_t * 35.0f) * 0.05f;
		}
		{
			float kick = 0.0f;
			if ((step_i % 4) == 0) {
				float kt = step_t;
				kick = sinf(2.0f * (float)M_PI * (70.0f - kt * 120.0f) * kt) * expf(-kt * 18.0f) * 0.20f;
			}
			float v = bass + arp * env * 0.16f + pad + hat + kick;
			float vol = (id == MUSIC_FIGHT) ? 0.55f : 0.45f;
			v = clampf(v * vol, -1.0f, 1.0f);
			{
				int16_t s16 = (int16_t)(v * 32767.0f);
				fputc((int)(s16 & 0xff), f);
				fputc((int)((s16 >> 8) & 0xff), f);
			}
		}
	}
	fclose(f);
	return true;
}

static void audio_reap_children(struct audio *a)
{
	int status;
	pid_t pid;
	(void)a;
	for (;;) {
		pid = waitpid(-1, &status, WNOHANG);
		if (pid <= 0)
			break;
		if (a && a->music_pid > 0 && pid == a->music_pid) {
			a->music_pid = -1;
			/* mark for restart in update by leaving music_current set */
		}
	}
}

static pid_t spawn_player(const char *player, const char *path)
{
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		int fd = open("/dev/null", O_RDWR);
		if (fd >= 0) { dup2(fd, STDOUT_FILENO); dup2(fd, STDERR_FILENO); if (fd > 2) close(fd); }
		if (strstr(player, "aplay")) {
			execl(player, player, "-q", path, (char *)NULL);
		} else {
			execl(player, player, path, (char *)NULL);
		}
		_exit(127);
	}
	return pid;
}

bool audio_init(struct audio *a, bool enabled)
{
	static const struct wav_spec specs[SFX_COUNT] = {
		[SFX_JUMP] = { 22050, 2205, 320.0f, 640.0f, 8.0f, 0.35f, 0.0f, 220.0f, 0.005f, 0.0f },
		[SFX_LAND] = { 22050, 1800, 120.0f, 0.0f, 12.0f, 0.35f, 0.35f, -40.0f, 0.002f, 2.0f },
		[SFX_HIT] = { 22050, 1600, 180.0f, 90.0f, 14.0f, 0.42f, 0.25f, -60.0f, 0.001f, 1.0f },
		[SFX_SHIELD] = { 22050, 1400, 520.0f, 780.0f, 10.0f, 0.22f, 0.05f, -120.0f, 0.002f, 0.0f },
		[SFX_GRAB] = { 22050, 1200, 220.0f, 110.0f, 10.0f, 0.30f, 0.05f, -30.0f, 0.002f, 2.0f },
		[SFX_THROW] = { 22050, 1800, 260.0f, 520.0f, 9.0f, 0.36f, 0.05f, 120.0f, 0.002f, 0.0f },
		[SFX_SHOOT] = { 22050, 1500, 660.0f, 990.0f, 12.0f, 0.25f, 0.02f, -220.0f, 0.001f, 0.0f },
		[SFX_KO] = { 22050, 7000, 220.0f, 110.0f, 2.8f, 0.40f, 0.10f, -35.0f, 0.002f, 1.0f },
		[SFX_MENU_MOVE] = { 22050, 700, 440.0f, 0.0f, 18.0f, 0.18f, 0.0f, 0.0f, 0.001f, 0.0f },
		[SFX_MENU_SELECT] = { 22050, 1400, 523.0f, 784.0f, 9.0f, 0.24f, 0.0f, 40.0f, 0.001f, 0.0f },
		[SFX_DODGE] = { 22050, 1200, 380.0f, 760.0f, 12.0f, 0.24f, 0.08f, 260.0f, 0.001f, 2.0f },
		[SFX_RESPAWN] = { 22050, 2600, 520.0f, 1040.0f, 5.5f, 0.22f, 0.02f, 180.0f, 0.01f, 0.0f },
		[SFX_ROUND_WIN] = { 22050, 5000, 392.0f, 784.0f, 2.2f, 0.26f, 0.0f, 25.0f, 0.01f, 0.0f },
		[SFX_ROUND_LOSE] = { 22050, 5200, 220.0f, 110.0f, 2.0f, 0.24f, 0.02f, -20.0f, 0.01f, 2.0f }
	};
	int i;
	memset(a, 0, sizeof(*a));
	a->enabled = enabled;
	a->available = false;
	a->music_pid = -1;
	a->music_current = MUSIC_NONE;
	if (!enabled)
		return true;
	if (!pick_player())
		return true;
	snprintf(a->dir, sizeof(a->dir), "/tmp/opencode/hop_sfx_%ld", (long)getpid());
	mkdir("/tmp/opencode", 0755);
	if (mkdir(a->dir, 0755) != 0) {
		/* may already exist; continue */
	}
	for (i = 0; i < SFX_COUNT; i++) {
		snprintf(a->paths[i], sizeof(a->paths[i]), "%s/%d.wav", a->dir, i);
		if (!write_wav(a->paths[i], &specs[i]))
			return true;
	}
	for (i = 1; i < MUSIC_COUNT; i++) {
		snprintf(a->music_paths[i], sizeof(a->music_paths[i]), "%s/music_%d.wav", a->dir, i);
		if (!write_music_wav(a->music_paths[i], (enum music_id)i))
			return true;
	}
	a->available = true;
	/* Do not SIG_IGN: audio_update() reaps children and tracks music pid. */
	return true;
}

void audio_update(struct audio *a, float dt)
{
	const char *player;
	if (!a) return;
	for (int i = 0; i < SFX_COUNT; i++) {
		if (a->sfx_cooldowns[i] > 0.0f) {
			a->sfx_cooldowns[i] -= dt;
			if (a->sfx_cooldowns[i] < 0.0f) a->sfx_cooldowns[i] = 0.0f;
		}
	}
	audio_reap_children(a);
	if (!a->enabled || !a->available) return;
	if (a->music_current != MUSIC_NONE && a->music_pid <= 0) {
		player = pick_player();
		if (player) {
			a->music_pid = spawn_player(player, a->music_paths[a->music_current]);
		}
	}
}

void audio_play(struct audio *a, enum sfx_id id)
{
	audio_play_cooldown(a, id, 0.0f);
}

void audio_play_cooldown(struct audio *a, enum sfx_id id, float cooldown)
{
	const char *player;
	pid_t pid;
	if (!a || !a->enabled || !a->available) return;
	if (id < 0 || id >= SFX_COUNT) return;
	if (a->sfx_cooldowns[id] > 0.0f) return;
	player = pick_player();
	if (!player) return;
	pid = spawn_player(player, a->paths[id]);
	if (pid > 0 && cooldown > 0.0f)
		a->sfx_cooldowns[id] = cooldown;
	else if (pid > 0)
		a->sfx_cooldowns[id] = 0.02f;
}

void audio_music_set(struct audio *a, enum music_id id)
{
	if (!a) return;
	if (id < MUSIC_NONE || id >= MUSIC_COUNT) id = MUSIC_NONE;
	if (a->music_current == id) return;
	/* stop current */
	if (a->music_pid > 0) {
		kill(a->music_pid, SIGTERM);
		/* reap later in audio_update; also try now */
		waitpid(a->music_pid, NULL, WNOHANG);
		a->music_pid = -1;
	}
	a->music_current = id;
	/* next audio_update() will start it */
}

void audio_shutdown(struct audio *a)
{
	int i;
	if (!a) return;
	if (a->music_pid > 0) {
		kill(a->music_pid, SIGTERM);
		waitpid(a->music_pid, NULL, 0);
		a->music_pid = -1;
	}
	/* reap any remaining SFX children */
	while (waitpid(-1, NULL, WNOHANG) > 0) {}
	for (i = 0; i < SFX_COUNT; i++) {
		if (a->paths[i][0]) unlink(a->paths[i]);
	}
	for (i = 1; i < MUSIC_COUNT; i++) {
		if (a->music_paths[i][0]) unlink(a->music_paths[i]);
	}
	if (a->dir[0]) rmdir(a->dir);
	a->available = false;
	a->music_current = MUSIC_NONE;
}
