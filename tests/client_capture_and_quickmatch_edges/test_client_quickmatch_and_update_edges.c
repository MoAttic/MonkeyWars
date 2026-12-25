/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile Quickmatch settings, hostile version strings, and the platform HTTP fetch against a
 * loopback server that answers with canned bytes. Nothing leaves the machine. */
#include "client/cl_quick_match.h"
#include "client/cl_update_check.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <SDL3/SDL_thread.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

static int arenas;
static int arena_count(int kind) {
    (void)kind;
    return arenas;
}

static long long now_ms;
static long long clock_now(void) {
    return now_ms;
}

static void skills_and_arenas(void) {
    static const char *const bad[] = {
        "",    "5",      "-1", "+1", " 1", "1 ",         "1.0",
        "one", "1;quit", "\n", "4x", "10", "2147483648", "99999999999999999999999"};
    QuickMatchChoices choices = {.skill = 3};
    for (size_t i = 0; i < COUNT(bad); ++i)
        Test_Check(!QuickMatch_FromText(&choices, bad[i]) && choices.skill == 3, "not a skill");
    Test_Check(!QuickMatch_FromText(&choices, nullptr) && !QuickMatch_FromText(nullptr, "1"),
               "missing arguments");
    Test_Check(QuickMatch_FromText(&choices, "0000000000000000000000004") && choices.skill == 4,
               "leading zeros");

    MoTechRng random = {.state = 1};
    CL_QuickMatchSetup setup = {.kind = -7, .arena = -7, .skill = -7, .rule = "untouched"};
    int last = 7;
    static const int skills[] = {INT_MIN, -1, 5, INT_MAX};
    arenas = 3;
    for (size_t i = 0; i < COUNT(skills); ++i) {
        const QuickMatchChoices hostile = {.skill = skills[i]};
        Test_Check(!QuickMatch_Roll(&random, &last, &hostile, arena_count, &setup),
                   "a skill outside the ranks");
    }
    static const int empty[] = {INT_MIN, -1, 0};
    for (size_t i = 0; i < COUNT(empty); ++i) {
        arenas = empty[i];
        Test_Check(!QuickMatch_Roll(&random, &last, &choices, arena_count, &setup),
                   "no arena to draw");
    }
    Test_Check(last == 7 && setup.kind == -7 && setup.arena == -7 && setup.skill == -7 &&
                   setup.bots == 0 && strcmp(setup.rule, "untouched") == 0,
               "a refusal touches nothing");

    static const int counts[] = {1, 2, INT_MAX};
    static const int previous[] = {INT_MIN, -1, 0, 1, 2, INT_MAX};
    for (size_t c = 0; c < COUNT(counts); ++c)
        for (size_t p = 0; p < COUNT(previous); ++p) {
            arenas = counts[c];
            last = previous[p];
            Test_Check(QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "a draw");
            Test_Check(setup.arena >= 1 && setup.arena <= arenas && last == setup.arena,
                       "an arena of the list");
            Test_Check(arenas == 1 || setup.arena != previous[p], "not the arena before");
            Test_Check(setup.bots == QUICK_MATCH_BOTS && setup.skill == 4 && setup.minutes >= 0 &&
                           setup.frag_limit >= 0 && setup.tag_limit >= 0 &&
                           setup.minutes + setup.frag_limit + setup.tag_limit > 0,
                       "settings in range with one limit");
            for (int i = 0; i < CL_QUICK_WEAPON_BYTES; ++i)
                Test_Check(setup.weapons[i] == 1, "every weapon on");
            for (int i = 0; i < CL_QUICK_COMBATANTS; ++i)
                for (int k = 0; k < i; ++k)
                    Test_Check(setup.characters[i] != setup.characters[k], "no character twice");
        }
}

static void intro_lines(void) {
    CL_QuickMatchSetup setup = {
        .kind = QUICK_MATCH_KIND_INDIVIDUAL, .frag_limit = INT_MAX, .minutes = INT_MAX};
    char mode[64], desc[64], limit[64];
    Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit,
                                           sizeof limit) &&
                   strcmp(limit, "2147483647 FRAGS OR 2147483647 MIN") == 0,
               "the largest limits");
    setup.frag_limit = setup.tag_limit = setup.minutes = INT_MIN;
    Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit,
                                           sizeof limit) &&
                   strcmp(limit, "NO LIMIT") == 0,
               "negative limits are no limit");
    static const int kinds[] = {INT_MIN, -1, 4, INT_MAX};
    for (size_t i = 0; i < COUNT(kinds); ++i) {
        setup.kind = kinds[i];
        Test_Check(!QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit,
                                                sizeof limit),
                   "an unknown kind");
    }
    setup.kind = QUICK_MATCH_KIND_CTF;
    Test_Check(
        !QuickMatch_FormatIntroLines(&setup, mode, 2, desc, sizeof desc, limit, sizeof limit) &&
            strlen(mode) == 1,
        "a cut line is not whole");
    Test_Check(
        !QuickMatch_FormatIntroLines(&setup, mode, 1, desc, sizeof desc, limit, sizeof limit) &&
            !QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, 0, limit, sizeof limit) &&
            !QuickMatch_FormatIntroLines(nullptr, mode, sizeof mode, desc, sizeof desc, limit,
                                         sizeof limit),
        "no room or no setup");
    static const int capacities[] = {INT_MIN, -1, 0, 1, 2};
    for (size_t i = 0; i < COUNT(capacities); ++i)
        Test_Check(!CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, capacities[i]),
                   "no room for the overlay");
}

static void seats_and_countdown(void) {
    CL_QuickMatchSetup setup;
    int humans = -7;
    arenas = 4;
    CL_QuickMatch_ClearIntroOverlay();
    Test_Check(!CL_QuickMatch_Shuffle(&setup, arena_count, &humans) && humans == -7,
               "no match to shuffle");
    Test_Check(CL_QuickMatch_Roll(&setup, arena_count), "a match");
    static const int hostile[] = {INT_MIN, -1, 0, 5, INT_MAX};
    CL_QuickMatch_NoteHumans(4);
    for (size_t i = 0; i < COUNT(hostile); ++i) {
        CL_QuickMatch_NoteHumans(hostile[i]);
        Test_Check(CL_QuickMatch_Shuffle(&setup, arena_count, &humans) && humans == 4 &&
                       setup.bots == 0,
                   "a hostile human count is ignored");
    }
    CL_QuickMatch_NoteHumans(1);
    Test_Check(!CL_QuickMatch_Shuffle(&setup, nullptr, &humans) &&
                   !CL_QuickMatch_Shuffle(nullptr, arena_count, &humans) &&
                   !CL_QuickMatch_Shuffle(&setup, arena_count, nullptr),
               "missing arguments");
    arenas = -1;
    Test_Check(!CL_QuickMatch_Shuffle(&setup, arena_count, &humans), "a refused draw");

    char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY] = "untouched";
    CL_QuickMatch_SetClock(clock_now);
    now_ms = 1000000;
    CL_QuickMatch_StartNextGameCountdown();
    Test_Check(CL_QuickMatch_NextGameStep(label, NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY - 1) == 0 &&
                   CL_QuickMatch_NextGameStep(label, INT_MIN) == 0 &&
                   CL_QuickMatch_NextGameStep(nullptr, INT_MAX) == 0 &&
                   strcmp(label, "untouched") == 0,
               "no room, no step");
    now_ms = 0;
    Test_Check(CL_QuickMatch_NextGameStep(label, sizeof label) == CL_QUICK_COUNTDOWN_RUNNING &&
                   strcmp(label, "NEXT GAME (15)") == 0,
               "a clock that ran back shows no more than 15");
    now_ms = 1000000 + 14999;
    Test_Check(CL_QuickMatch_NextGameStep(label, sizeof label) == CL_QUICK_COUNTDOWN_RUNNING &&
                   strcmp(label, "NEXT GAME (1)") == 0,
               "the last millisecond");
    now_ms = LLONG_MAX / 2;
    Test_Check(CL_QuickMatch_NextGameStep(label, sizeof label) == CL_QUICK_COUNTDOWN_LAUNCH &&
                   strcmp(label, "NEXT GAME (0)") == 0,
               "a jump past the end launches");
    Test_Check(CL_QuickMatch_NextGameStep(label, sizeof label) == CL_QUICK_COUNTDOWN_IDLE,
               "only once");
    CL_QuickMatch_SetClock(nullptr);
}

typedef struct {
    const char *body;
    size_t claimed;
} Answer;

static bool canned(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                   size_t *length) {
    const Answer *answer = context;
    (void)url;
    (void)timeout_ms;
    const int made = snprintf(body, capacity, "%s", answer->body);
    *length = answer->claimed ? answer->claimed : (size_t)made;
    return true;
}

static void version_strings(void) {
    char package[64], version[64];
    static const char *const bad[] = {
        "",
        " ",
        "\n",
        "\r\n",
        "p",
        "p\t",
        "p\n1.2.3",
        "p 1.2.3\x01",
        "p \x1b[2J",
        "p 1.2.3\v",
        "p 1\x7f.2.3",
        "p 1.2.3\xff",
        "p -1.2.3",
        "p 1.-2.3",
        "p 1.2.3.4",
        "p 1.2.3-\x01",
        "p 1.2.3+\x01",
        "<html>404</html>",
        "p 1,2,3",
        "p 0x1.2.3",
    };
    for (size_t i = 0; i < COUNT(bad); ++i)
        Test_Check(!Update_ParseVersion(bad[i], package, sizeof package, version, sizeof version),
                   "not a version");

    char text[2048];
    memset(text, '9', sizeof text - 1);
    text[sizeof text - 1] = '\0';
    memcpy(text, "p 1.2.", 6);
    Test_Check(!Update_ParseVersion(text, package, sizeof package, version, sizeof version),
               "a huge patch");
    text[2 + 63] = '\0';
    Test_Check(Update_ParseVersion(text, package, sizeof package, version, sizeof version) &&
                   strlen(version) == 63,
               "the longest version");
    memset(text, 'p', sizeof text - 1);
    memcpy(text + 64, " 1.2.3", sizeof " 1.2.3");
    Test_Check(!Update_ParseVersion(text, package, sizeof package, version, sizeof version),
               "a package too long");
    Test_Check(Update_ParseVersion(" \tp\t 1.2.3\r\nrest", package, sizeof package, version,
                                   sizeof version) &&
                   strcmp(package, "p") == 0 && strcmp(version, "1.2.3") == 0,
               "blanks and a CRLF line end");

    Test_Check(Update_CompareVersions("001.002.003", "1.2.3") == 0 &&
                   Update_CompareVersions("1.2.3+zzz", "1.2.3+aaa") == 0 &&
                   Update_CompareVersions("99999999999999999999999999.0.0",
                                          "9999999999999999999999999.9.9") > 0 &&
                   Update_CompareVersions("1.0.0-99999999999999999999", "1.0.0-a") < 0,
               "numbers past every integer type");

    static const struct {
        Answer answer;
        UpdateResult result;
    } answers[] = {
        {{"", 0}, UPDATE_INVALID},
        {{"\x01\x02\x03", 0}, UPDATE_INVALID},
        {{"monkeywars\x1b 9.0.0", 0}, UPDATE_INVALID},
        {{"MONKEYWARS 9.0.0", 0}, UPDATE_INVALID},
        {{"monkeywars 9.0.0", SIZE_MAX}, UPDATE_INVALID},
        {{"monkeywars 9.0.0", UPDATE_BODY - 1}, UPDATE_NEWER},
        {{"monkeywars 9.0.0 sha date", 12}, UPDATE_INVALID},
    };
    for (size_t i = 0; i < COUNT(answers); ++i) {
        Answer answer = answers[i].answer;
        Test_Check(Update_Check("monkeywars 1.0.0", "http://h/", canned, &answer, nullptr, 0) ==
                       answers[i].result,
                   "a hostile answer");
    }

    char line[UPDATE_NOTICE];
    memset(text, 'h', sizeof text - 1);
    text[sizeof text - 1] = '\0';
    Update_FormatNotice(line, sizeof line, text, text);
    Test_Check(strlen(line) == sizeof line - 1, "a huge notice is cut");
    Update_FormatNotice(line, sizeof line, "1\n\x1b\xff", "http://a\rb@c\"/x");
    Test_Check(strcmp(line, "NEWER RELEASE 1??? AT A?B?C?") == 0,
               "control bytes never reach the menu");
    Update_FormatNotice(line, 1, "1.0.0", "");
    Test_Check(line[0] == '\0', "room for the NUL alone");

    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != nullptr && Update_Register(vars), "cvars");
    static const char *const urls[] = {"http://h/\r\nX: y",
                                       "http://h/\t",
                                       "http://h/\x7f",
                                       "http://h/\x80",
                                       "http://h/;quit",
                                       "http://h/\"",
                                       " "};
    for (size_t i = 0; i < COUNT(urls); ++i)
        Test_Check(motech_cvar_set(vars, UPDATE_URL_CVAR, urls[i]) != MOTECH_OK, "a hostile URL");
    static const char *const toggles[] = {"", "2", "-1", "01", "1 ", "true"};
    for (size_t i = 0; i < COUNT(toggles); ++i)
        Test_Check(motech_cvar_set(vars, UPDATE_ENABLE_CVAR, toggles[i]) != MOTECH_OK,
                   "a hostile toggle");
    motech_cvar_registry_destroy(vars);
}

static void refused_urls(void) {
    char body[64];
    size_t length = 77;
    static const char *const urls[] = {
        "",           "http://",       "https://h/",         "HTTP://h/",     "ftp://h/",
        "http:///x",  "http://:80/",   "http://[]/",         "http://[::1",   "http://h:/",
        "http://h:x", "http://h:80x/", "http://h:12345678/", "http://[::1]x/"};
    for (size_t i = 0; i < COUNT(urls); ++i)
        Test_Check(!Update_HttpFetch(nullptr, urls[i], 100, body, sizeof body, &length),
                   "a URL never fetched");
    char url[600];
    (void)snprintf(url, sizeof url, "http://%0128d/", 0);
    Test_Check(!Update_HttpFetch(nullptr, url, 100, body, sizeof body, &length), "a host too long");
    (void)snprintf(url, sizeof url, "http://127.0.0.1/%0256d", 0);
    Test_Check(!Update_HttpFetch(nullptr, url, 100, body, sizeof body, &length), "a path too long");
    Test_Check(!Update_HttpFetch(nullptr, nullptr, 100, body, sizeof body, &length) &&
                   !Update_HttpFetch(nullptr, "http://h/", 100, nullptr, sizeof body, &length) &&
                   !Update_HttpFetch(nullptr, "http://h/", 100, body, 0, &length) &&
                   !Update_HttpFetch(nullptr, "http://h/", 100, body, sizeof body, nullptr) &&
                   length == 77,
               "missing arguments");
}

#ifndef _WIN32
typedef struct {
    int listener;
    const char *response;
} Server;

/* Reads the whole request, sends the canned bytes and closes. */
static int SDLCALL serve(void *data) {
    const Server *server = data;
    struct pollfd entry = {.fd = server->listener, .events = POLLIN};
    if (poll(&entry, 1, 2000) <= 0)
        return 0;
    const int client = accept(server->listener, nullptr, nullptr);
    if (client < 0)
        return 0;
    char request[1024] = "";
    size_t have = 0;
    while (have + 1 < sizeof request && !strstr(request, "\r\n\r\n")) {
        const ssize_t got = recv(client, request + have, sizeof request - 1 - have, 0);
        if (got <= 0)
            break;
        have += (size_t)got;
        request[have] = '\0';
    }
    (void)send(client, server->response, strlen(server->response), MSG_NOSIGNAL);
    (void)close(client);
    return 0;
}

static unsigned port;
static int listener;

static bool fetch_from(const char *response, char *body, size_t capacity, size_t *length) {
    Server server = {.listener = listener, .response = response};
    SDL_Thread *thread = SDL_CreateThread(serve, "server", &server);
    Test_Check(thread != nullptr, "server thread");
    char url[64];
    (void)snprintf(url, sizeof url, "http://127.0.0.1:%u/VERSION", port);
    const bool got = Update_HttpFetch(nullptr, url, UPDATE_TIMEOUT_MS, body, capacity, length);
    SDL_WaitThread(thread, nullptr);
    return got;
}

static void responses(void) {
    listener = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t size = sizeof address;
    Test_Check(listener >= 0 && bind(listener, (struct sockaddr *)&address, size) == 0 &&
                   listen(listener, 1) == 0 &&
                   getsockname(listener, (struct sockaddr *)&address, &size) == 0,
               "a loopback server");
    port = ntohs(address.sin_port);

    static const char *const refused[] = {
        "",
        "H",
        "HTTP/1.0 200",
        "HTTP/1.0 200 OK\r\n",
        "HTTP/1.0 200 OK\r\nContent-Le",
        "HTTP/1.0 200 OK\r\n\r",
        "HTTP/1.0 200 OK\n\nmonkeywars 9.0.0",
        "HTTP/1.0 200 OK\r\rmonkeywars 9.0.0",
        "\r\n\r\nmonkeywars 9.0.0",
        "monkeywars 9.0.0",
        "HTTP/1.\r\n\r\n",
        "HTTP/2.0 200 OK\r\n\r\nx",
        "http/1.0 200 OK\r\n\r\nx",
        "ICY 200 OK\r\n\r\nx",
        "HTTP/1.0  200 OK\r\n\r\nx",
        "HTTP/1.0 20\r\n\r\nx",
        "HTTP/1.0 2000 OK\r\n\r\nx",
        "HTTP/1.0 100 Continue\r\n\r\nHTTP/1.0 200 OK\r\n\r\nx",
        "HTTP/1.0 201 Created\r\n\r\nx",
        "HTTP/1.0 204 No Content\r\n\r\n",
        "HTTP/1.0 206 Partial Content\r\n\r\nx",
        "HTTP/1.0 301 Moved\r\nLocation: http://127.0.0.1/\r\n\r\n",
        "HTTP/1.0 302 Found\r\n\r\nx",
        "HTTP/1.0 304 Not Modified\r\n\r\n",
        "HTTP/1.0 404 Not Found\r\n\r\nmonkeywars 9.0.0",
        "HTTP/1.0 500 Error\r\n\r\nx",
        "HTTP/1.0 -200 OK\r\n\r\nx",
    };
    char body[UPDATE_BODY];
    size_t length;
    for (size_t i = 0; i < COUNT(refused); ++i) {
        length = 99;
        body[0] = '?';
        Test_Check(!fetch_from(refused[i], body, sizeof body, &length) && length == 0 &&
                       body[0] == '\0',
                   "not a complete 200 answer");
    }

    static const char *const accepted[] = {
        "HTTP/1.0 200 OK\r\n\r\nmonkeywars 9.0.0",
        "HTTP/1.1 200\r\n\r\nmonkeywars 9.0.0",
        "HTTP/1.0 200 OK\r\nX-Folded: a\r\n b\r\n\tHTTP/1.0 404\r\n\r\nmonkeywars 9.0.0",
        "HTTP/1.0 200 OK\r\nContent-Length: 16\r\n\r\nmonkeywars 9.0.0",
    };
    for (size_t i = 0; i < COUNT(accepted); ++i)
        Test_Check(fetch_from(accepted[i], body, sizeof body, &length) && length == 16 &&
                       strcmp(body, "monkeywars 9.0.0") == 0,
                   "the body after the headers");

    /* A length header that lies must not move the body out of the bytes received. */
    static const char *const lying[] = {
        "HTTP/1.0 200 OK\r\nContent-Length: -1\r\n\r\nabc",
        "HTTP/1.0 200 OK\r\nContent-Length: 99999999999999999999\r\n\r\nabc",
    };
    for (size_t i = 0; i < COUNT(lying); ++i) {
        length = 0;
        if (fetch_from(lying[i], body, sizeof body, &length))
            Test_Check(length == 3 && strcmp(body, "abc") == 0, "bounded by what arrived");
    }

    char huge[4096];
    memset(huge, 'x', sizeof huge - 1);
    huge[sizeof huge - 1] = '\0';
    Test_Check(!fetch_from(huge, body, sizeof body, &length), "endless headers");
    memcpy(huge, "HTTP/1.0 200 OK\r\n\r\n", 19);
    Test_Check(fetch_from(huge, body, sizeof body, &length) && length == sizeof body - 1 &&
                   strlen(body) == length,
               "a huge body is cut to the buffer");
    Test_Check(fetch_from(accepted[0], body, 1, &length) && length == 0 && body[0] == '\0',
               "a buffer of one");
    Test_Check(!Update_HttpFetch(nullptr, "http://127.0.0.1:1/", 0, body, sizeof body, &length),
               "no time at all");
    (void)close(listener);
}
#endif

int main(void) {
    Com_RngReseed(0x1234);
    skills_and_arenas();
    intro_lines();
    seats_and_countdown();
    version_strings();
    refused_urls();
#ifndef _WIN32
    responses();
#endif
    return 0;
}
