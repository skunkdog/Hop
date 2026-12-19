#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include "platform/net.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

static bool sockaddr_to_net(struct net_addr *out, const struct sockaddr *sa,
			    socklen_t len)
{
	if (!out || !sa || len > sizeof(out->storage))
		return false;
	memset(out, 0, sizeof(*out));
	memcpy(&out->storage, sa, (size_t)len);
	out->len = len;
	return true;
}

bool net_socket_open(struct net_socket *s, int bind_port)
{
	struct sockaddr_in addr;
	int fd;
	int flags;

	if (!s)
		return false;
	s->fd = -1;
	s->open = false;
	fd = socket(AF_INET, SOCK_DGRAM, 0);
	if (fd < 0)
		return false;
	flags = fcntl(fd, F_GETFL, 0);
	if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
		close(fd);
		return false;
	}
	if (bind_port > 0) {
		memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addr.sin_port = htons((unsigned short)bind_port);
		addr.sin_addr.s_addr = htonl(INADDR_ANY);
		if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
			close(fd);
			return false;
		}
	}
	s->fd = fd;
	s->open = true;
	return true;
}

void net_socket_close(struct net_socket *s)
{
	if (!s)
		return;
	if (s->open && s->fd >= 0)
		close(s->fd);
	s->fd = -1;
	s->open = false;
}

bool net_socket_valid(const struct net_socket *s)
{
	return s && s->open && s->fd >= 0;
}

int net_send(struct net_socket *s, const struct net_addr *to,
	     const void *data, size_t len)
{
	ssize_t n;

	if (!net_socket_valid(s) || !to || !data || len == 0)
		return -1;
	n = sendto(s->fd, data, len, 0,
		   (const struct sockaddr *)&to->storage, to->len);
	if (n < 0) {
		if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
			return 0;
		return -1;
	}
	return (int)n;
}

int net_recv(struct net_socket *s, struct net_addr *from,
	     void *buf, size_t cap)
{
	struct sockaddr_storage sa;
	socklen_t slen = sizeof(sa);
	ssize_t n;

	if (!net_socket_valid(s) || !buf || cap == 0)
		return -1;
	n = recvfrom(s->fd, buf, cap, 0, (struct sockaddr *)&sa, &slen);
	if (n < 0) {
		if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
			return 0;
		return -1;
	}
	if (from)
		sockaddr_to_net(from, (const struct sockaddr *)&sa, slen);
	return (int)n;
}

bool net_addr_from_host(struct net_addr *out, const char *host, int port)
{
	struct addrinfo hints;
	struct addrinfo *res = NULL;
	char service[16];
	bool ok = false;

	if (!out || !host || !host[0] || port <= 0 || port > 65535)
		return false;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_DGRAM;
	snprintf(service, sizeof(service), "%d", port);
	if (getaddrinfo(host, service, &hints, &res) != 0 || !res)
		return false;
	if (res->ai_addr && res->ai_addrlen <= sizeof(out->storage)) {
		ok = sockaddr_to_net(out, res->ai_addr, (socklen_t)res->ai_addrlen);
	}
	freeaddrinfo(res);
	return ok;
}

bool net_addr_equal(const struct net_addr *a, const struct net_addr *b)
{
	const struct sockaddr_in *sa, *sb;

	if (!a || !b || a->len < sizeof(struct sockaddr_in) ||
	    b->len < sizeof(struct sockaddr_in))
		return false;
	sa = (const struct sockaddr_in *)&a->storage;
	sb = (const struct sockaddr_in *)&b->storage;
	return sa->sin_family == sb->sin_family &&
	       sa->sin_port == sb->sin_port &&
	       sa->sin_addr.s_addr == sb->sin_addr.s_addr;
}

bool net_enable_broadcast(struct net_socket *s)
{
	int yes = 1;

	if (!net_socket_valid(s))
		return false;
	return setsockopt(s->fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes)) == 0;
}

bool net_addr_broadcast(struct net_addr *out, int port)
{
	struct sockaddr_in addr;

	if (!out || port <= 0 || port > 65535)
		return false;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons((unsigned short)port);
	addr.sin_addr.s_addr = htonl(INADDR_BROADCAST);
	return sockaddr_to_net(out, (const struct sockaddr *)&addr, sizeof(addr));
}

bool net_addr_to_string(const struct net_addr *a, char *out, size_t cap)
{
	const struct sockaddr_in *sa;
	char ip[INET_ADDRSTRLEN];

	if (!out || cap == 0)
		return false;
	out[0] = '\0';
	if (!a || a->len < sizeof(struct sockaddr_in))
		return false;
	sa = (const struct sockaddr_in *)&a->storage;
	if (sa->sin_family != AF_INET)
		return false;
	if (!inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip)))
		return false;
	snprintf(out, cap, "%s", ip);
	return true;
}

bool net_local_ipv4(char *out, size_t cap)
{
	struct ifaddrs *ifs = NULL;
	bool found = false;

	if (!out || cap < 8)
		return false;
	out[0] = '\0';
	if (getifaddrs(&ifs) == 0) {
		struct ifaddrs *it;

		for (it = ifs; it; it = it->ifa_next) {
			const struct sockaddr_in *sin;
			char buf[INET_ADDRSTRLEN];

			if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET)
				continue;
			if (!(it->ifa_flags & IFF_UP))
				continue;
			sin = (const struct sockaddr_in *)it->ifa_addr;
			if (ntohl(sin->sin_addr.s_addr) == INADDR_LOOPBACK)
				continue;
			if (!inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf)))
				continue;
			snprintf(out, cap, "%s", buf);
			found = true;
			break;
		}
		if (ifs)
			freeifaddrs(ifs);
	}
	if (!found)
		snprintf(out, cap, "127.0.0.1");
	return true;
}
