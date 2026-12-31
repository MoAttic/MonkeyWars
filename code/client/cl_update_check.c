/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_update_check.h"
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { VERSION_TEXT = 64 };

/* Set before a check starts. Thread creation orders the write before the worker's read. */
static UpdateClockFn update_clock;
static UpdateFinishedFn update_finished;
static void *update_finished_context;

void Update_SetClock(UpdateClockFn clock) { update_clock = clock; }

void Update_SetFinished(UpdateFinishedFn finished, void *context) {
    update_finished = finished;
    update_finished_context = context;
}

static bool validate_toggle(void *context, const char *value) {
    (void)context;
    return strcmp(value, "0") == 0 || strcmp(value, "1") == 0;
}

static bool validate_url(void *context, const char *value) {
    (void)context;
    for (const char *c = value; *c; ++c) {
        const unsigned char u = (unsigned char)*c;
        const bool unprintable = u <= ' ' || u >= 0x7f;
        if (unprintable || *c == '"' || *c == ';')
            return false;
    }
    return true;
}

bool Update_Register(MoTechCvarRegistry *vars) {
    const bool enable = motech_cvar_register(vars, UPDATE_ENABLE_CVAR, "0", MOTECH_CVAR_ARCHIVE) &&
                        motech_cvar_set_validator(vars, UPDATE_ENABLE_CVAR, validate_toggle, nullptr) == MOTECH_OK;
    return enable && motech_cvar_register(vars, UPDATE_URL_CVAR, "", MOTECH_CVAR_ARCHIVE) &&
           motech_cvar_set_validator(vars, UPDATE_URL_CVAR, validate_url, nullptr) == MOTECH_OK;
}

static bool is_blank(char c) { return c == ' ' || c == '\t'; }

/* True for a character of a word: not the end of the text or of its line, and no blank. */
static bool in_word(char c) {
    const bool line_end = c == '\n' || c == '\r';
    return c && !line_end && !is_blank(c);
}

/* The words of the first line, at most two: the package and the version. */
static bool first_words(const char *text, const char **package, size_t *package_length, const char **version,
                        size_t *version_length) {
    while (is_blank(*text))
        ++text;
    const char *end = text;
    while (in_word(*end))
        ++end;
    if (end == text || !is_blank(*end))
        return false;
    *package = text;
    *package_length = (size_t)(end - text);
    text = end;
    while (is_blank(*text))
        ++text;
    end = text;
    while (in_word(*end))
        ++end;
    *version = text;
    *version_length = (size_t)(end - text);
    return end != text;
}

static const char *digits(const char *at) {
    const char *end = at;
    while (*end >= '0' && *end <= '9')
        ++end;
    return end == at ? nullptr : end;
}

/* Dot separated identifiers, none of them empty. Returns their end, or nullptr. */
static const char *identifiers(const char *at) {
    for (;;) {
        const char *start = at;
        while (isalnum((unsigned char)*at) || *at == '-')
            ++at;
        if (at == start)
            return nullptr;
        if (*at != '.')
            return at;
        ++at;
    }
}

/* MAJOR.MINOR.PATCH, then an optional -prerelease and an optional +build. Returns the length kept (build dropped). */
static size_t semver_length(const char *text, size_t length) {
    char copy[VERSION_TEXT];
    if (length == 0 || length >= sizeof copy)
        return 0;
    memcpy(copy, text, length);
    copy[length] = 0;
    const char *at = copy;
    for (int part = 0; part < 3; ++part) {
        at = digits(at);
        if (!at)
            return 0;
        if (part < 2 && *at != '.')
            return 0;
        if (part < 2)
            ++at;
    }
    if (*at == '-') {
        at = identifiers(at + 1);
        if (!at)
            return 0;
    }
    const size_t kept = (size_t)(at - copy);
    if (*at == '+')
        at = identifiers(at + 1);
    return !at || *at ? 0 : kept;
}

bool Update_ParseVersion(const char *text, char *package, size_t package_capacity, char *version,
                         size_t version_capacity) {
    const char *name, *semver;
    size_t name_length, semver_all;
    const bool given = text && package && version;
    if (!given || !first_words(text, &name, &name_length, &semver, &semver_all))
        return false;
    const size_t kept = semver_length(semver, semver_all);
    if (!kept || name_length >= package_capacity || kept >= version_capacity)
        return false;
    memcpy(package, name, name_length);
    package[name_length] = 0;
    memcpy(version, semver, kept);
    version[kept] = 0;
    return true;
}

static int compare_numbers(const char *a, size_t a_length, const char *b, size_t b_length) {
    while (a_length > 1 && *a == '0') {
        ++a;
        --a_length;
    }
    while (b_length > 1 && *b == '0') {
        ++b;
        --b_length;
    }
    if (a_length != b_length)
        return a_length < b_length ? -1 : 1;
    const int order = memcmp(a, b, a_length);
    return order < 0 ? -1 : order > 0;
}

static bool all_digits(const char *text, size_t length) {
    for (size_t i = 0; i < length; ++i)
        if (text[i] < '0' || text[i] > '9')
            return false;
    return length > 0;
}

static int compare_identifier(const char *a, size_t a_length, const char *b, size_t b_length) {
    const bool a_number = all_digits(a, a_length), b_number = all_digits(b, b_length);
    if (a_number && b_number)
        return compare_numbers(a, a_length, b, b_length);
    if (a_number != b_number)
        return a_number ? -1 : 1;
    const size_t common = a_length < b_length ? a_length : b_length;
    const int order = memcmp(a, b, common);
    if (order)
        return order < 0 ? -1 : 1;
    if (a_length == b_length)
        return 0;
    return a_length < b_length ? -1 : 1;
}

static size_t span(const char *at, char stop) {
    size_t length = 0;
    while (at[length] && at[length] != stop && at[length] != '+')
        ++length;
    return length;
}

int Update_CompareVersions(const char *a, const char *b) {
    for (int part = 0; part < 3; ++part) {
        const size_t a_length = span(a, '.') < span(a, '-') ? span(a, '.') : span(a, '-');
        const size_t b_length = span(b, '.') < span(b, '-') ? span(b, '.') : span(b, '-');
        const int order = compare_numbers(a, a_length, b, b_length);
        if (order)
            return order;
        a += a_length + (a[a_length] == '.');
        b += b_length + (b[b_length] == '.');
    }
    const bool a_pre = *a == '-', b_pre = *b == '-';
    if (a_pre != b_pre)
        return a_pre ? -1 : 1; /* a release outranks its prereleases */
    if (!a_pre)
        return 0;
    ++a;
    ++b;
    for (;;) {
        const size_t a_length = span(a, '.'), b_length = span(b, '.');
        const int order = compare_identifier(a, a_length, b, b_length);
        if (order)
            return order;
        const bool a_more = a[a_length] == '.', b_more = b[b_length] == '.';
        if (a_more != b_more)
            return a_more ? 1 : -1; /* the longer set of identifiers is the later one */
        if (!a_more)
            return 0;
        a += a_length + 1;
        b += b_length + 1;
    }
}

/* What the order of the other version to this one says. A newer one is copied out when newer is not NULL. */
static UpdateResult order_result(int order, const char *version, char *newer, size_t newer_capacity) {
    if (order == 0)
        return UPDATE_SAME;
    if (order < 0)
        return UPDATE_OLDER;
    const size_t size = strlen(version) + 1;
    if (newer && size > newer_capacity)
        return UPDATE_INVALID;
    if (newer)
        memcpy(newer, version, size);
    return UPDATE_NEWER;
}

UpdateResult Update_Check(const char *local, const char *url, UpdateFetchFn fetch, void *fetch_context, char *newer,
                          size_t newer_capacity) {
    char local_package[VERSION_TEXT], local_version[VERSION_TEXT];
    const bool given = local && url && fetch;
    if (!given || !Update_ParseVersion(local, local_package, sizeof local_package, local_version,
                                       sizeof local_version))
        return UPDATE_INVALID;
    char body[UPDATE_BODY] = {0};
    size_t length = 0;
    const UpdateClockFn now = update_clock ? update_clock : SDL_GetTicks;
    const Uint64 start = now();
    const bool got = fetch(fetch_context, url, UPDATE_TIMEOUT_MS, body, sizeof body, &length);
    if (!got || now() - start >= UPDATE_TIMEOUT_MS)
        return UPDATE_UNREACHABLE;
    if (length >= sizeof body) /* the seam keeps room for the NUL: a longer claim is a broken answer */
        return UPDATE_INVALID;
    body[length] = 0;
    char package[VERSION_TEXT], version[VERSION_TEXT];
    if (!Update_ParseVersion(body, package, sizeof package, version, sizeof version) ||
        strcmp(package, local_package) != 0)
        return UPDATE_INVALID;
    return order_result(Update_CompareVersions(version, local_version), version, newer, newer_capacity);
}

/* A character the menu font has, or a question mark. */
static char notice_char(char c) {
    const unsigned char u = (unsigned char)toupper((unsigned char)c);
    return isalnum(u) || strchr(" .-:", u) ? (char)u : '?';
}

void Update_FormatNotice(char *line, size_t capacity, const char *version, const char *url) {
    if (!line || capacity == 0)
        return;
    line[0] = 0;
    if (!version || !url)
        return;
    char host[80] = "";
    const char *at = strstr(url, "://");
    at = at ? at + 3 : url;
    size_t length = 0;
    while (at[length] && at[length] != '/' && length + 1 < sizeof host) {
        host[length] = at[length];
        ++length;
    }
    host[length] = 0;
    char text[UPDATE_NOTICE];
    /* The menu line is display text of a fixed width: a long version or host is cut there. */
    if (snprintf(text, sizeof text, "NEWER RELEASE %s AT %s", version, host) < 0)
        text[0] = 0;
    size_t out = 0;
    for (const char *c = text; *c && out + 1 < capacity; ++c)
        line[out++] = notice_char(*c);
    line[out] = 0;
}

typedef struct {
    char local[VERSION_TEXT * 2];
    char url[UPDATE_URL];
    UpdateFetchFn fetch;
    void *fetch_context;
    UpdateNoticeFn notice;
    void *notice_context;
} UpdateJob;

static int SDLCALL update_worker(void *data) {
    UpdateJob *job = data;
    char version[VERSION_TEXT] = "";
    if (Update_Check(job->local, job->url, job->fetch, job->fetch_context, version, sizeof version) == UPDATE_NEWER &&
        job->notice) {
        char line[UPDATE_NOTICE];
        Update_FormatNotice(line, sizeof line, version, job->url);
        job->notice(job->notice_context, line);
    }
    free(job);
    if (update_finished)
        update_finished(update_finished_context);
    return 0;
}

bool Update_Start(const MoTechCvarRegistry *vars, const char *local, UpdateFetchFn fetch, void *fetch_context,
                  UpdateNoticeFn notice, void *notice_context) {
    const char *recomp_launcher = getenv("RECOMPLAUNCHER");
    if (recomp_launcher && recomp_launcher[0] && strcmp(recomp_launcher, "0") != 0)
        return false;
    if (!vars || !local)
        return false;
    const MoTechCvar *enable = motech_cvar_find(vars, UPDATE_ENABLE_CVAR), *url = motech_cvar_find(vars, UPDATE_URL_CVAR);
    if (!enable || !url)
        return false;
    if (strcmp(enable->string, "1") != 0 || !url->string[0])
        return false;
    UpdateJob *job = calloc(1, sizeof *job);
    if (!job)
        return false;
    if (snprintf(job->local, sizeof job->local, "%s", local) >= (int)sizeof job->local ||
        snprintf(job->url, sizeof job->url, "%s", url->string) >= (int)sizeof job->url) {
        free(job);
        return false;
    }
    job->fetch = fetch ? fetch : Update_HttpFetch;
    job->fetch_context = fetch_context;
    job->notice = notice;
    job->notice_context = notice_context;
    SDL_Thread *thread = SDL_CreateThread(update_worker, "update-check", job);
    if (!thread) {
        free(job);
        return false;
    }
    SDL_DetachThread(thread);
    return true;
}
