#ifndef LAN_H
#define LAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "core/input.h"
#include "game/actor.h"
#include "game/match.h"
#include "game/projectile.h"
#include "platform/net.h"

/* ------------------------------------------------------------------ */
/* Packet types and input commands                                    */
/* ------------------------------------------------------------------ */

enum lan_msg_type {
	LAN_MSG_HELLO = 1,
	LAN_MSG_WELCOME = 2,
	LAN_MSG_LOBBY = 3,
	LAN_MSG_READY = 4,
	LAN_MSG_START = 5,
	LAN_MSG_REJECT = 6,
	LAN_MSG_PING = 7,
	LAN_MSG_PONG = 8,
	LAN_MSG_INPUT = 9,
	LAN_MSG_SNAPSHOT = 10,
	LAN_MSG_BYE = 11,
	LAN_MSG_ACTION = 12,
	LAN_MSG_DISCOVER = 13,
	LAN_MSG_OFFER = 14
};

enum lan_reject_code {
	LAN_REJECT_NONE = 0,
	LAN_REJECT_FULL = 1,
	LAN_REJECT_VERSION = 2,
	LAN_REJECT_BUSY = 3,
	LAN_REJECT_BUILD = 4
};

enum lan_ctrl_action {
	LAN_ACTION_NONE = 0,
	LAN_ACTION_NEXT_ROUND = 1,
	LAN_ACTION_RETURN_LOBBY = 2
};

/* Held bits. */
#define LAN_HELD_W      (1u << 0)
#define LAN_HELD_S      (1u << 1)
#define LAN_HELD_A      (1u << 2)
#define LAN_HELD_D      (1u << 3)
#define LAN_HELD_JUMP   (1u << 4)
#define LAN_HELD_SHIELD (1u << 5)
#define LAN_HELD_LMB    (1u << 6)
#define LAN_HELD_RMB    (1u << 7)

/* One-frame press bits. */
#define LAN_PRESS_W      (1u << 0)
#define LAN_PRESS_S      (1u << 1)
#define LAN_PRESS_A      (1u << 2)
#define LAN_PRESS_D      (1u << 3)
#define LAN_PRESS_JUMP   (1u << 4)
#define LAN_PRESS_SHIELD (1u << 5)
#define LAN_PRESS_LMB    (1u << 6)
#define LAN_PRESS_RMB    (1u << 7)
#define LAN_PRESS_SPECIAL  (1u << 8)
#define LAN_PRESS_RECOVERY (1u << 9)

/* Canonical per-fighter input used by host simulation and client replay. */
struct lan_input_cmd {
	uint32_t seq;
	int16_t yaw_q;
	int16_t pitch_q;
	uint8_t held;
	uint16_t pressed;
};

void lan_input_to_cmd(const struct input *in, float yaw, float pitch,
		      uint32_t seq, bool jump_edge,
		      struct lan_input_cmd *out);
void lan_cmd_to_input(const struct lan_input_cmd *cmd, struct input *out);

/* ------------------------------------------------------------------ */
/* Snapshot representation (decoded; wire serialization is explicit)  */
/* ------------------------------------------------------------------ */

struct lan_actor_snap {
	enum char_kind kind;
	bool alive;
	float hit_flash;
	float anim_time;
	float facing;
	float damage_pct;
	float kb_weight;
	vec3 tint;
	float attack_anim_timer;
	int attack_anim_step;
	int8_t grab_target; /* -1 or actor index 0..1 */
	vec3 grab_forward;
	struct player body;
	struct combat_state combat;
	int32_t move_index; /* -1 when idle */
	struct move_state moves;
};

struct lan_projectile_snap {
	enum projectile_kind kind;
	vec3 pos;
	vec3 vel;
	float life;
	float radius;
	float damage;
	float knockback;
	float upward;
	float gravity;
	float bounce_damp;
	int bounces_left;
	int move_id;
	int8_t owner; /* -1 or actor index 0..1 */
};

struct lan_explosion_snap {
	vec3 pos;
	float radius;
	float timer;
};

struct lan_snapshot {
	uint32_t tick;
	uint32_t ack_input;
	struct match_state match;
	struct lan_actor_snap actor[2];
	int projectile_count;
	struct lan_projectile_snap projectiles[MAX_PROJECTILES];
	int explosion_count;
	struct lan_explosion_snap explosions[EXPLOSION_FX_SLOTS];
};

/* Pure input/snapshot helpers. */
size_t lan_cmd_encode(uint8_t *buf, size_t cap, const struct lan_input_cmd *cmd);
bool lan_cmd_decode(const uint8_t *buf, size_t len, struct lan_input_cmd *out);
size_t lan_input_packet_encode(uint8_t *buf, size_t cap, uint32_t base_seq,
			       const struct lan_input_cmd *cmds, int count);
bool lan_input_packet_decode(const uint8_t *buf, size_t len, uint32_t *base_seq,
			     struct lan_input_cmd *cmds, int *count);

size_t lan_snapshot_encode(uint8_t *buf, size_t cap,
			   const struct lan_snapshot *snap);
bool lan_snapshot_decode(const uint8_t *buf, size_t len,
			 struct lan_snapshot *out);

void lan_snapshot_capture(struct lan_snapshot *snap, uint32_t tick,
			  uint32_t ack_input, const struct actor *actor0,
			  const struct actor *actor1,
			  const struct projectile_list *projectiles,
			  const struct match_state *match);
/* `swap_perspective` converts host-perspective match state for the guest. */
void lan_snapshot_apply(const struct lan_snapshot *snap,
			struct actor *actor_slot0, struct actor *actor_slot1,
			struct projectile_list *projectiles,
			struct match_state *match, bool swap_perspective);

/* ------------------------------------------------------------------ */
/* Networked session state machine                                    */
/* ------------------------------------------------------------------ */

enum lan_role {
	LAN_ROLE_NONE = 0,
	LAN_ROLE_HOST,
	LAN_ROLE_CLIENT
};

enum lan_phase {
	LAN_PHASE_IDLE = 0,
	LAN_PHASE_HOSTING,
	LAN_PHASE_CONNECTING,
	LAN_PHASE_LOBBY,
	LAN_PHASE_PLAYING,
	LAN_PHASE_DISCONNECTED
};

struct lan_session {
	enum lan_role role;
	enum lan_phase phase;
	struct net_socket sock;
	struct net_addr peer;
	bool peer_known;

	uint32_t local_nonce;
	uint32_t remote_nonce;
	uint32_t ctrl_seq;          /* guest control sequence */
	uint32_t remote_ctrl_seq;   /* host's last seen guest control seq */
	uint32_t processed_ctrl_seq;/* host last processed action seq */
	uint32_t ready_seq;
	uint32_t start_seq;
	uint32_t pending_action_seq;

	double time;
	double phase_time;
	double last_recv;
	double ping_sent;
	float send_timer;
	float ping_timer;
	float start_window;
	float start_repeat_timer;
	bool start_sending;
	float ping_ms;
	float jitter_ms;
	float loss_hint;
	uint32_t ping_id;
	bool ping_outstanding;

	int reject_code;
	char status[HOP_LAN_STATUS_MAX];
	bool listening;

	/* Lobby state. Host is authoritative for map/rules; each side owns its
	 * own fighter and ready flag. */
	int player_id; /* 0 host, 1 guest */
	int map_id;
	int rounds_to_win;
	int host_char;
	int client_char;
	bool host_ready;
	bool client_ready;
	bool lobby_send_pending;
	enum lan_ctrl_action pending_action;

	/* Host: assembled guest inputs and acknowledgment. */
	uint32_t next_remote_seq;
	uint32_t input_ack;
	struct lan_input_cmd remote_hist[HOP_LAN_INPUT_HISTORY];
	bool remote_valid[HOP_LAN_INPUT_HISTORY];
	struct lan_input_cmd remote_last;
	double remote_last_recv;

	/* Client: outgoing input history. */
	uint32_t input_seq;
	struct lan_input_cmd input_hist[HOP_LAN_INPUT_HISTORY];

	/* Snapshot fragment reassembly (client). */
	bool rx_have_seq;
	uint32_t rx_snap_seq;
	uint16_t rx_snap_len;
	uint8_t rx_frag_total;
	uint8_t rx_frag_count;
	uint32_t rx_frag_mask;
	uint8_t rx_snap_buf[HOP_LAN_SNAPSHOT_MAX];

	/* Decoded snapshot ring (client), most recent at snapshots[head]. */
	struct lan_snapshot snapshots[HOP_LAN_SNAPSHOT_RING];
	int snap_head;
	int snap_count;
	uint32_t snap_last_tick;
	bool has_snapshot;

	/* Events consumed by app. */
	bool event_connected;
	bool event_start;
	bool event_disconnected;
	bool event_rejected;
	bool pending_next_round;
	bool pending_return_lobby;
	bool event_return_lobby;
};

/* Lifecycle. */
void lan_session_init(struct lan_session *s);
void lan_session_shutdown(struct lan_session *s);
bool lan_host_start(struct lan_session *s, int port);
bool lan_client_start(struct lan_session *s, const char *host, int port);
void lan_session_leave(struct lan_session *s);

/* Pump sockets and timers. Call every tick/frame before simulation. */
void lan_session_poll(struct lan_session *s, float dt);

/* Lobby / match control. */
void lan_host_set_lobby(struct lan_session *s, int map_id, int rounds_to_win,
			int host_char);
void lan_host_set_ready(struct lan_session *s, bool ready, int host_char);
bool lan_client_set_ready(struct lan_session *s, bool ready, int client_char);
void lan_client_request_action(struct lan_session *s, enum lan_ctrl_action act);
void lan_client_clear_action(struct lan_session *s);
void lan_host_ack_action(struct lan_session *s);
bool lan_host_can_start(const struct lan_session *s);
void lan_host_begin_match(struct lan_session *s);
void lan_host_return_to_lobby(struct lan_session *s);
void lan_host_send_snapshot(struct lan_session *s,
			    const struct lan_snapshot *snap);

/* Host consumes one guest command per simulation tick. */
void lan_host_next_input(struct lan_session *s, struct lan_input_cmd *out);
/* Guest publishes its local command and transmits redundant history. */
void lan_client_submit_input(struct lan_session *s,
			     const struct lan_input_cmd *cmd);
const struct lan_input_cmd *lan_client_pending_cmd(const struct lan_session *s,
						   uint32_t seq);
const struct lan_snapshot *lan_client_latest_snapshot(const struct lan_session *s);
bool lan_client_sample_actor(const struct lan_session *s, int actor_index,
			     float interp_ticks, vec3 out_pos, float *out_facing);
float lan_cmd_yaw(const struct lan_input_cmd *cmd);
float lan_cmd_pitch(const struct lan_input_cmd *cmd);

void lan_session_set_status(struct lan_session *s, const char *fmt, ...);

#endif
