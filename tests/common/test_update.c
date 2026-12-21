/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The opt in update check: version parsing and ordering, the check with the HTTP seam faked for newer, same, older and
 * unreachable, the cvars (off by default), the worker that never blocks its caller, and the platform HTTP against a
 * loopback server on Linux. */
#define _POSIX_C_SOURCE 200809L
#include "../../code/client/cl_update_check.h"
#include "../test_check.h"
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#define LOCAL "monkeywars 1.0.0-beta.1 abc1234"

/* The fake clock of Update_SetClock: only a fetch moves it, by its delay_ms. */
static Uint64 fake_now;
static Uint64 fake_clock(void) { return fake_now; }

typedef struct {
    const char *body; /* what the fake server serves */
    bool reachable;
    unsigned delay_ms;      /* how far the fake clock moves during the fetch */
    SDL_Semaphore *gate;    /* when set, the fetch waits here until the test opens it */
    int calls;
    unsigned timeout_seen;
    char url_seen[COM_VALUE];
    SDL_Semaphore *fetched;
} Fake;

static bool fake_fetch(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                       size_t *length) {
    Fake *fake = context;
    ++fake->calls;
    fake->timeout_seen = timeout_ms;
    snprintf(fake->url_seen, sizeof fake->url_seen, "%s", url);
    if (fake->gate)
        SDL_WaitSemaphore(fake->gate);
    fake_now += fake->delay_ms;
    bool ok = fake->reachable;
    if (ok) {
        snprintf(body, capacity, "%s", fake->body);
        *length = strlen(body);
    }
    if (fake->fetched)
        SDL_SignalSemaphore(fake->fetched);
    return ok;
}

static void versions(void) {
    static const struct { const char *a, *b; int order; } table[] = {
        {"1.0.0", "1.0.0", 0}, {"1.0.1", "1.0.0", 1}, {"1.0.0", "1.0.1", -1}, {"1.2.0", "1.10.0", -1},
        {"2.0.0", "1.99.99", 1}, {"1.0.0", "1.0.0-beta.1", 1}, {"1.0.0-beta.1", "1.0.0", -1},
        {"1.0.0-beta.2", "1.0.0-beta.1", 1}, {"1.0.0-beta.2", "1.0.0-beta.10", -1}, {"1.0.0-alpha", "1.0.0-beta", -1},
        {"1.0.0-beta", "1.0.0-beta.1", -1}, {"1.0.0-1", "1.0.0-alpha", -1}, {"1.0.0+one", "1.0.0+two", 0},
        {"01.0.0", "1.0.0", 0}, {"1.0.0-rc.1", "1.0.0-beta.9", 1}
    };
    for (size_t i = 0; i < sizeof table / sizeof *table; ++i)
        Test_Check(Update_CompareVersions(table[i].a, table[i].b) == table[i].order, table[i].a);
    char package[64], version[64];
    Test_Check(Update_ParseVersion("monkeywars 1.0.0-beta.1 abc1234 2026-12-01\n", package, sizeof package,
                                   version, sizeof version) &&
               !strcmp(package, "monkeywars") && !strcmp(version, "1.0.0-beta.1"),
               "the VERSION file the build writes parses");
    Test_Check(Update_ParseVersion(LOCAL, package, sizeof package, version, sizeof version) &&
               !strcmp(version, "1.0.0-beta.1"), "the version text without a date parses");
    Test_Check(Update_ParseVersion("monkeywars 1.2.3+build.5 x\n", package, sizeof package, version,
                                   sizeof version) && !strcmp(version, "1.2.3"), "build metadata is dropped");
    static const char *const bad[] = {"", "\n", "monkeywars", "monkeywars\n1.0.0 x", "monkeywars 1.0 x",
                                      "monkeywars v1.0.0 x", "monkeywars 1.0.0- x",
                                      "monkeywars 1.0.0.0 x", "<html>404</html>", "monkeywars 1.0.0_x y"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Update_ParseVersion(bad[i], package, sizeof package, version, sizeof version), bad[i]);
    Test_Check(!Update_ParseVersion("monkeywars 1.0.0 x", package, 4, version, sizeof version), "a small package buffer refuses");
}

static void checks(void) {
    char newer[64] = "";
    Fake fake = {.reachable = true};
    fake.body = "monkeywars 1.0.0 def5678 2026-12-02\n";
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_NEWER &&
               !strcmp(newer, "1.0.0") && fake.calls == 1, "newer: the release outranks the beta");
    Test_Check(!strcmp(fake.url_seen, "http://h/VERSION") && fake.timeout_seen == UPDATE_TIMEOUT_MS,
               "the seam gets the url and the 2 s cap");
    newer[0] = 0;
    fake.body = "monkeywars 1.0.0-beta.1 abc1234 2026-11-30\n";
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_SAME && !newer[0],
               "same");
    fake.body = "monkeywars 0.9.0 aaa 2026-01-01\n";
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_OLDER && !newer[0],
               "older");
    fake.reachable = false;
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_UNREACHABLE,
               "unreachable");
    fake.reachable = true;
    fake.body = "someone-else 9.0.0 x y\n";
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_INVALID,
               "another package is not an update");
    fake.body = "<html>not found</html>";
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_INVALID,
               "an answer that is not a version file");
    Test_Check(Update_Check("garbage", "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_INVALID,
               "a local version that does not parse");
    fake.body = "monkeywars 2.0.0 x y\n";
    Update_SetClock(fake_clock);
    fake.delay_ms = UPDATE_TIMEOUT_MS - 1;
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_NEWER,
               "an answer just inside the 2 s cap counts");
    fake.delay_ms = UPDATE_TIMEOUT_MS;
    Test_Check(Update_Check(LOCAL, "http://h/VERSION", fake_fetch, &fake, newer, sizeof newer) == UPDATE_UNREACHABLE,
               "an answer that comes at the 2 s cap is dropped");
    fake.delay_ms = 0;
    Update_SetClock(NULL);
    char line[UPDATE_NOTICE];
    Update_FormatNotice(line, sizeof line, "1.0.1-beta.2", "http://updates.example.org:8080/monkeywars/VERSION");
    Test_Check(!strcmp(line, "NEWER RELEASE 1.0.1-BETA.2 AT UPDATES.EXAMPLE.ORG:8080"), "the menu line is capitals only");
}

static void cvars(void) {
    Com_Cvars vars = {0};
    Test_Check(Update_Register(&vars), "register");
    const Com_Cvar *on = Com_CvarFind(&vars, UPDATE_ENABLE_CVAR), *url = Com_CvarFind(&vars, UPDATE_URL_CVAR);
    Test_Check(on && !strcmp(on->value, "0") && (on->flags & COM_CVAR_ARCHIVE), "off by default");
    Test_Check(url && !url->value[0] && (url->flags & COM_CVAR_ARCHIVE), "no url by default");
    Test_Check(!Com_CvarSet(&vars, UPDATE_ENABLE_CVAR, "2") && !Com_CvarSet(&vars, UPDATE_ENABLE_CVAR, "yes") &&
               Com_CvarSet(&vars, UPDATE_ENABLE_CVAR, "1") && Com_CvarSet(&vars, UPDATE_ENABLE_CVAR, "0"),
               "only 0 and 1 switch it");
    Test_Check(!Com_CvarSet(&vars, UPDATE_URL_CVAR, "http://a b/") && !Com_CvarSet(&vars, UPDATE_URL_CVAR, "http://a;b/") &&
               Com_CvarSet(&vars, UPDATE_URL_CVAR, "http://h/VERSION"), "the url takes no spaces or separators");
    Com_CvarSet(&vars, UPDATE_URL_CVAR, "");
}

static int notices;
static char notice_line[UPDATE_NOTICE];
static SDL_Semaphore *finished;
static void on_notice(void *context, const char *line) {
    (void)context;
    ++notices;
    snprintf(notice_line, sizeof notice_line, "%s", line);
}
static void on_finished(void *context) { SDL_SignalSemaphore(context); }

/* Runs one start with the cvars as given. A gated fetch opens only once Update_Start returned. Then it waits for the
 * worker's end, which comes after any notice. */
static bool started(const char *enabled, const char *url, Fake *fake) {
    Com_Cvars vars = {0};
    Test_Check(Update_Register(&vars), "register for a start");
    if (enabled)
        Test_Check(Com_CvarSet(&vars, UPDATE_ENABLE_CVAR, enabled), "set the switch");
    if (url)
        Test_Check(Com_CvarSet(&vars, UPDATE_URL_CVAR, url), "set the url");
    notices = 0;
    notice_line[0] = 0;
    const Uint64 begin = SDL_GetTicks();
    const bool ran = Update_Start(&vars, LOCAL, fake_fetch, fake, on_notice, NULL);
    Test_Check(SDL_GetTicks() - begin < 200, "start returns at once, whatever the fetch does");
    if (fake->gate)
        SDL_SignalSemaphore(fake->gate);
    if (ran) {
        Test_Check(SDL_WaitSemaphoreTimeout(fake->fetched, 5000), "the worker ran the fetch");
        Test_Check(SDL_WaitSemaphoreTimeout(finished, 5000), "the worker ended");
    } else if (fake->gate) {
        SDL_WaitSemaphore(fake->gate); /* nothing ran: close the gate again */
    }
    return ran;
}

static void start(void) {
    Fake fake = {.reachable = true, .body = "monkeywars 1.0.0 d e\n", .fetched = SDL_CreateSemaphore(0)};
    finished = SDL_CreateSemaphore(0);
    Test_Check(fake.fetched && finished, "semaphores");
    Update_SetFinished(on_finished, finished);
    Test_Check(!started(NULL, "http://h/VERSION", &fake) && fake.calls == 0 && !notices,
               "default: off, nothing fetched, nothing shown");
    Test_Check(!started("0", "http://h/VERSION", &fake) && fake.calls == 0, "explicitly off: nothing fetched");
    Test_Check(!started("1", NULL, &fake) && fake.calls == 0, "on without a url: nothing fetched");
    fake.gate = SDL_CreateSemaphore(0); /* a server that has not answered never holds the caller */
    Test_Check(fake.gate != NULL, "gate");
    Test_Check(started("1", "http://h/VERSION", &fake) && fake.calls == 1 && notices == 1 &&
               !strcmp(notice_line, "NEWER RELEASE 1.0.0 AT H"), "on with a newer version: the menu line is sent once");
    SDL_DestroySemaphore(fake.gate);
    fake.gate = NULL;
    fake.body = "monkeywars 1.0.0-beta.1 x y\n";
    Test_Check(started("1", "http://h/VERSION", &fake) && fake.calls == 2 && !notices, "same: no line");
    fake.body = "monkeywars 0.1.0 x y\n";
    Test_Check(started("1", "http://h/VERSION", &fake) && fake.calls == 3 && !notices, "older: no line");
    fake.reachable = false;
    Test_Check(started("1", "http://h/VERSION", &fake) && fake.calls == 4 && !notices, "unreachable: no line");
    {
        const char *prev = getenv("RECOMPLAUNCHER");
        char saved[64] = "";
        if (prev)
            snprintf(saved, sizeof saved, "%s", prev);
        fake.reachable = true;
        fake.body = "monkeywars 2.0.0 d e\n";
#ifdef _WIN32
        _putenv_s("RECOMPLAUNCHER", "1");
#else
        setenv("RECOMPLAUNCHER", "1", 1);
#endif
        Test_Check(!started("1", "http://h/VERSION", &fake) && fake.calls == 4 && !notices,
                   "RECOMPLAUNCHER=1 suppresses update checks completely");
#ifdef _WIN32
        _putenv_s("RECOMPLAUNCHER", "0");
#else
        setenv("RECOMPLAUNCHER", "0", 1);
#endif
        Test_Check(started("1", "http://h/VERSION", &fake) && fake.calls == 5 && notices == 1,
                   "RECOMPLAUNCHER=0 allows opt-in update checks");
#ifdef _WIN32
        _putenv_s("RECOMPLAUNCHER", prev ? saved : "");
#else
        if (prev)
            setenv("RECOMPLAUNCHER", saved, 1);
        else
            unsetenv("RECOMPLAUNCHER");
#endif
    }
    Update_SetFinished(NULL, NULL);
    SDL_DestroySemaphore(fake.fetched);
    SDL_DestroySemaphore(finished);
}

#ifndef _WIN32
typedef struct {
    int listener;
    const char *reply; /* NULL: accept and say nothing until the client leaves */
    char request[512];
} Server;

static int SDLCALL serve(void *data) {
    Server *server = data;
    const int client = accept(server->listener, NULL, NULL);
    if (client < 0)
        return 1;
    const ssize_t got = recv(client, server->request, sizeof server->request - 1, 0);
    if (got > 0)
        server->request[got] = 0;
    if (server->reply) {
        (void)!send(client, server->reply, strlen(server->reply), 0);
    } else {
        char sink[16];
        while (recv(client, sink, sizeof sink, 0) > 0) {
        }
    }
    close(client);
    return 0;
}

static int listen_local(unsigned short *port) {
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in at = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof at;
    if (fd < 0 || bind(fd, (struct sockaddr *)&at, sizeof at) || listen(fd, 1) ||
        getsockname(fd, (struct sockaddr *)&at, &size))
        return -1;
    *port = ntohs(at.sin_port);
    return fd;
}

static bool fetch_from(const char *reply, unsigned timeout_ms, char *body, size_t capacity, Uint64 *took, Server *out) {
    Server server = {.reply = reply};
    unsigned short port = 0;
    server.listener = listen_local(&port);
    Test_Check(server.listener >= 0, "loopback listener");
    SDL_Thread *thread = SDL_CreateThread(serve, "update-test-server", &server);
    Test_Check(thread != NULL, "server thread");
    char url[64];
    snprintf(url, sizeof url, "http://127.0.0.1:%u/ragewars/VERSION", port);
    size_t length = 0;
    const Uint64 begin = SDL_GetTicks();
    const bool ok = Update_HttpFetch(NULL, url, timeout_ms, body, capacity, &length);
    *took = SDL_GetTicks() - begin;
    int status = 0;
    SDL_WaitThread(thread, &status);
    close(server.listener);
    if (out)
        *out = server;
    Test_Check(!ok || length == strlen(body), "the length matches the body");
    return ok;
}

static void http(void) {
    char body[UPDATE_BODY];
    Uint64 took;
    Server seen;
    Test_Check(fetch_from("HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nmonkeywars 1.0.1 abc 2026-12-02\n",
                          UPDATE_TIMEOUT_MS, body, sizeof body, &took, &seen) &&
               !strcmp(body, "monkeywars 1.0.1 abc 2026-12-02\n"), "a 200 answer gives its body");
    static const char first[] = "GET /ragewars/VERSION HTTP/1.0\r\nHost: 127.0.0.1\r\n";
    Test_Check(!strncmp(seen.request, first, sizeof first - 1), "one GET with the host, nothing else sent");
    Test_Check(!strstr(seen.request, "Cookie") && !strstr(seen.request, "Authorization"), "no credentials or cookies");
    Test_Check(fetch_from("HTTP/1.1 200 OK\r\n\r\nmonkeywars 1.0.1 abc 2026-12-02\n", UPDATE_TIMEOUT_MS, body, 16, &took,
                          NULL) && !strcmp(body, "monkeywars 1.0."), "a small buffer keeps the start of the body");
    Test_Check(!fetch_from("HTTP/1.0 404 Not Found\r\n\r\nnope", UPDATE_TIMEOUT_MS, body, sizeof body, &took, NULL),
               "a 404 is no version");
    Test_Check(!fetch_from("HTTP/1.1 302 Found\r\nLocation: http://elsewhere/\r\n\r\n", UPDATE_TIMEOUT_MS, body, sizeof body,
                           &took, NULL), "a redirect is not followed");
    Test_Check(!fetch_from("garbage", UPDATE_TIMEOUT_MS, body, sizeof body, &took, NULL), "a non HTTP answer");
    Test_Check(!fetch_from(NULL, 40, body, sizeof body, &took, NULL) && took >= 30 && took < 1500,
               "a server that never answers is cut at the timeout");
    unsigned short port = 0;
    const int closed = listen_local(&port);
    Test_Check(closed >= 0, "a port to close");
    close(closed);
    char url[64];
    size_t length = 0;
    snprintf(url, sizeof url, "http://127.0.0.1:%u/VERSION", port);
    const Uint64 begin = SDL_GetTicks();
    Test_Check(!Update_HttpFetch(NULL, url, UPDATE_TIMEOUT_MS, body, sizeof body, &length) &&
               SDL_GetTicks() - begin < UPDATE_TIMEOUT_MS, "a closed port fails fast");
    Test_Check(!Update_HttpFetch(NULL, "https://127.0.0.1/VERSION", UPDATE_TIMEOUT_MS, body, sizeof body, &length) &&
               !Update_HttpFetch(NULL, "ftp://127.0.0.1/VERSION", UPDATE_TIMEOUT_MS, body, sizeof body, &length) &&
               !Update_HttpFetch(NULL, "http:///VERSION", UPDATE_TIMEOUT_MS, body, sizeof body, &length) &&
               !Update_HttpFetch(NULL, "http://127.0.0.1:x/VERSION", UPDATE_TIMEOUT_MS, body, sizeof body, &length),
               "only plain http urls are taken");
}
#endif

int main(void) {
    versions();
    checks();
    cvars();
    start();
#ifndef _WIN32
    http();
#endif
    return 0;
}
