/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The update check over boundary, malformed and truncated version files with a fake HTTP seam and
 * clock. No test opens a socket. */
#include "../test_text.h"
#include "client/cl_update_check.h"
#include "poisoned.h"
#include <SDL3/SDL_mutex.h>

enum { TEXT = 64 };

#define LOCAL "monkeywars 1.0.0 abc 2026\n"
#define URL "http://example.invalid:984/VERSION"

typedef struct {
    const char *body;
    size_t length; /* bytes of body served */
    Uint64 latency;
} Server;

static const struct {
    const char *body;
    UpdateResult result;
} served[] = {
    {"monkeywars 0.0.0 abc 2026\n", UPDATE_OLDER},
    {"monkeywars 1.0.0 abc 2026\n", UPDATE_SAME},
    {"monkeywars 1.0.0-rc.1+g984 abc 2026\n", UPDATE_OLDER},
    {"monkeywars 1.0.1 abc 2026\r\n", UPDATE_NEWER},
    {"monkeywars 2147483647.2147483647.2147483647 abc 2026\n", UPDATE_NEWER},
    {"monkeywars 2147483648.0.0 abc 2026\n", UPDATE_NEWER},
    {"monkeywars 18446744073709551616.0.0 abc 2026\n", UPDATE_NEWER},
};

static Uint64 now_ms;
static SDL_Semaphore *finished;
static char notice_line[UPDATE_NOTICE];

static Uint64 test_clock(void) {
    return now_ms;
}

bool Update_HttpFetch(void *context, const char *url, unsigned timeout_ms, char *body,
                      size_t capacity, size_t *length) {
    (void)context;
    (void)url;
    (void)timeout_ms;
    (void)body;
    (void)capacity;
    (void)length;
    Test_Check(false, "no test reaches the platform HTTP");
    return false;
}

static bool fetch(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                  size_t *length) {
    const Server *server = context;
    Test_Check(url != nullptr && timeout_ms == UPDATE_TIMEOUT_MS && server->length < capacity,
               "the seam");
    now_ms += server->latency;
    memcpy(body, server->body, server->length);
    *length = server->length;
    return true;
}

static void notice(void *context, const char *line) {
    (void)context;
    Test_Text(notice_line, sizeof notice_line, "%s", line);
}

static void done(void *context) {
    (void)context;
    SDL_SignalSemaphore(finished);
}

/* One check of a served answer: the result, the version it names and the menu line. */
static UpdateResult check(Digest *digest, const char *local, Server *server, unsigned char poison) {
    char newer[TEXT], line[UPDATE_NOTICE];
    memset(newer, poison, sizeof newer);
    memset(line, poison, sizeof line);
    const UpdateResult result = Update_Check(local, URL, fetch, server, newer, sizeof newer);
    Digest_Int(digest, result);
    if (result == UPDATE_NEWER) {
        Update_FormatNotice(line, sizeof line, newer, URL);
        Digest_Text(digest, newer);
        Digest_Text(digest, line);
    } else {
        Test_Check(Poison_Untouched(newer, sizeof newer, poison), "only a newer version is named");
    }
    return result;
}

static void parse(Digest *digest, const char *text, unsigned char poison) {
    char package[TEXT], version[TEXT];
    memset(package, poison, sizeof package);
    memset(version, poison, sizeof version);
    if (Update_ParseVersion(text, package, sizeof package, version, sizeof version)) {
        static const char *const bounds[] = {"0.0.0", "2147483647.2147483647.2147483647"};
        Digest_Text(digest, package);
        Digest_Text(digest, version);
        for (size_t i = 0; i < sizeof bounds / sizeof bounds[0]; ++i) {
            const int order = Update_CompareVersions(version, bounds[i]);
            const int back = Update_CompareVersions(bounds[i], version);
            Test_Check((order > 0) == (back < 0) && (order < 0) == (back > 0),
                       "precedence has one direction");
            Digest_Int(digest, (order > 0) - (order < 0));
        }
    } else {
        Test_Check(Poison_Untouched(package, sizeof package, poison) &&
                       Poison_Untouched(version, sizeof version, poison),
                   "a refused text writes nothing");
        Digest_Int(digest, -1);
    }
}

/* Every cut of the answer, from nothing to the whole file. */
static void truncations(Digest *digest, const char *body, unsigned char poison) {
    for (size_t length = 0; length <= strlen(body); ++length) {
        Server server = {.body = body, .length = length};
        char cut[UPDATE_BODY] = {0};
        memcpy(cut, body, length);
        parse(digest, cut, poison);
        (void)check(digest, LOCAL, &server, poison);
    }
}

static void malformed(Digest *digest, unsigned char poison) {
    static const char *const bad[] = {
        "",
        "monkeywars",
        "monkeywars \n1.0.1",
        "monkeywars 1.0",
        "monkeywars 1..1",
        "monkeywars v1.0.1",
        "monkeywars 1.0.1-",
        "monkeywars 1.0.1.1",
        "other 9.9.9",
        "<html>404</html>",
        "monkeywars 1111111111111111111111111111111111111111111111111111111111111111.0.0",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Server server = {.body = bad[i], .length = strlen(bad[i])};
        Test_Check(check(digest, LOCAL, &server, poison) == UPDATE_INVALID,
                   "not a version file of this package");
    }
    Server full = {.body = served[0].body, .length = strlen(served[0].body)};
    Test_Check(check(digest, "monkeywars 0.0.0", &full, poison) == UPDATE_SAME,
               "from the lowest version");
    Test_Check(check(digest, "monkeywars 2147483647.2147483647.2147483647", &full, poison) ==
                   UPDATE_OLDER,
               "from the highest version");
}

static void worker(Digest *digest, Server *server) {
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != nullptr && Update_Register(vars), "the cvars register");
    Test_Check(SDL_unsetenv_unsafe("RECOMPLAUNCHER") == 0, "no launcher");
    Test_Check(!Update_Start(vars, LOCAL, fetch, server, notice, nullptr), "off by default");
    Test_Check(motech_cvar_set(vars, UPDATE_ENABLE_CVAR, "1") == MOTECH_OK &&
                   motech_cvar_set(vars, UPDATE_URL_CVAR, URL) == MOTECH_OK,
               "on");
    finished = SDL_CreateSemaphore(0);
    Test_Check(finished != nullptr, "a semaphore");
    Update_SetFinished(done, nullptr);
    Test_Check(Update_Start(vars, LOCAL, fetch, server, notice, nullptr), "started");
    SDL_WaitSemaphore(finished);
    Digest_Text(digest, notice_line);
    Update_SetFinished(nullptr, nullptr);
    SDL_DestroySemaphore(finished);
    motech_cvar_registry_destroy(vars);
}

static void scenario(Digest *digest, const Cell *cell) {
    const size_t at = (size_t)cell->seed;
    Server server = {.body = served[at].body, .length = strlen(served[at].body)};
    Update_SetClock(test_clock);
    Test_Check(check(digest, LOCAL, &server, cell->poison) == served[at].result,
               "the served version");
    parse(digest, served[at].body, cell->poison);
    truncations(digest, served[at].body, cell->poison);
    malformed(digest, cell->poison);
    server.latency = UPDATE_TIMEOUT_MS - 1;
    Test_Check(check(digest, LOCAL, &server, cell->poison) == served[at].result,
               "just inside the cap");
    server.latency = UPDATE_TIMEOUT_MS;
    Test_Check(check(digest, LOCAL, &server, cell->poison) == UPDATE_UNREACHABLE, "at the cap");
    server.latency = 0;
    worker(digest, &server);
    Update_SetClock(nullptr);
}

static size_t served_cells(Cell cells[CELLS_MAX]) {
    const size_t count = sizeof served / sizeof served[0];
    for (size_t i = 0; i < count; ++i)
        cells[i] = (Cell){.seed = i};
    return count;
}

static const PoisonedMatrix matrices[] = {{"scenario", scenario, served_cells, true}};
const PoisonedSuite poisoned_suite = {matrices, 1};
