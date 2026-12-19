#include "game/lan.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "core/input.h"

#define LAN_HDR_SIZE 12u
#define LAN_MAGIC_U32 ((uint32_t)HOP_LAN_MAGIC)

/* ------------------------------------------------------------------ */
/* Small explicit little-endian helpers                               */
/* ------------------------------------------------------------------ */

static void wr_u16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xffu);
	p[1] = (uint8_t)((v >> 8) & 0xffu);
}

static void wr_u32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xffu);
	p[1] = (uint8_t)((v >> 8) & 0xffu);
	p[2] = (uint8_t)((v >> 16) & 0xffu);
	p[3] = (uint8_t)((v >> 24) & 0xffu);
}

static uint16_t rd_u16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_u32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t make_nonce(const void *salt, double t)
{
	uint32_t v = (uint32_t)((uintptr_t)salt >> 4);
	v ^= (uint32_t)(t * 1000.0);
	v = v * 2654435761u + 0x9e3779b9u;
	if (v == 0)
		v = 1;
	return v;
}

void lan_session_set_status(struct lan_session *s, const char *fmt, ...)
{
	va_list ap;

	if (!s || !fmt)
		return;
	va_start(ap, fmt);
	vsnprintf(s->status, sizeof(s->status), fmt, ap);
	va_end(ap);
}

/* ------------------------------------------------------------------ */
/* Packet transmit helpers                                            */
/* ------------------------------------------------------------------ */

static void send_to(struct lan_session *s, const struct net_addr *to,
		    uint8_t type, uint32_t seq, const void *payload, size_t len)
{
	uint8_t pkt[HOP_LAN_MAX_PACKET];

	if (!net_socket_valid(&s->sock) || !to || len > sizeof(pkt) - LAN_HDR_SIZE)
		return;
	wr_u32(pkt, LAN_MAGIC_U32);
	wr_u16(pkt + 4, (uint16_t)HOP_LAN_VERSION);
	pkt[6] = type;
	pkt[7] = 0;
	wr_u32(pkt + 8, seq);
	if (len > 0 && payload)
		memcpy(pkt + LAN_HDR_SIZE, payload, len);
	net_send(&s->sock, to, pkt, LAN_HDR_SIZE + len);
}

static void send_peer(struct lan_session *s, uint8_t type, uint32_t seq,
		      const void *payload, size_t len)
{
	if (!s->peer_known)
		return;
	send_to(s, &s->peer, type, seq, payload, len);
}

static void send_hello(struct lan_session *s)
{
	uint8_t p[8];

	wr_u32(p, s->local_nonce);
	wr_u32(p + 4, (uint32_t)HOP_LAN_BUILD_ID);
	if (s->role == LAN_ROLE_CLIENT)
		send_to(s, &s->peer, LAN_MSG_HELLO, s->local_nonce, p, sizeof(p));
	else
		send_peer(s, LAN_MSG_HELLO, s->local_nonce, p, sizeof(p));
}

static void send_welcome(struct lan_session *s, const struct net_addr *to)
{
	uint8_t p[16];

	wr_u32(p, s->remote_nonce);
	wr_u32(p + 4, s->local_nonce);
	wr_u32(p + 8, (uint32_t)s->player_id);
	wr_u32(p + 12, (uint32_t)HOP_LAN_BUILD_ID);
	send_to(s, to, LAN_MSG_WELCOME, s->start_seq, p, sizeof(p));
}

static void send_lobby(struct lan_session *s)
{
	uint8_t p[16];

	p[0] = (uint8_t)s->map_id;
	p[1] = (uint8_t)s->rounds_to_win;
	p[2] = (uint8_t)s->host_char;
	p[3] = (uint8_t)s->client_char;
	p[4] = s->host_ready ? 1u : 0u;
	p[5] = s->client_ready ? 1u : 0u;
	p[6] = (s->phase == LAN_PHASE_PLAYING) ? 1u : 0u;
	p[7] = 0;
	wr_u32(p + 8, s->processed_ctrl_seq);
	wr_u32(p + 12, s->start_seq);
	send_peer(s, LAN_MSG_LOBBY, s->ctrl_seq, p, sizeof(p));
	s->lobby_send_pending = false;
}

static void send_ready(struct lan_session *s)
{
	uint8_t p[2];

	p[0] = s->client_ready ? 1u : 0u;
	p[1] = (uint8_t)s->client_char;
	send_peer(s, LAN_MSG_READY, s->ready_seq, p, sizeof(p));
}

static void send_start(struct lan_session *s)
{
	uint8_t p[8];

	p[0] = (uint8_t)s->map_id;
	p[1] = (uint8_t)s->rounds_to_win;
	p[2] = (uint8_t)s->host_char;
	p[3] = (uint8_t)s->client_char;
	wr_u32(p + 4, s->local_nonce);
	send_peer(s, LAN_MSG_START, s->start_seq, p, sizeof(p));
}

static void send_action(struct lan_session *s)
{
	uint8_t p[1];

	p[0] = (uint8_t)s->pending_action;
	send_peer(s, LAN_MSG_ACTION, s->pending_action_seq, p, sizeof(p));
}

static void send_reject(struct lan_session *s, const struct net_addr *to, int code)
{
	uint8_t p[1];

	p[0] = (uint8_t)code;
	send_to(s, to, LAN_MSG_REJECT, 0, p, sizeof(p));
}

static void send_ping(struct lan_session *s)
{
	uint8_t p[4];

	s->ping_id++;
	wr_u32(p, s->ping_id);
	send_peer(s, LAN_MSG_PING, s->ping_id, p, sizeof(p));
	s->ping_outstanding = true;
	s->ping_sent = s->time;
}

static void send_pong(struct lan_session *s, uint32_t id)
{
	uint8_t p[4];

	wr_u32(p, id);
	send_peer(s, LAN_MSG_PONG, id, p, sizeof(p));
}

static void send_offer_to(struct lan_session *s, const struct net_addr *to)
{
	uint8_t p[24];
	char name[16];
	size_t n;

	if (!s || !to)
		return;
	memset(p, 0, sizeof(p));
	p[0] = (uint8_t)HOP_LAN_VERSION;
	p[1] = (uint8_t)s->phase;
	p[2] = (uint8_t)s->map_id;
	p[3] = (uint8_t)s->rounds_to_win;
	p[4] = (uint8_t)s->host_char;
	p[5] = (s->phase == LAN_PHASE_HOSTING) ? 1u : 0u;
	snprintf(name, sizeof(name), "HOP Host");
	n = strlen(name);
	if (n > 15) n = 15;
	memcpy(p + 8, name, n);
	send_to(s, to, LAN_MSG_OFFER, 0, p, sizeof(p));
}

static void send_offer_broadcast(struct lan_session *s)
{
	struct net_addr bcast;

	if (!s || !net_socket_valid(&s->sock))
		return;
	if (!net_addr_broadcast(&bcast, HOP_LAN_PORT))
		return;
	send_offer_to(s, &bcast);
}

/* ------------------------------------------------------------------ */
/* Session lifecycle                                                  */
/* ------------------------------------------------------------------ */

void lan_session_init(struct lan_session *s)
{
	if (!s)
		return;
	memset(s, 0, sizeof(*s));
	s->sock.fd = -1;
	s->phase = LAN_PHASE_IDLE;
	s->role = LAN_ROLE_NONE;
	s->map_id = 0;
	s->rounds_to_win = 3;
	s->host_char = 0;
	s->client_char = 0;
	snprintf(s->status, sizeof(s->status), "LAN ready");
}

void lan_session_shutdown(struct lan_session *s)
{
	if (!s)
		return;
	net_socket_close(&s->sock);
	s->sock.fd = -1;
	s->phase = LAN_PHASE_IDLE;
}

static void session_reset(struct lan_session *s)
{
	char keep[HOP_LAN_STATUS_MAX];

	memcpy(keep, s->status, sizeof(keep));
	net_socket_close(&s->sock);
	memset(s, 0, sizeof(*s));
	s->sock.fd = -1;
	memcpy(s->status, keep, sizeof(keep));
	s->phase = LAN_PHASE_IDLE;
	s->role = LAN_ROLE_NONE;
	s->rounds_to_win = 3;
}

void lan_session_leave(struct lan_session *s)
{
	if (!s)
		return;
	if (s->peer_known && s->phase != LAN_PHASE_IDLE &&
	    s->phase != LAN_PHASE_DISCONNECTED)
		send_peer(s, LAN_MSG_BYE, 0, NULL, 0);
	session_reset(s);
	lan_session_set_status(s, "Left LAN");
}

bool lan_host_start(struct lan_session *s, int port)
{
	if (!s || port <= 0 || port > 65535)
		return false;
	session_reset(s);
	if (!net_socket_open(&s->sock, port)) {
		lan_session_set_status(s, "Could not bind UDP port %d", port);
		return false;
	}
	net_enable_broadcast(&s->sock);
	s->role = LAN_ROLE_HOST;
	s->phase = LAN_PHASE_HOSTING;
	s->player_id = 0;
	s->local_nonce = make_nonce(s, s->time + (double)port);
	s->start_seq = 1;
	s->map_id = 0;
	s->rounds_to_win = 3;
	s->host_char = 0;
	s->client_char = 0;
	s->host_ready = false;
	s->client_ready = false;
	s->listening = true;
	{
		char ip[64];
		net_local_ipv4(ip, sizeof(ip));
		lan_session_set_status(s, "Hosting on %s:%d - waiting for player", ip, port);
	}
	return true;
}

bool lan_client_start(struct lan_session *s, const char *host, int port)
{
	struct net_addr addr;

	if (!s || !host || !host[0] || port <= 0 || port > 65535)
		return false;
	if (!net_addr_from_host(&addr, host, port)) {
		if (s->phase == LAN_PHASE_IDLE || s->role == LAN_ROLE_NONE)
			session_reset(s);
		lan_session_set_status(s, "Invalid host address: %s", host);
		return false;
	}
	session_reset(s);
	if (!net_socket_open(&s->sock, 0)) {
		lan_session_set_status(s, "Could not open UDP socket");
		return false;
	}
	s->role = LAN_ROLE_CLIENT;
	s->phase = LAN_PHASE_CONNECTING;
	s->player_id = 1;
	s->peer = addr;
	s->peer_known = true;
	s->local_nonce = make_nonce(s, s->time + (double)port);
	s->send_timer = 0.0f;
	send_hello(s);
	lan_session_set_status(s, "Connecting to %s:%d...", host, port);
	return true;
}

/* ------------------------------------------------------------------ */
/* Snapshot transport                                                 */
/* ------------------------------------------------------------------ */

static void push_snapshot(struct lan_session *s, const struct lan_snapshot *snap)
{
	if (s->has_snapshot && snap->tick <= s->snap_last_tick)
		return;
	s->snap_head = (s->snap_head + 1) % HOP_LAN_SNAPSHOT_RING;
	s->snapshots[s->snap_head] = *snap;
	if (s->snap_count < HOP_LAN_SNAPSHOT_RING)
		s->snap_count++;
	s->snap_last_tick = snap->tick;
	s->has_snapshot = true;
}

static void clear_snapshots(struct lan_session *s)
{
	s->rx_have_seq = false;
	s->rx_snap_seq = 0;
	s->rx_frag_count = 0;
	s->rx_frag_mask = 0;
	s->snap_head = 0;
	s->snap_count = 0;
	s->snap_last_tick = 0;
	s->has_snapshot = false;
}

void lan_host_send_snapshot(struct lan_session *s, const struct lan_snapshot *snap)
{
	uint8_t raw[HOP_LAN_SNAPSHOT_MAX];
	uint8_t pkt[HOP_LAN_FRAG_SIZE + 8];
	size_t total;
	int frags;
	int i;

	if (!s || !snap || s->role != LAN_ROLE_HOST || s->phase != LAN_PHASE_PLAYING)
		return;
	total = lan_snapshot_encode(raw, sizeof(raw), snap);
	if (total == 0)
		return;
	frags = (int)((total + HOP_LAN_FRAG_SIZE - 1) / HOP_LAN_FRAG_SIZE);
	if (frags <= 0 || frags > HOP_LAN_MAX_FRAGS)
		return;
	for (i = 0; i < frags; i++) {
		size_t off = (size_t)i * HOP_LAN_FRAG_SIZE;
		size_t chunk = total - off;

		if (chunk > HOP_LAN_FRAG_SIZE)
			chunk = HOP_LAN_FRAG_SIZE;
		wr_u32(pkt, snap->tick);
		wr_u16(pkt + 4, (uint16_t)total);
		pkt[6] = (uint8_t)i;
		pkt[7] = (uint8_t)frags;
		memcpy(pkt + 8, raw + off, chunk);
		send_peer(s, LAN_MSG_SNAPSHOT, snap->tick, pkt, 8u + chunk);
	}
}

static void handle_snapshot_frag(struct lan_session *s, uint32_t hdr_seq,
				 const uint8_t *p, size_t len)
{
	uint32_t tick;
	uint16_t total;
	uint8_t idx, count;
	size_t chunk, expected;

	if (len < 8 || s->role != LAN_ROLE_CLIENT ||
	    s->phase != LAN_PHASE_PLAYING)
		return;
	tick = rd_u32(p);
	total = rd_u16(p + 4);
	idx = p[6];
	count = p[7];
	chunk = len - 8;
	if (tick != hdr_seq || total == 0 || total > HOP_LAN_SNAPSHOT_MAX)
		return;
	if (count == 0 || count > HOP_LAN_MAX_FRAGS || idx >= count)
		return;
	expected = (size_t)count * HOP_LAN_FRAG_SIZE;
	if ((size_t)total > expected ||
	    (size_t)total <= (size_t)(count - 1) * HOP_LAN_FRAG_SIZE)
		return;
	if (idx + 1 < count) {
		if (chunk != HOP_LAN_FRAG_SIZE)
			return;
	} else if (chunk != (size_t)total - (size_t)idx * HOP_LAN_FRAG_SIZE) {
		return;
	}
	if (s->rx_have_seq && tick < s->rx_snap_seq)
		return;
	if (!s->rx_have_seq || tick != s->rx_snap_seq) {
		s->rx_have_seq = true;
		s->rx_snap_seq = tick;
		s->rx_snap_len = total;
		s->rx_frag_total = count;
		s->rx_frag_count = 0;
		s->rx_frag_mask = 0;
	} else if (s->rx_snap_len != total || s->rx_frag_total != count) {
		return;
	}
	if (s->rx_frag_mask & (1u << idx))
		return;
	memcpy(s->rx_snap_buf + (size_t)idx * HOP_LAN_FRAG_SIZE, p + 8, chunk);
	s->rx_frag_mask |= (1u << idx);
	s->rx_frag_count++;
	if (s->rx_frag_count >= count) {
		struct lan_snapshot snap;

		s->rx_have_seq = false;
		if (lan_snapshot_decode(s->rx_snap_buf, total, &snap))
			push_snapshot(s, &snap);
	}
}

/* ------------------------------------------------------------------ */
/* Incoming message handlers                                          */
/* ------------------------------------------------------------------ */

static void handle_hello(struct lan_session *s, const struct net_addr *from,
			 uint32_t seq, const uint8_t *p, size_t len)
{
	uint32_t nonce;
	uint32_t build_id = 0;

	if (len < 4)
		return;
	nonce = rd_u32(p);
	if (len >= 8)
		build_id = rd_u32(p + 4);
	if (s->role == LAN_ROLE_HOST) {
		if (len < 8 || build_id != (uint32_t)HOP_LAN_BUILD_ID) {
			send_reject(s, from, LAN_REJECT_BUILD);
			return;
		}
		if (!s->peer_known) {
			if (s->phase != LAN_PHASE_HOSTING)
				return;
			s->peer = *from;
			s->peer_known = true;
			s->remote_nonce = nonce;
			s->phase = LAN_PHASE_LOBBY;
			s->lobby_send_pending = true;
			s->event_connected = true;
			s->send_timer = 0.0f;
			s->last_recv = s->time;
			lan_session_set_status(s, "Player connected - lobby");
			send_welcome(s, from);
			send_lobby(s);
			return;
		}
		if (net_addr_equal(&s->peer, from)) {
			s->remote_nonce = nonce;
			s->last_recv = s->time;
			send_welcome(s, from);
			if (s->phase == LAN_PHASE_LOBBY || s->phase == LAN_PHASE_PLAYING)
				send_lobby(s);
			if (s->phase == LAN_PHASE_PLAYING)
				send_start(s);
			return;
		}
		/* Another machine tried to join while a match is active. */
		send_reject(s, from, (s->phase == LAN_PHASE_LOBBY ||
				      s->phase == LAN_PHASE_PLAYING) ?
				    LAN_REJECT_BUSY : LAN_REJECT_FULL);
		return;
	}
	(void)seq;
}

static void handle_welcome(struct lan_session *s, uint32_t seq,
			   const uint8_t *p, size_t len)
{
	uint32_t echo, host_nonce;
	uint32_t build_id = 0;

	if (s->role != LAN_ROLE_CLIENT || len < 12)
		return;
	echo = rd_u32(p);
	host_nonce = rd_u32(p + 4);
	if (len >= 16)
		build_id = rd_u32(p + 12);
	if (echo != s->local_nonce)
		return;
	if (len < 16 || build_id != (uint32_t)HOP_LAN_BUILD_ID) {
		s->reject_code = LAN_REJECT_BUILD;
		s->event_rejected = true;
		s->event_disconnected = true;
		s->phase = LAN_PHASE_DISCONNECTED;
		lan_session_set_status(s, "Rejected: game version/build mismatch");
		return;
	}
	if (s->phase == LAN_PHASE_CONNECTING) {
		s->remote_nonce = host_nonce;
		s->phase = LAN_PHASE_LOBBY;
		s->event_connected = true;
		s->send_timer = 0.0f;
		s->ready_seq = 0;
		s->client_ready = false;
		lan_session_set_status(s, "Connected - waiting in lobby");
		send_ready(s);
	}
	s->start_seq = seq;
}

static void handle_lobby(struct lan_session *s, const uint8_t *p, size_t len)
{
	uint8_t map_id, rounds, host_char, client_char, host_ready, client_ready;
	uint8_t in_match;
	uint32_t ack, start_seq;

	if (len < 16)
		return;
	map_id = p[0];
	rounds = p[1];
	host_char = p[2];
	client_char = p[3];
	host_ready = p[4];
	client_ready = p[5];
	in_match = p[6];
	ack = rd_u32(p + 8);
	start_seq = rd_u32(p + 12);
	if (map_id >= 16 || rounds < 1 || rounds > 9 ||
	    host_char >= CHAR_COUNT || client_char >= CHAR_COUNT ||
	    host_ready > 1 || client_ready > 1 || in_match > 1)
		return;
	if (s->role == LAN_ROLE_CLIENT) {
		s->map_id = map_id;
		s->rounds_to_win = rounds;
		s->host_char = host_char;
		s->host_ready = host_ready != 0;
		s->start_seq = start_seq;
		if (s->pending_action != LAN_ACTION_NONE && ack >= s->pending_action_seq) {
			s->pending_action = LAN_ACTION_NONE;
			s->pending_action_seq = 0;
		}
		if (s->phase == LAN_PHASE_PLAYING && !in_match &&
		    (s->phase_time > 0.25 || s->has_snapshot)) {
			s->phase = LAN_PHASE_LOBBY;
			s->phase_time = 0.0;
			s->event_return_lobby = true;
			clear_snapshots(s);
			s->client_ready = false;
			s->host_ready = false;
			s->pending_action = LAN_ACTION_NONE;
			s->pending_action_seq = 0;
			lan_session_set_status(s, "Back in lobby");
		}
	} else if (s->role == LAN_ROLE_HOST) {
		s->start_seq = start_seq;
	}
}

static void handle_ready(struct lan_session *s, uint32_t seq,
			 const uint8_t *p, size_t len)
{
	uint8_t ready, chr;

	if (s->role != LAN_ROLE_HOST || len < 2)
		return;
	/* Client missed START and is still in lobby: resend START. */
	if (s->phase == LAN_PHASE_PLAYING) {
		send_start(s);
		return;
	}
	if (s->phase != LAN_PHASE_LOBBY)
		return;
	ready = p[0];
	chr = p[1];
	if (ready > 1 || chr >= CHAR_COUNT)
		return;
	if (seq < s->ready_seq)
		return;
	s->ready_seq = seq;
	s->client_ready = ready != 0;
	s->client_char = chr;
	s->lobby_send_pending = true;
	s->send_timer = HOP_LAN_LOBBY_INTERVAL;
	send_lobby(s);
}

static void handle_start(struct lan_session *s, uint32_t seq,
			 const uint8_t *p, size_t len)
{
	uint8_t map_id, rounds, host_char, client_char;
	uint32_t host_nonce;

	if (s->role != LAN_ROLE_CLIENT || len < 8)
		return;
	map_id = p[0];
	rounds = p[1];
	host_char = p[2];
	client_char = p[3];
	host_nonce = rd_u32(p + 4);
	if (map_id >= 16 || rounds < 1 || rounds > 9 ||
	    host_char >= CHAR_COUNT || client_char >= CHAR_COUNT)
		return;
	if (host_nonce != s->remote_nonce)
		return;
	if (s->phase == LAN_PHASE_LOBBY) {
		s->map_id = map_id;
		s->rounds_to_win = rounds;
		s->host_char = host_char;
		s->client_char = client_char;
		s->phase = LAN_PHASE_PLAYING;
		s->phase_time = 0.0;
		s->event_start = true;
		s->pending_action = LAN_ACTION_NONE;
		s->pending_action_seq = 0;
		s->input_seq = 0;
		s->start_seq = seq;
		clear_snapshots(s);
		lan_session_set_status(s, "Match starting");
	}
}

static void handle_reject(struct lan_session *s, const uint8_t *p, size_t len)
{
	int code;

	if (s->role != LAN_ROLE_CLIENT || len < 1)
		return;
	code = (int)p[0];
	s->reject_code = code;
	s->event_rejected = true;
	s->event_disconnected = true;
	s->phase = LAN_PHASE_DISCONNECTED;
	if (code == LAN_REJECT_VERSION)
		lan_session_set_status(s, "Rejected: version mismatch");
	else if (code == LAN_REJECT_BUILD)
		lan_session_set_status(s, "Rejected: game version/build mismatch");
	else if (code == LAN_REJECT_BUSY || code == LAN_REJECT_FULL)
		lan_session_set_status(s, "Host already has a player");
	else
		lan_session_set_status(s, "Connection rejected");
}

static void handle_ping(struct lan_session *s, uint32_t id)
{
	send_pong(s, id);
}

static void handle_pong(struct lan_session *s, uint32_t id)
{
	if (!s->ping_outstanding || id != s->ping_id)
		return;
	{
		double rtt = (s->time - s->ping_sent) * 1000.0;
		float old = s->ping_ms;
		float jr;

		if (rtt < 0.0)
			rtt = 0.0;
		if (rtt > 9999.0)
			rtt = 9999.0;
		s->ping_ms = (float)rtt;
		jr = (float)fabs(rtt - (double)old);
		if (old <= 0.01f)
			s->jitter_ms = 0.0f;
		else
			s->jitter_ms = s->jitter_ms * (1.0f - HOP_LAN_JITTER_SMOOTH) + jr * HOP_LAN_JITTER_SMOOTH;
		s->loss_hint = 0.0f;
	}
	s->ping_outstanding = false;
}

static void handle_input(struct lan_session *s, const uint8_t *p, size_t len)
{
	struct lan_input_cmd cmds[64];
	uint32_t base = 0;
	int count = 0;

	if (s->role != LAN_ROLE_HOST || s->phase != LAN_PHASE_PLAYING)
		return;
	if (!lan_input_packet_decode(p, len, &base, cmds, &count))
		return;
	if (base == 0)
		return;
	/* If we fell more than a full history window behind (e.g. after a long
	 * network stall), resync to the oldest command in this packet so fresh
	 * inputs are never trapped outside the ring forever. */
	if (base > s->next_remote_seq + (uint32_t)HOP_LAN_INPUT_HISTORY - 1u)
		s->next_remote_seq = base;
	for (int i = 0; i < count; i++) {
		uint32_t seq = cmds[i].seq;
		uint32_t idx;

		if (seq == 0 || seq < s->next_remote_seq)
			continue;
		if (seq > s->next_remote_seq + (uint32_t)HOP_LAN_INPUT_HISTORY - 1u)
			continue;
		idx = seq % (uint32_t)HOP_LAN_INPUT_HISTORY;
		s->remote_hist[idx] = cmds[i];
		s->remote_valid[idx] = true;
		s->remote_last_recv = s->time;
	}
}

static void handle_action(struct lan_session *s, uint32_t seq,
			  const uint8_t *p, size_t len)
{
	int action;

	if (s->role != LAN_ROLE_HOST || len < 1)
		return;
	if (s->phase != LAN_PHASE_PLAYING)
		return;
	action = (int)p[0];
	if (action != LAN_ACTION_NEXT_ROUND && action != LAN_ACTION_RETURN_LOBBY)
		return;
	if (seq > s->remote_ctrl_seq)
		s->remote_ctrl_seq = seq;
	if (seq <= s->processed_ctrl_seq) {
		/* The previous acknowledgement may have been dropped; resend it. */
		send_lobby(s);
		return;
	}
	s->processed_ctrl_seq = seq;
	if (action == LAN_ACTION_NEXT_ROUND) {
		s->pending_next_round = true;
	} else if (action == LAN_ACTION_RETURN_LOBBY) {
		s->pending_return_lobby = true;
	}
}

static void handle_bye(struct lan_session *s)
{
	if (s->phase == LAN_PHASE_DISCONNECTED || s->phase == LAN_PHASE_IDLE)
		return;
	s->event_disconnected = true;
	s->phase = LAN_PHASE_DISCONNECTED;
	lan_session_set_status(s, "Other player left the game");
}

/* ------------------------------------------------------------------ */
/* Poll / dispatch                                                    */
/* ------------------------------------------------------------------ */

static void dispatch(struct lan_session *s, const struct net_addr *from,
		     uint8_t type, uint32_t seq, const uint8_t *p, size_t len)
{
	bool from_peer = s->peer_known && net_addr_equal(&s->peer, from);

	/* The host accepts the first HELLO while hosting and rejects any
	 * extra challengers that try to join an occupied lobby or match. */
	if (s->role == LAN_ROLE_HOST && type == LAN_MSG_HELLO) {
		if (s->phase == LAN_PHASE_HOSTING || s->phase == LAN_PHASE_LOBBY ||
		    s->phase == LAN_PHASE_PLAYING)
			handle_hello(s, from, seq, p, len);
		return;
	}
	if (!from_peer)
		return;

	s->last_recv = s->time;
	switch (type) {
	case LAN_MSG_HELLO:
		handle_hello(s, from, seq, p, len);
		break;
	case LAN_MSG_WELCOME:
		handle_welcome(s, seq, p, len);
		break;
	case LAN_MSG_LOBBY:
		handle_lobby(s, p, len);
		break;
	case LAN_MSG_READY:
		handle_ready(s, seq, p, len);
		break;
	case LAN_MSG_START:
		handle_start(s, seq, p, len);
		break;
	case LAN_MSG_REJECT:
		handle_reject(s, p, len);
		break;
	case LAN_MSG_PING:
		if (len >= 4)
			handle_ping(s, rd_u32(p));
		break;
	case LAN_MSG_PONG:
		if (len >= 4)
			handle_pong(s, rd_u32(p));
		break;
	case LAN_MSG_INPUT:
		handle_input(s, p, len);
		break;
	case LAN_MSG_SNAPSHOT:
		handle_snapshot_frag(s, seq, p, len);
		break;
	case LAN_MSG_ACTION:
		handle_action(s, seq, p, len);
		break;
	case LAN_MSG_BYE:
		handle_bye(s);
		break;
	default:
		break;
	}
}

void lan_session_poll(struct lan_session *s, float dt)
{
	uint8_t buf[HOP_LAN_MAX_PACKET];
	int guard;

	if (!s)
		return;
	if (dt < 0.0f)
		dt = 0.0f;
	if (dt > 0.25f)
		dt = 0.25f;
	s->time += (double)dt;
	s->phase_time += (double)dt;
	s->send_timer -= dt;
	s->ping_timer -= dt;
	s->start_repeat_timer -= dt;
	if (s->start_window > 0.0f)
		s->start_window -= dt;

	if (!net_socket_valid(&s->sock))
		return;

	for (guard = 0; guard < 128; guard++) {
		struct net_addr from;
		int n = net_recv(&s->sock, &from, buf, sizeof(buf));

		if (n <= 0)
			break;
		if (n < (int)LAN_HDR_SIZE)
			continue;
		if (rd_u32(buf) != LAN_MAGIC_U32)
			continue;
		if (rd_u16(buf + 4) != (uint16_t)HOP_LAN_VERSION) {
			if (s->role == LAN_ROLE_HOST && s->phase == LAN_PHASE_HOSTING &&
			    buf[6] == LAN_MSG_HELLO)
				send_reject(s, &from, LAN_REJECT_VERSION);
			continue;
		}
		/* LAN discovery: hosts advertise themselves to join screens. */
		if (buf[6] == LAN_MSG_DISCOVER) {
			if (s->role == LAN_ROLE_HOST &&
			    (s->phase == LAN_PHASE_HOSTING || s->phase == LAN_PHASE_LOBBY))
				send_offer_to(s, &from);
			continue;
		}
		if (buf[6] == LAN_MSG_OFFER) {
			/* Offers are consumed by the app discovery scanner, not sessions. */
			continue;
		}
		dispatch(s, &from, buf[6], rd_u32(buf + 8),
			 buf + LAN_HDR_SIZE, (size_t)n - LAN_HDR_SIZE);
	}

	switch (s->phase) {
	case LAN_PHASE_CONNECTING:
		if (s->send_timer <= 0.0f) {
			send_hello(s);
			s->send_timer = (float)HOP_LAN_HELLO_INTERVAL;
		}
		if (s->phase_time >= HOP_LAN_CONNECT_TIMEOUT) {
			s->phase = LAN_PHASE_DISCONNECTED;
			s->event_disconnected = true;
			lan_session_set_status(s, "Connection timed out");
		}
		break;
	case LAN_PHASE_HOSTING:
		/* Broadcast presence so join screens can auto-discover this host. */
		if (s->send_timer <= 0.0f) {
			send_offer_broadcast(s);
			s->send_timer = (float)HOP_LAN_DISCOVERY_INTERVAL;
		}
		break;
	case LAN_PHASE_LOBBY:
		if (s->role == LAN_ROLE_HOST) {
			if (s->send_timer <= 0.0f || s->lobby_send_pending) {
				send_lobby(s);
				send_offer_broadcast(s); /* keep visible to late scanners */
				s->send_timer = (float)HOP_LAN_LOBBY_INTERVAL;
			}
		} else if (s->role == LAN_ROLE_CLIENT) {
			if (s->send_timer <= 0.0f) {
				send_ready(s);
				s->send_timer = (float)HOP_LAN_LOBBY_INTERVAL;
			}
		}
		if (s->time - s->last_recv > HOP_LAN_TIMEOUT &&
		    s->phase == LAN_PHASE_LOBBY) {
			s->phase = LAN_PHASE_DISCONNECTED;
			s->event_disconnected = true;
			lan_session_set_status(s, "Connection timed out");
		}
		break;
	case LAN_PHASE_PLAYING:
		if (s->role == LAN_ROLE_HOST) {
			if (s->start_sending && s->start_window > 0.0f) {
				if (s->start_repeat_timer <= 0.0f) {
					send_start(s);
					s->start_repeat_timer = (float)HOP_LAN_START_REPEAT;
				}
			} else {
				s->start_sending = false;
			}
		} else if (s->role == LAN_ROLE_CLIENT) {
			if (s->pending_action != LAN_ACTION_NONE && s->send_timer <= 0.0f) {
				send_action(s);
				s->send_timer = (float)HOP_LAN_LOBBY_INTERVAL;
			}
		}
		if (s->time - s->last_recv > HOP_LAN_TIMEOUT) {
			s->phase = LAN_PHASE_DISCONNECTED;
			s->event_disconnected = true;
			lan_session_set_status(s, "Connection lost");
		}
		break;
	default:
		break;
	}

	if ((s->phase == LAN_PHASE_LOBBY || s->phase == LAN_PHASE_PLAYING) &&
	    net_socket_valid(&s->sock)) {
		if (s->ping_timer <= 0.0f) {
			if (s->ping_outstanding &&
			    s->time - s->ping_sent > 1.5) {
				s->ping_outstanding = false;
				s->loss_hint = 1.0f;
				if (s->jitter_ms < 100.0f) s->jitter_ms = 100.0f;
			}
			if (!s->ping_outstanding)
				send_ping(s);
			s->ping_timer = (float)HOP_LAN_PING_INTERVAL;
		}
	}
}

/* ------------------------------------------------------------------ */
/* Lobby / match control                                              */
/* ------------------------------------------------------------------ */

void lan_host_set_lobby(struct lan_session *s, int map_id, int rounds_to_win,
			int host_char)
{
	if (!s || s->role != LAN_ROLE_HOST)
		return;
	if (map_id < 0 || map_id >= 16)
		map_id = 0;
	if (rounds_to_win < 1 || rounds_to_win > 9)
		rounds_to_win = 3;
	if (host_char < 0 || host_char >= CHAR_COUNT)
		host_char = 0;
	if (s->map_id == map_id && s->rounds_to_win == rounds_to_win &&
	    s->host_char == host_char && !s->lobby_send_pending)
		return;
	s->map_id = map_id;
	s->rounds_to_win = rounds_to_win;
	s->host_char = host_char;
	s->lobby_send_pending = true;
	if (s->phase == LAN_PHASE_LOBBY)
		send_lobby(s);
}

void lan_host_set_ready(struct lan_session *s, bool ready, int host_char)
{
	if (!s || s->role != LAN_ROLE_HOST)
		return;
	if (host_char >= 0 && host_char < CHAR_COUNT)
		s->host_char = host_char;
	s->host_ready = ready;
	s->lobby_send_pending = true;
	s->send_timer = 0.0f;
	if (s->phase == LAN_PHASE_LOBBY)
		send_lobby(s);
}

bool lan_client_set_ready(struct lan_session *s, bool ready, int client_char)
{
	if (!s || s->role != LAN_ROLE_CLIENT || s->phase != LAN_PHASE_LOBBY)
		return false;
	if (client_char < 0 || client_char >= CHAR_COUNT)
		client_char = 0;
	if (s->client_ready == ready && s->client_char == client_char &&
	    s->ready_seq != 0)
		return true;
	s->client_ready = ready;
	s->client_char = client_char;
	s->ready_seq++;
	if (s->ready_seq == 0)
		s->ready_seq = 1;
	send_ready(s);
	s->send_timer = (float)HOP_LAN_LOBBY_INTERVAL;
	return true;
}

void lan_client_clear_action(struct lan_session *s)
{
	if (!s)
		return;
	s->pending_action = LAN_ACTION_NONE;
	s->pending_action_seq = 0;
}

void lan_host_ack_action(struct lan_session *s)
{
	if (!s || s->role != LAN_ROLE_HOST)
		return;
	s->lobby_send_pending = true;
	if (s->phase == LAN_PHASE_LOBBY || s->phase == LAN_PHASE_PLAYING)
		send_lobby(s);
}

void lan_client_request_action(struct lan_session *s, enum lan_ctrl_action act)
{
	if (!s || s->role != LAN_ROLE_CLIENT || s->phase != LAN_PHASE_PLAYING)
		return;
	if (act != LAN_ACTION_NEXT_ROUND && act != LAN_ACTION_RETURN_LOBBY)
		return;
	if (s->pending_action == act)
		return;
	s->ctrl_seq++;
	if (s->ctrl_seq == 0)
		s->ctrl_seq = 1;
	s->pending_action = act;
	s->pending_action_seq = s->ctrl_seq;
	send_action(s);
	s->send_timer = (float)HOP_LAN_LOBBY_INTERVAL;
}

bool lan_host_can_start(const struct lan_session *s)
{
	return s && s->role == LAN_ROLE_HOST && s->phase == LAN_PHASE_LOBBY &&
	       s->peer_known && s->host_ready && s->client_ready;
}

void lan_host_begin_match(struct lan_session *s)
{
	if (!s || s->role != LAN_ROLE_HOST || s->phase != LAN_PHASE_LOBBY)
		return;
	s->phase = LAN_PHASE_PLAYING;
	s->phase_time = 0.0;
	s->start_sending = true;
	s->start_window = (float)HOP_LAN_START_WINDOW;
	s->start_repeat_timer = 0.0f;
	s->lobby_send_pending = false;
	s->next_remote_seq = 1;
	s->input_ack = 0;
	memset(s->remote_valid, 0, sizeof(s->remote_valid));
	memset(&s->remote_last, 0, sizeof(s->remote_last));
	s->remote_last_recv = s->time;
	s->ping_timer = 0.0f;
	send_start(s);
	lan_session_set_status(s, "Match started");
}

void lan_host_return_to_lobby(struct lan_session *s)
{
	if (!s || s->role != LAN_ROLE_HOST)
		return;
	if (s->phase == LAN_PHASE_DISCONNECTED || s->phase == LAN_PHASE_IDLE)
		return;
	s->phase = LAN_PHASE_LOBBY;
	s->host_ready = false;
	s->client_ready = false;
	s->pending_next_round = false;
	s->pending_return_lobby = false;
	s->lobby_send_pending = true;
	s->send_timer = 0.0f;
	s->start_sending = false;
	send_lobby(s);
	lan_session_set_status(s, "Back in lobby - ready up for rematch");
}

/* ------------------------------------------------------------------ */
/* Input history                                                      */
/* ------------------------------------------------------------------ */

void lan_host_next_input(struct lan_session *s, struct lan_input_cmd *out)
{
	if (!out)
		return;
	memset(out, 0, sizeof(*out));
	if (!s)
		return;
	out->seq = s->next_remote_seq;
	for (uint32_t off = 0; off < (uint32_t)HOP_LAN_INPUT_HISTORY; off++) {
		uint32_t seq = s->next_remote_seq + off;
		uint32_t slot = seq % (uint32_t)HOP_LAN_INPUT_HISTORY;

		if (!s->remote_valid[slot] || s->remote_hist[slot].seq != seq)
			continue;
		/* Skip a missing command if a newer one already arrived. */
		s->next_remote_seq = seq;
		*out = s->remote_hist[slot];
		s->remote_valid[slot] = false;
		s->remote_last = *out;
		s->input_ack = seq;
		s->next_remote_seq++;
		s->remote_last_recv = s->time;
		return;
	}
	/* No command available yet. Reuse the last held state briefly, then fall
	 * back to neutral and advance so the match keeps running if the guest
	 * stalls. Do not advance before the first real input arrives, otherwise
	 * host/client sequence windows diverge and real inputs are discarded. */
	*out = s->remote_last;
	out->seq = s->next_remote_seq;
	out->pressed = 0;
	{
		double wait = s->time - s->remote_last_recv;
		bool have_real = (s->input_ack > 0) || (s->remote_last.seq > 0);

		if (have_real && wait > (double)HOP_LAN_INPUT_FALLBACK_MS / 1000.0) {
			out->held = 0;
			s->remote_last = *out;
			s->input_ack = s->next_remote_seq;
			s->next_remote_seq++;
			s->remote_last_recv = s->time;
		}
	}
}

void lan_client_submit_input(struct lan_session *s,
			     const struct lan_input_cmd *cmd)
{
	uint8_t pkt[HOP_LAN_MAX_PACKET - 12];
	struct lan_input_cmd list[64];
	uint32_t base;
	uint32_t idx;
	int n;
	size_t len;

	if (!s || !cmd || s->role != LAN_ROLE_CLIENT ||
	    s->phase != LAN_PHASE_PLAYING)
		return;
	s->input_seq++;
	if (s->input_seq == 0)
		s->input_seq = 1;
	idx = s->input_seq % (uint32_t)HOP_LAN_INPUT_HISTORY;
	s->input_hist[idx] = *cmd;
	s->input_hist[idx].seq = s->input_seq;

	n = (int)HOP_LAN_INPUT_REDUNDANCY;
	if (n > (int)s->input_seq)
		n = (int)s->input_seq;
	if (n > 64)
		n = 64;
	if (n < 1)
		n = 1;
	base = s->input_seq - (uint32_t)n + 1u;
	for (int i = 0; i < n; i++) {
		uint32_t seq = base + (uint32_t)i;
		uint32_t hi = seq % (uint32_t)HOP_LAN_INPUT_HISTORY;

		if (s->input_hist[hi].seq == seq) {
			list[i] = s->input_hist[hi];
		} else {
			list[i] = *cmd;
			list[i].seq = seq;
			list[i].pressed = 0;
			list[i].held = 0;
		}
	}
	len = lan_input_packet_encode(pkt, sizeof(pkt), base, list, n);
	if (len > 0)
		send_peer(s, LAN_MSG_INPUT, base, pkt, len);
}

const struct lan_input_cmd *lan_client_pending_cmd(const struct lan_session *s,
						    uint32_t seq)
{
	uint32_t idx;

	if (!s || seq == 0 || seq > s->input_seq)
		return NULL;
	idx = seq % (uint32_t)HOP_LAN_INPUT_HISTORY;
	if (s->input_hist[idx].seq != seq)
		return NULL;
	return &s->input_hist[idx];
}

const struct lan_snapshot *lan_client_latest_snapshot(const struct lan_session *s)
{
	if (!s || !s->has_snapshot || s->snap_count <= 0)
		return NULL;
	return &s->snapshots[s->snap_head];
}

static float angle_lerp(float a, float b, float t)
{
	const float twopi = 6.28318530718f;
	float d = b - a;

	while (d > twopi * 0.5f)
		d -= twopi;
	while (d < -twopi * 0.5f)
		d += twopi;
	return a + d * t;
}

bool lan_client_sample_actor(const struct lan_session *s, int actor_index,
			     float interp_ticks, vec3 out_pos, float *out_facing)
{
	const struct lan_snapshot *newer = NULL;
	const struct lan_snapshot *older = NULL;
	double target;
	int count;
	float alpha = 0.0f;

	if (!s || !s->has_snapshot || s->snap_count <= 0 ||
	    actor_index < 0 || actor_index >= 2 || !out_pos)
		return false;
	count = s->snap_count;
	if (count > HOP_LAN_SNAPSHOT_RING)
		count = HOP_LAN_SNAPSHOT_RING;
	target = (double)s->snap_last_tick - (double)interp_ticks;
	for (int k = 0; k < count; k++) {
		int idx = (s->snap_head - k + HOP_LAN_SNAPSHOT_RING * 2) %
			  HOP_LAN_SNAPSHOT_RING;
		const struct lan_snapshot *snap = &s->snapshots[idx];

		if (snap->tick <= target) {
			older = snap;
			break;
		}
		newer = snap;
	}
	if (!older && !newer) {
		newer = &s->snapshots[s->snap_head];
	}
	if (!older) {
		older = newer;
	} else if (!newer) {
		newer = older;
	}
	if (newer != older && newer->tick > older->tick) {
		alpha = (float)((target - (double)older->tick) /
				((double)newer->tick - (double)older->tick));
		if (alpha < 0.0f)
			alpha = 0.0f;
		if (alpha > 1.0f)
			alpha = 1.0f;
	}
	{
		const struct lan_actor_snap *a = &older->actor[actor_index];
		const struct lan_actor_snap *b = &newer->actor[actor_index];

		for (int i = 0; i < 3; i++)
			out_pos[i] = a->body.pos[i] + (b->body.pos[i] - a->body.pos[i]) * alpha;
		if (out_facing)
			*out_facing = angle_lerp(a->facing, b->facing, alpha);
	}
	return true;
}
