#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stddef.h>

#include <sys/socket.h>

/* Small non-blocking POSIX UDP wrapper used by LAN play. No threads and no
 * blocking calls: every operation either returns immediately or reports that
 * no datagram is pending. */
struct net_addr {
	struct sockaddr_storage storage;
	socklen_t len;
};

struct net_socket {
	int fd;
	bool open;
};

bool net_socket_open(struct net_socket *s, int bind_port);
void net_socket_close(struct net_socket *s);
bool net_socket_valid(const struct net_socket *s);

int net_send(struct net_socket *s, const struct net_addr *to,
	     const void *data, size_t len);
/* Returns >0 bytes received, 0 when no datagram is pending, -1 on error. */
int net_recv(struct net_socket *s, struct net_addr *from,
	     void *buf, size_t cap);

bool net_addr_from_host(struct net_addr *out, const char *host, int port);
bool net_addr_equal(const struct net_addr *a, const struct net_addr *b);
bool net_enable_broadcast(struct net_socket *s);
bool net_addr_broadcast(struct net_addr *out, int port);
bool net_addr_to_string(const struct net_addr *a, char *out, size_t cap);

bool net_local_ipv4(char *out, size_t cap);

#endif
