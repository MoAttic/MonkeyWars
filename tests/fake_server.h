/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A fake HTTP server at the socket calls of the update check, with its own millisecond clock. The
 * link options --wrap send socket, connect, poll, getsockopt, send, recv, __recv_chk and
 * SDL_GetTicks here. A descriptor of the fake is a real one of the null device, so the client sets
 * its flags and closes it as it does a socket. One program includes this once. */
#ifndef TEST_FAKE_SERVER_H
#define TEST_FAKE_SERVER_H

#include <SDL3/SDL_stdinc.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>

#include "test_check.h"

/* The port the server listens on. Every other port refuses. */
enum { FAKE_PORT = 8137, FAKE_TAKES = 16, FAKE_GIVES = 64 };

#define FAKE_URL "http://127.0.0.1:8137/VERSION"

static struct {
    const char *answer;
    size_t length;
    bool hold; /* keeps the connection open after the answer */
    int socket;
    size_t given;
    char request[1024];
    size_t taken;
    Uint64 now_ms;
} fake_server;

/* The answer of the next connection. */
static inline void fake_serve(const char *answer, bool hold) {
    fake_server.answer = answer;
    fake_server.length = strlen(answer);
    fake_server.hold = hold;
}

/* The client has closed the descriptor of its connection. */
static inline bool fake_closed(void) {
    return fcntl(fake_server.socket, F_GETFD) < 0 && errno == EBADF;
}

int fake_socket(int domain, int type, int protocol) __asm__("__wrap_socket");
int fake_socket(int domain, int type, int protocol) {
    (void)protocol;
    Test_Check(domain == AF_INET && type == SOCK_STREAM, "a TCP socket over IPv4");
    fake_server.socket = open("/dev/null", O_RDWR);
    fake_server.given = 0;
    fake_server.taken = 0;
    memset(fake_server.request, 0, sizeof fake_server.request);
    return fake_server.socket;
}

int fake_connect(int socket_id, const struct sockaddr *address,
                 socklen_t size) __asm__("__wrap_connect");
int fake_connect(int socket_id, const struct sockaddr *address, socklen_t size) {
    struct sockaddr_in to;
    Test_Check(socket_id == fake_server.socket && size == sizeof to, "a connection of the socket");
    Test_Check(((unsigned)fcntl(socket_id, F_GETFL) & (unsigned)O_NONBLOCK) != 0u,
               "a connection that does not block");
    memcpy(&to, address, sizeof to);
    const bool served =
        to.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && to.sin_port == htons(FAKE_PORT);
    errno = served ? EINPROGRESS : ECONNREFUSED;
    return -1;
}

int real_poll(struct pollfd *fds, nfds_t count, int timeout) __asm__("__real_poll");
int fake_poll(struct pollfd *fds, nfds_t count, int timeout) __asm__("__wrap_poll");
int fake_poll(struct pollfd *fds, nfds_t count, int timeout) {
    if (count != 1 || fds[0].fd != fake_server.socket)
        return real_poll(fds, count, timeout);
    Test_Check(timeout > 0, "every wait is bounded");
    if (fds[0].events == POLLIN) {
        Test_Check(fake_server.taken >= 4 && strncmp(fake_server.request, "GET /", 5) == 0 &&
                       strcmp(fake_server.request + fake_server.taken - 4, "\r\n\r\n") == 0,
                   "the whole request is sent before the answer is awaited");
        if (fake_server.hold && fake_server.given == fake_server.length) {
            fake_server.now_ms += (Uint64)timeout;
            fds[0].revents = 0;
            return 0;
        }
    }
    fds[0].revents = fds[0].events;
    return 1;
}

int fake_getsockopt(int socket_id, int level, int name, void *value,
                    socklen_t *size) __asm__("__wrap_getsockopt");
int fake_getsockopt(int socket_id, int level, int name, void *value, socklen_t *size) {
    Test_Check(socket_id == fake_server.socket && level == SOL_SOCKET && name == SO_ERROR &&
                   *size == sizeof(int),
               "the outcome of the connection is read");
    const int none = 0;
    memcpy(value, &none, sizeof none);
    return 0;
}

ssize_t fake_send(int socket_id, const void *data, size_t size, int flags) __asm__("__wrap_send");
ssize_t fake_send(int socket_id, const void *data, size_t size, int flags) {
    Test_Check(socket_id == fake_server.socket && flags == MSG_NOSIGNAL,
               "a send to a peer that left raises no signal");
    const size_t takes = size < FAKE_TAKES ? size : FAKE_TAKES;
    Test_Check(fake_server.taken + takes < sizeof fake_server.request, "the request fits");
    memcpy(fake_server.request + fake_server.taken, data, takes);
    fake_server.taken += takes;
    return (ssize_t)takes;
}

ssize_t fake_recv(int socket_id, void *into, size_t room, int flags) __asm__("__wrap_recv");
ssize_t fake_recv(int socket_id, void *into, size_t room, int flags) {
    Test_Check(socket_id == fake_server.socket && flags == 0 && room > 0, "a read of the socket");
    size_t gives = fake_server.length - fake_server.given;
    gives = gives < FAKE_GIVES ? gives : FAKE_GIVES;
    gives = gives < room ? gives : room;
    memcpy(into, fake_server.answer + fake_server.given, gives);
    fake_server.given += gives;
    return (ssize_t)gives;
}

/* What a fortified build calls in place of the read. */
ssize_t fake_recv_checked(int socket_id, void *into, size_t room, size_t capacity,
                          int flags) __asm__("__wrap___recv_chk");
ssize_t fake_recv_checked(int socket_id, void *into, size_t room, size_t capacity, int flags) {
    Test_Check(room <= capacity, "the read fits its buffer");
    return fake_recv(socket_id, into, room, flags);
}

Uint64 fake_ticks_ms(void) __asm__("__wrap_SDL_GetTicks");
Uint64 fake_ticks_ms(void) {
    return fake_server.now_ms;
}

#endif
