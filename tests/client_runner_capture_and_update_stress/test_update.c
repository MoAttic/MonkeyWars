/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Stress of the update check: generated and truncated version text, short buffers, and the real
 * HTTP seam against a server on the loopback address that answers broken, oversized, partial or
 * nothing. */
#include "client/cl_update_check.h"
#include "test_check.h"
#include "../test_text.h"
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_stdinc.h>
#include <arpa/inet.h>
#include <limits.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static uint32_t next_random(uint32_t *state) {
    *state = *state * 1664525U + 1013904223U;
    return *state >> 8U;
}

/* A version the parser takes compares equal to itself and formats a line that fits. */
static void parse_holds(const char *text) {
    char package[64], version[64];
    if (!Update_ParseVersion(text, package, sizeof package, version, sizeof version))
        return;
    Test_Check(package[0] && version[0] && !strchr(version, '+'), "a package and a version");
    Test_Check(Update_CompareVersions(version, version) == 0, "equal to itself");
    Test_Check(Update_CompareVersions(version, "0.0.0") ==
                   -Update_CompareVersions("0.0.0", version),
               "antisymmetric");
}

static void versions(void) {
    static const char *const pieces[] = {
        "p",  " ", "\t",   "\n",  "\r",   "1",  ".",
        "0",  "-", "+",    "a",   "984",  "..", "99999999999999999999",
        "rc", "v", "\x80", "nan", "1.0.0"};
    const size_t count = sizeof pieces / sizeof pieces[0];
    uint32_t state = 419;
    for (int round = 0; round < 40000; ++round) {
        char text[256] = "p ";
        size_t used = round % 2 ? 2 : 0;
        text[used] = 0;
        const uint32_t words = next_random(&state) % 12;
        for (uint32_t w = 0; w < words; ++w) {
            const char *piece = pieces[next_random(&state) % count];
            const size_t length = strlen(piece);
            if (used + length + 1 > sizeof text)
                break;
            memcpy(text + used, piece, length + 1);
            used += length;
        }
        parse_holds(text);
    }
    char package[64], version[64], text[200];
    for (size_t length = 1; length < 70; ++length) {
        Test_Text(text, sizeof text, "p 1.2.3-%.*s", (int)length,
                       "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
        Test_Check(Update_ParseVersion(text, package, sizeof package, version, sizeof version) ==
                       (6 + length < 64),
                   "63 bytes of version at most");
        Test_Text(text, sizeof text, "%.*s 1.2.3", (int)length,
                       "ppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppppp");
        Test_Check(Update_ParseVersion(text, package, sizeof package, version, sizeof version) ==
                       (length < 64),
                   "63 bytes of package at most");
    }
    Test_Check(Update_CompareVersions("99999999999999999999.0.0", "100000000000000000000.0.0") <
                       0 &&
                   Update_CompareVersions("0001.0.0", "1.0.0") == 0,
               "numbers of any length");
}

static void notices(void) {
    char host[400];
    memset(host, 'h', sizeof host - 1);
    host[sizeof host - 1] = 0;
    static const char *const urls[] = {"", "http://", "://", "/", "http:///", "http://\x80\xff/"};
    for (size_t capacity = 1; capacity <= UPDATE_NOTICE; ++capacity) {
        char *line = malloc(capacity);
        Test_Check(line != NULL, "memory");
        Update_FormatNotice(line, capacity, host, host);
        Test_Check(strlen(line) < capacity, "cut to fit");
        for (size_t i = 0; i < sizeof urls / sizeof urls[0]; ++i) {
            Update_FormatNotice(line, capacity, "1.0.0", urls[i]);
            Test_Check(strlen(line) < capacity, "cut to fit");
        }
        Update_FormatNotice(line, capacity, "1.0.0", NULL);
        Test_Check(line[0] == 0, "no URL, no line");
        free(line);
    }
}

typedef struct {
    int listener;
    const char *answer;
    size_t length;
    bool hold; /* keeps the connection open until the client leaves */
    pthread_t thread;
    char url[64];
} Server;

static void *serve(void *context) {
    Server *server = context;
    const int client = accept(server->listener, NULL, NULL);
    Test_Check(client >= 0, "accept");
    char request[1024] = "";
    size_t have = 0;
    while (have + 1 < sizeof request && !strstr(request, "\r\n\r\n")) {
        const ssize_t got = recv(client, request + have, sizeof request - 1 - have, 0);
        if (got <= 0)
            break;
        have += (size_t)got;
        request[have] = 0;
    }
    /* The client may leave before the whole answer is sent, which is no fault of the server. */
    for (size_t sent = 0; sent < server->length;) {
        const ssize_t made =
            send(client, server->answer + sent, server->length - sent, MSG_NOSIGNAL);
        if (made <= 0)
            break;
        sent += (size_t)made;
    }
    if (server->hold)
        while (recv(client, request, sizeof request, 0) > 0) {
        }
    (void)close(client);
    return NULL;
}

static void server_start(Server *server) {
    server->listener = socket(AF_INET, SOCK_STREAM, 0);
    Test_Check(server->listener >= 0, "socket");
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof address;
    Test_Check(bind(server->listener, (struct sockaddr *)&address, size) == 0 &&
                   listen(server->listener, 1) == 0 &&
                   getsockname(server->listener, (struct sockaddr *)&address, &size) == 0,
               "listen");
    Test_Text(server->url, sizeof server->url, "http://127.0.0.1:%u/VERSION",
                   (unsigned)ntohs(address.sin_port));
    Test_Check(pthread_create(&server->thread, NULL, serve, server) == 0, "thread");
}

static void server_stop(Server *server) {
    Test_Check(pthread_join(server->thread, NULL) == 0, "join");
    (void)close(server->listener);
}

/* One fetch of one answer. body must hold capacity bytes. */
static bool fetch_answer(const char *answer, unsigned timeout_ms, char *body, size_t capacity,
                         size_t *length) {
    Server server = {.answer = answer, .length = strlen(answer), .hold = timeout_ms < 1000};
    server_start(&server);
    const bool got = Update_HttpFetch(NULL, server.url, timeout_ms, body, capacity, length);
    server_stop(&server);
    return got;
}

static void http_answers(void) {
    static const char *const refused[] = {"",
                                          "\r\n\r\n",
                                          "HTTP/1.",
                                          "HTTP/1.\r\n\r\n",
                                          "HTTP/1.1 200 OK",
                                          "HTTP/1.1 200 OK\r\n",
                                          "HTTP/1.1 200 OK\n\nbody",
                                          "HTTP/1.1 20\r\n\r\nbody",
                                          "HTTP/1.1 2000\r\n\r\nbody",
                                          "HTTP/1.1 301 Moved\r\nLocation: /\r\n\r\nbody",
                                          "HTTP/1.1 404 No\r\n\r\nbody",
                                          "HTTP/2 200\r\n\r\nbody",
                                          "ICY 200 OK\r\n\r\nbody"};
    char body[UPDATE_BODY];
    size_t length = 0;
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(!fetch_answer(refused[i], 2000, body, sizeof body, &length) && length == 0 &&
                       body[0] == 0,
                   "a broken answer");
    Test_Check(fetch_answer("HTTP/1.0 200\r\n\r\n", 2000, body, sizeof body, &length) &&
                   length == 0,
               "an empty body");

    static const size_t capacities[] = {1, 2, 37, UPDATE_BODY};
    static const char head[] = "HTTP/1.1 200 OK\r\n\r\n";
    static char big[100000];
    memset(big, 'b', sizeof big - 1);
    memcpy(big, head, sizeof head - 1);
    Test_Check(!fetch_answer(big, 2000, body, sizeof body, &length), "an answer past the receive buffer");
    big[2000] = 0;
    for (size_t i = 0; i < sizeof capacities / sizeof capacities[0]; ++i) {
        char *cut = malloc(capacities[i]);
        Test_Check(cut != NULL, "memory");
        Test_Check(fetch_answer(big, 2000, cut, capacities[i], &length) &&
                       length == capacities[i] - 1 && strlen(cut) == length,
                   "an oversized body is cut to the buffer");
        free(cut);
    }
    big[2000] = 'b';
    /* Headers that fill the whole receive buffer never reach the body. */
    memset(big + sizeof head - 5, 'h', 4000);
    Test_Check(!fetch_answer(big, 2000, body, sizeof body, &length), "endless headers");
    Test_Check(!fetch_answer("HTTP/1.1 200 OK\r\n\r\npartial", 100, body, sizeof body, &length),
               "a server that never finishes");
    Test_Check(!fetch_answer("", 100, body, sizeof body, &length), "a silent server");
}

static void http_urls(void) {
    char body[8];
    size_t length = 0;
    static const char *const bad[] = {"",
                                      "http:/",
                                      "http://",
                                      "https://127.0.0.1/",
                                      "HTTP://127.0.0.1/",
                                      "ftp://127.0.0.1/",
                                      "http:///path",
                                      "http://:80/",
                                      "http://[",
                                      "http://[]/",
                                      "http://[::1",
                                      "http://[::1]x",
                                      "http://127.0.0.1:/",
                                      "http://127.0.0.1:x/",
                                      "http://127.0.0.1:80x/",
                                      "http://127.0.0.1:12345678/",
                                      "http://127.0.0.1:-1/"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!Update_HttpFetch(NULL, bad[i], 2000, body, sizeof body, &length), "a bad URL");
    char url[600] = "http://";
    memset(url + 7, 'h', 128);
    url[135] = 0;
    Test_Check(!Update_HttpFetch(NULL, url, 2000, body, sizeof body, &length), "an overlong host");
    Test_Text(url, sizeof url, "http://127.0.0.1:1/");
    memset(url + strlen(url), 'p', UPDATE_URL);
    url[19 + UPDATE_URL] = 0;
    Test_Check(!Update_HttpFetch(NULL, url, 2000, body, sizeof body, &length), "an overlong path");
    Test_Check(!Update_HttpFetch(NULL, NULL, 2000, body, sizeof body, &length) &&
                   !Update_HttpFetch(NULL, "http://h/", 2000, NULL, sizeof body, &length) &&
                   !Update_HttpFetch(NULL, "http://h/", 2000, body, 0, &length) &&
                   !Update_HttpFetch(NULL, "http://h/", 2000, body, sizeof body, NULL),
               "missing arguments");
    Server server = {.answer = "", .length = 0};
    server_start(&server);
    Test_Check(!Update_HttpFetch(NULL, server.url, 0, body, sizeof body, &length),
               "no time at all");
    /* The server still waits for its one client. */
    Test_Check(!Update_HttpFetch(NULL, server.url, 2000, body, sizeof body, &length), "closed");
    server_stop(&server);
}

static SDL_Semaphore *finished;
static unsigned notices_seen;

static void notice(void *context, const char *line) {
    (void)context;
    Test_Check(strncmp(line, "NEWER RELEASE 9.0.0 AT 127.0.0.1:", 33) == 0, "the line");
    ++notices_seen;
}

static void done(void *context) {
    (void)context;
    SDL_SignalSemaphore(finished);
}

/* The worker over the platform HTTP, started and finished again and again. */
static void worker_churn(void) {
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != NULL && Update_Register(vars), "the cvars");
    Test_Check(SDL_unsetenv_unsafe("RECOMPLAUNCHER") == 0, "no launcher");
    Test_Check(motech_cvar_set(vars, UPDATE_ENABLE_CVAR, "1") == MOTECH_OK, "on");
    finished = SDL_CreateSemaphore(0);
    Test_Check(finished != NULL, "semaphore");
    Update_SetFinished(done, NULL);
    for (int i = 0; i < 20; ++i) {
        const char *answer = i % 2 ? "HTTP/1.1 200 OK\r\n\r\nmonkeywars 9.0.0 abc 2026\n"
                                   : "HTTP/1.1 500 No\r\n\r\nmonkeywars 9.0.0 abc 2026\n";
        Server server = {.answer = answer, .length = strlen(answer)};
        server_start(&server);
        Test_Check(motech_cvar_set(vars, UPDATE_URL_CVAR, server.url) == MOTECH_OK, "URL");
        Test_Check(Update_Start(vars, "monkeywars 1.0.0 abc 2026\n", NULL, NULL, notice, NULL),
                   "started");
        SDL_WaitSemaphore(finished);
        server_stop(&server);
    }
    Test_Check(notices_seen == 10, "a line for each newer answer");
    Update_SetFinished(NULL, NULL);
    SDL_DestroySemaphore(finished);
    motech_cvar_registry_destroy(vars);
}

int main(void) {
    versions();
    notices();
    http_answers();
    http_urls();
    worker_churn();
    return 0;
}
