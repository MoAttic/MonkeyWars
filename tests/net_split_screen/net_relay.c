/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "net_proof.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { CLIENTS = 16, DATAGRAM = 2048, PERCENT = 100 };

/* One client with the socket that speaks to the host for it, so the host sees each client at its own address. */
typedef struct Client {
    struct sockaddr_in address;
    int upstream;
} Client;

static uint32_t s_state = 0x2545F491u;

static bool drops(unsigned loss_percent) {
    s_state ^= s_state << 13u;
    s_state ^= s_state >> 17u;
    s_state ^= s_state << 5u;
    return s_state % PERCENT < loss_percent;
}

static Client *client_of(Client *clients, int *count, const struct sockaddr_in *from, uint16_t host_port) {
    for (int i = 0; i < *count; i++) {
        if (clients[i].address.sin_port == from->sin_port && clients[i].address.sin_addr.s_addr == from->sin_addr.s_addr) {
            return &clients[i];
        }
    }
    if (*count == CLIENTS) {
        return NULL;
    }
    const struct sockaddr_in host = {
        .sin_family = AF_INET, .sin_port = htons(host_port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    Client *client = &clients[*count];
    client->address = *from;
    client->upstream = socket(AF_INET, SOCK_DGRAM, 0);
    if (client->upstream < 0 || connect(client->upstream, (const struct sockaddr *)&host, sizeof host) != 0) {
        return NULL;
    }
    ++*count;
    return client;
}

int Proof_Relay(int input, int listener, uint16_t host_port, unsigned loss_percent) {
    Client clients[CLIENTS] = {0};
    int count = 0;
    unsigned char datagram[DATAGRAM];
    for (;;) {
        struct pollfd waits[CLIENTS + 2] = {{.fd = input, .events = POLLIN}, {.fd = listener, .events = POLLIN}};
        for (int i = 0; i < count; i++) {
            waits[i + 2] = (struct pollfd){.fd = clients[i].upstream, .events = POLLIN};
        }
        const int watched = count;
        if (poll(waits, (nfds_t)watched + 2, -1) < 0) {
            return 1;
        }
        if (waits[0].revents != 0) {
            return 0; /* the test closed the input */
        }
        if (((unsigned)waits[1].revents & (unsigned)POLLIN) != 0u) {
            struct sockaddr_in from = {0};
            socklen_t size = sizeof from;
            const ssize_t length = recvfrom(listener, datagram, sizeof datagram, 0, (struct sockaddr *)&from, &size);
            Client *client = length > 0 ? client_of(clients, &count, &from, host_port) : NULL;
            if (client != NULL && !drops(loss_percent)) {
                (void)send(client->upstream, datagram, (size_t)length, 0);
            }
        }
        for (int i = 0; i < watched; i++) {
            if (waits[i + 2].revents == 0) {
                continue;
            }
            /* A host that closed answers with an error, which clears here. The send above may have cleared it already, so
             * this read must not wait. */
            const ssize_t length = recv(clients[i].upstream, datagram, sizeof datagram, MSG_DONTWAIT);
            if (length > 0 && !drops(loss_percent)) {
                (void)sendto(listener, datagram, (size_t)length, 0, (const struct sockaddr *)&clients[i].address,
                             sizeof clients[i].address);
            }
        }
    }
}
