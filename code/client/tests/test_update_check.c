/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The opt in update check with a fake HTTP seam and a fake clock: version parsing and precedence, the time cap, broken
 * answers, the menu line, and the worker start. No test opens a socket. */
#include "client/cl_update_check.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include <SDL3/SDL_mutex.h>
#include <string.h>

#define LOCAL "monkeywars 1.0.0 abc 2026\n"
#define URL "http://example.invalid/VERSION"

typedef struct {
    const char *body;
    size_t claimed; /* the length reported instead of the body's, when not 0 */
    Uint64 latency;
    bool fail;
    unsigned calls;
} Server;

static Uint64 now_ms;
static SDL_Semaphore *finished;
static char notice_line[UPDATE_NOTICE];

static Uint64 test_clock(void) { return now_ms; }

/* The platform seam Update_Start falls back to. A test that reached it would be a test of the network. */
bool Update_HttpFetch(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                      size_t *length) {
    (void)context;
    (void)url;
    (void)timeout_ms;
    (void)body;
    (void)capacity;
    (void)length;
    Test_Check(false, "no test reaches the platform HTTP");
    return false;
}

static bool fetch(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity, size_t *length) {
    Server *server = context;
    ++server->calls;
    Test_Check(url != nullptr && timeout_ms == UPDATE_TIMEOUT_MS && capacity == UPDATE_BODY, "the seam's contract");
    now_ms += server->latency;
    if (server->fail)
        return false;
    const int made = snprintf(body, capacity, "%s", server->body);
    *length = server->claimed ? server->claimed : (size_t)made;
    return true;
}

static void notice(void *context, const char *line) {
    (void)context;
    Com_Text(notice_line, sizeof notice_line, "%s", line);
}

static void done(void *context) {
    (void)context;
    SDL_SignalSemaphore(finished);
}

static void versions(void) {
    char package[32], version[32];
    Test_Check(Update_ParseVersion("monkeywars 1.2.3-rc.1+g123 abc 2026\n", package, sizeof package, version,
                                   sizeof version) &&
                   strcmp(package, "monkeywars") == 0 && strcmp(version, "1.2.3-rc.1") == 0,
               "a version line, build metadata dropped");
    static const char *const bad[] = {"", "monkeywars", "monkeywars \n1.2.3", "p 1.2", "p 1..3", "p 1.2.3x",
                                      "p 1.2.3-", "p v1.2.3",  "p 1.2.3-.", "p 1.2.3-a.", "p 1.2.3-a..b",
                                      "p 1.2.3+", "p 1.2.3+.", "p 1.2.3+a..b", "p 1.2.3-rc+"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!Update_ParseVersion(bad[i], package, sizeof package, version, sizeof version), "not a version");
    Test_Check(!Update_ParseVersion(nullptr, package, sizeof package, version, sizeof version) &&
                   !Update_ParseVersion("p 1.2.3", nullptr, 0, version, sizeof version) &&
                   !Update_ParseVersion("p 1.2.3", package, sizeof package, nullptr, 0),
               "missing arguments");
    Test_Check(!Update_ParseVersion("p 1.2.3", package, 1, version, sizeof version) &&
                   !Update_ParseVersion("p 1.2.3", package, sizeof package, version, 5),
               "a short buffer refuses, not cuts");

    static const char *const order[] = {"0.9.999999999999999999999", "1.0.0-1",     "1.0.0-2",  "1.0.0-10",
                                        "1.0.0-alpha",               "1.0.0-alpha.1", "1.0.0-beta", "1.0.0",
                                        "1.0.1",                     "1.37.0",      "1.984.0",  "20000.0.0"};
    const size_t count = sizeof order / sizeof order[0];
    for (size_t a = 0; a < count; ++a)
        for (size_t b = 0; b < count; ++b) {
            const int result = Update_CompareVersions(order[a], order[b]);
            Test_Check(a < b ? result < 0 : a > b ? result > 0 : result == 0, "semver precedence");
        }
}

static void answers(void) {
    char newer[64] = "";
    Server server = {.body = "monkeywars 1.0.1 def 2026\n"};
    Update_SetClock(test_clock);
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, newer, sizeof newer) == UPDATE_NEWER &&
                   strcmp(newer, "1.0.1") == 0,
               "newer");
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_NEWER, "no destination asked");
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, newer, 5) == UPDATE_INVALID,
               "a destination too small is refused");
    server.body = "monkeywars 1.0.0 def 2026\n";
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_SAME, "same");
    server.body = "monkeywars 0.9.9 def 2026\n";
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_OLDER, "older");
    server.body = "other 9.9.9 def 2026\n";
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_INVALID, "another package");
    server.body = "monkeywars 1.0.1 def 2026\n";
    server.claimed = UPDATE_BODY;
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_INVALID, "a length past the buffer");
    server.claimed = 0;
    server.latency = UPDATE_TIMEOUT_MS - 1;
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_NEWER, "just inside the cap");
    server.latency = UPDATE_TIMEOUT_MS;
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_UNREACHABLE, "at the cap");
    server.latency = 0;
    server.fail = true;
    Test_Check(Update_Check(LOCAL, URL, fetch, &server, nullptr, 0) == UPDATE_UNREACHABLE, "no answer");
    const unsigned calls = server.calls;
    Test_Check(Update_Check(nullptr, URL, fetch, &server, nullptr, 0) == UPDATE_INVALID &&
                   Update_Check(LOCAL, nullptr, fetch, &server, nullptr, 0) == UPDATE_INVALID &&
                   Update_Check(LOCAL, URL, nullptr, &server, nullptr, 0) == UPDATE_INVALID &&
                   Update_Check("garbage", URL, fetch, &server, nullptr, 0) == UPDATE_INVALID && server.calls == calls,
               "bad input never fetches");
    Update_SetClock(nullptr);
}

static void menu_line(void) {
    char line[UPDATE_NOTICE];
    Update_FormatNotice(line, sizeof line, "1.0.1-rc_1", "http://Host.example:80/VERSION");
    Test_Check(strcmp(line, "NEWER RELEASE 1.0.1-RC?1 AT HOST.EXAMPLE:80") == 0, "capitals of the menu font");
    Update_FormatNotice(line, 6, "1.0.1", "http://h/");
    Test_Check(strcmp(line, "NEWER") == 0, "cut to the capacity");
    Update_FormatNotice(line, sizeof line, nullptr, "http://h/");
    Test_Check(line[0] == '\0', "no version, no line");
    Update_FormatNotice(nullptr, 0, "1.0.1", "http://h/");
}

static void start(void) {
    Server server = {.body = "monkeywars 1.0.1 def 2026\n"};
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != nullptr && Update_Register(vars), "the cvars register");
    Test_Check(motech_cvar_set(vars, UPDATE_ENABLE_CVAR, "2") != MOTECH_OK &&
                   motech_cvar_set(vars, UPDATE_URL_CVAR, "http://a b") != MOTECH_OK,
               "a toggle and a URL without spaces");
    Test_Check(SDL_unsetenv_unsafe("RECOMPLAUNCHER") == 0, "no launcher");
    Test_Check(!Update_Start(vars, LOCAL, fetch, &server, notice, nullptr), "off by default");
    Test_Check(motech_cvar_set(vars, UPDATE_ENABLE_CVAR, "1") == MOTECH_OK, "on");
    Test_Check(!Update_Start(vars, LOCAL, fetch, &server, notice, nullptr), "no URL");
    Test_Check(motech_cvar_set(vars, UPDATE_URL_CVAR, "http://h/VERSION") == MOTECH_OK, "a URL");
    Test_Check(!Update_Start(vars, nullptr, fetch, &server, notice, nullptr) &&
                   !Update_Start(nullptr, LOCAL, fetch, &server, notice, nullptr),
               "missing arguments");
    char longer[256];
    memset(longer, 'x', sizeof longer - 1);
    longer[sizeof longer - 1] = '\0';
    Test_Check(!Update_Start(vars, longer, fetch, &server, notice, nullptr), "a version text too long to keep");
    Test_Check(SDL_setenv_unsafe("RECOMPLAUNCHER", "1", 1) == 0 &&
                   !Update_Start(vars, LOCAL, fetch, &server, notice, nullptr),
               "a launcher owns updates");
    Test_Check(SDL_setenv_unsafe("RECOMPLAUNCHER", "0", 1) == 0 && server.calls == 0, "nothing was fetched");

    finished = SDL_CreateSemaphore(0);
    Test_Check(finished != nullptr, "a semaphore");
    Update_SetFinished(done, nullptr);
    Test_Check(Update_Start(vars, LOCAL, fetch, &server, notice, nullptr), "started");
    SDL_WaitSemaphore(finished);
    Test_Check(server.calls == 1 && strcmp(notice_line, "NEWER RELEASE 1.0.1 AT H") == 0, "one fetch, one line");
    Update_SetFinished(nullptr, nullptr);
    SDL_DestroySemaphore(finished);
    motech_cvar_registry_destroy(vars);
}

int main(void) {
    versions();
    answers();
    menu_line();
    start();
    return 0;
}
