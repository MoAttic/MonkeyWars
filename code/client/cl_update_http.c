/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The update check's HTTP: one GET of a small file over a plain socket, the platform's own networking (BSD sockets, or
 * Winsock on Windows). No third party library. Plain http:// only: there is no TLS here, no redirect and no cookie, and
 * every wait is bounded by one deadline for the whole fetch. Resolving a name can block past the deadline in the C
 * library, so this runs on the update worker thread only and the answer is dropped when it comes late. */
#define _POSIX_C_SOURCE 200809L
#include "cl_update_check.h"
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Socket;
#define SOCKET_NONE INVALID_SOCKET
#define socket_close closesocket
#define socket_poll WSAPoll
#define socket_pending() (WSAGetLastError() == WSAEWOULDBLOCK || WSAGetLastError() == WSAEINPROGRESS)
#else
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
typedef int Socket;
#define SOCKET_NONE (-1)
#define socket_close close
#define socket_poll poll
#define socket_pending() (errno == EINPROGRESS || errno == EINTR || errno == EAGAIN)
#endif

/* A peer that closed must fail the send, not raise SIGPIPE and end the game. */
#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL
#else
#define SEND_FLAGS 0
#endif

enum { REQUEST = 512, RAW = 2048 };

static int remaining(Uint64 start, unsigned timeout_ms) {
    const Uint64 spent = SDL_GetTicks() - start;
    return spent >= timeout_ms ? 0 : (int)(timeout_ms - spent);
}

static bool wait_for(Socket socket_id, short events, Uint64 start, unsigned timeout_ms) {
    struct pollfd entry = {.fd = socket_id, .events = events};
    const int left = remaining(start, timeout_ms);
    if (left <= 0)
        return false;
    return socket_poll(&entry, 1, left) > 0 &&
           ((unsigned)entry.revents & ((unsigned)events | (unsigned)POLLHUP)) != 0U;
}

static bool set_nonblocking(Socket socket_id) {
#ifdef _WIN32
    u_long on = 1;
    return ioctlsocket(socket_id, FIONBIO, &on) == 0;
#else
    const int flags = fcntl(socket_id, F_GETFL, 0);
    return flags >= 0 && fcntl(socket_id, F_SETFL, (int)((unsigned)flags | (unsigned)O_NONBLOCK)) == 0;
#endif
}

static Socket connect_to(const char *host, const char *port, Uint64 start, unsigned timeout_ms) {
    struct addrinfo hints, *list = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port, &hints, &list) != 0)
        return SOCKET_NONE;
    Socket found = SOCKET_NONE;
    for (const struct addrinfo *at = list; at && found == SOCKET_NONE && remaining(start, timeout_ms); at = at->ai_next) {
        Socket candidate = socket(at->ai_family, at->ai_socktype, at->ai_protocol);
        if (candidate == SOCKET_NONE)
            continue;
#ifdef SO_NOSIGPIPE
        const int quiet = 1;
        if (setsockopt(candidate, SOL_SOCKET, SO_NOSIGPIPE, &quiet, sizeof quiet) != 0) {
            socket_close(candidate);
            continue;
        }
#endif
        bool connected = false;
        if (set_nonblocking(candidate)) {
            if (connect(candidate, at->ai_addr, (socklen_t)at->ai_addrlen) == 0) {
                connected = true;
            } else if (socket_pending() && wait_for(candidate, POLLOUT, start, timeout_ms)) {
                int error = 1;
                socklen_t size = sizeof error;
                connected = getsockopt(candidate, SOL_SOCKET, SO_ERROR, (char *)&error, &size) == 0 && error == 0;
            }
        }
        if (connected)
            found = candidate;
        else
            socket_close(candidate);
    }
    freeaddrinfo(list);
    return found;
}

/* http://host[:port]/path into its parts. Only plain http. */
static bool split_url(const char *url, char *host, size_t host_capacity, char *port, size_t port_capacity, char *path,
                      size_t path_capacity) {
    if (strncmp(url, "http://", 7) != 0)
        return false;
    const char *at = url + 7;
    size_t length = 0;
    if (snprintf(port, port_capacity, "80") >= (int)port_capacity)
        return false;
    if (*at == '[') { /* a bracketed IPv6 address */
        const char *bracket = strchr(at, ']');
        if (!bracket)
            return false;
        length = (size_t)(bracket - at - 1);
        if (length == 0 || length >= host_capacity)
            return false;
        memcpy(host, at + 1, length);
        at = bracket + 1;
    } else {
        while (at[length] && at[length] != '/' && at[length] != ':')
            ++length;
        if (length == 0 || length >= host_capacity)
            return false;
        memcpy(host, at, length);
        at += length;
    }
    host[length] = 0;
    if (*at == ':') {
        const char *end = ++at;
        while (*end >= '0' && *end <= '9')
            ++end;
        if (end == at || (size_t)(end - at) >= port_capacity)
            return false;
        memcpy(port, at, (size_t)(end - at));
        port[end - at] = 0;
        at = end;
    }
    if (*at && *at != '/')
        return false;
    return snprintf(path, path_capacity, "%s", *at ? at : "/") < (int)path_capacity;
}

static bool send_all(Socket socket_id, const char *data, size_t length, Uint64 start, unsigned timeout_ms) {
    while (length) {
        if (!wait_for(socket_id, POLLOUT, start, timeout_ms))
            return false;
#ifdef _WIN32
        const int sent = send(socket_id, data, (int)length, SEND_FLAGS);
#else
        const ssize_t sent = send(socket_id, data, length, SEND_FLAGS);
#endif
        if (sent <= 0) {
            if (sent < 0 && socket_pending())
                continue;
            return false;
        }
        data += sent;
        length -= (size_t)sent;
    }
    return true;
}

bool Update_HttpFetch(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                      size_t *length) {
    (void)context;
    char host[128], port[8], path[UPDATE_URL];
    if (!url || !body || !capacity || !length || !split_url(url, host, sizeof host, port, sizeof port, path, sizeof path))
        return false;
    *length = 0;
    body[0] = 0;
    const Uint64 start = SDL_GetTicks();
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        return false;
#endif
    bool ok = false;
    Socket socket_id = connect_to(host, port, start, timeout_ms);
    if (socket_id != SOCKET_NONE) {
        char request[REQUEST];
        const int made = snprintf(request, sizeof request,
                                  "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: MonkeyWars\r\nAccept: text/plain\r\n"
                                  "Connection: close\r\n\r\n", path, host);
        char raw[RAW] = {0}; /* the last byte is never received into, so the text stays NUL ended */
        size_t have = 0;
        /* Only a close by the server ends the answer: a cut off or oversize one is not a complete answer. */
        bool complete = false;
        if (made > 0 && (size_t)made < sizeof request && send_all(socket_id, request, (size_t)made, start, timeout_ms)) {
            while (have + 1 < sizeof raw && wait_for(socket_id, POLLIN, start, timeout_ms)) {
                const size_t room = sizeof raw - 1 - have;
                const int got = (int)recv(socket_id, raw + have, (int)room, 0);
                if (got == 0) {
                    complete = true;
                    break;
                }
                if (got < 0) {
                    if (socket_pending())
                        continue;
                    break;
                }
                if ((size_t)got > room)
                    break;
                have += (size_t)got;
            }
            const char *split = strstr(raw, "\r\n\r\n");
            if (complete && split &&!strncmp(raw, "HTTP/1.", 7) && raw[8] == ' ' && !strncmp(raw + 9, "200", 3) &&
                (raw[12] == ' ' || raw[12] == '\r') && remaining(start, timeout_ms)) {
                split += 4;
                const size_t size = (size_t)(raw + have - split);
                const size_t kept = size < capacity - 1 ? size : capacity - 1;
                memcpy(body, split, kept);
                body[kept] = 0;
                *length = kept;
                ok = true;
            }
        }
        socket_close(socket_id);
    }
#ifdef _WIN32
    WSACleanup();
#endif
    return ok;
}
