/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The opt in update check. Off by default. When com_updateCheck is 1 the game reads the cvars once at start and, on a
 * worker thread, fetches one small version file from com_updateUrl. The file has the format the build writes as VERSION:
 * "<package> <semver> <git sha> <date>\n". When its version is newer than this build's, one line goes to the notice
 * callback for the main menu. The check never downloads or installs anything, never writes a file and never touches the
 * user folder. The whole check is capped at UPDATE_TIMEOUT_MS and never runs on the caller's thread. */
#ifndef RWE_UPDATE_CHECK_H
#define RWE_UPDATE_CHECK_H
#include "motech/cvar.h"
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_thread.h>
#include <stdbool.h>
#include <stddef.h>

#define UPDATE_ENABLE_CVAR "com_updateCheck"
#define UPDATE_URL_CVAR "com_updateUrl"
#define UPDATE_TIMEOUT_MS 2000u
enum { UPDATE_BODY = 512, UPDATE_NOTICE = 160, UPDATE_URL = 256 };

typedef enum {
    UPDATE_NEWER,       /* the served version is newer than this build */
    UPDATE_SAME,        /* the same version */
    UPDATE_OLDER,       /* the served version is older than this build */
    UPDATE_UNREACHABLE, /* no answer in time, or the server refused */
    UPDATE_INVALID      /* an answer that is not a version file of this package */
} UpdateResult;

/* The HTTP seam. Fetches url and writes the start of the body (at most capacity - 1 bytes, NUL ended) and its length.
 * True only for a complete 200 answer inside timeout_ms. Called on the worker thread only. */
typedef bool (*UpdateFetchFn)(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                              size_t *length);
/* Where the line for the menu goes. Called at most once, from the worker thread. */
typedef void (*UpdateNoticeFn)(void *context, const char *line);

/* Registers com_updateCheck (archived, default 0, only 0 or 1) and com_updateUrl (archived, default empty, no spaces). */
bool Update_Register(MoTechCvarRegistry *vars);
/* Version text of the VERSION format: the first line's second word is the semver, the first is the package.
 * False when the text has no such line or the version is not MAJOR.MINOR.PATCH with an optional -prerelease. */
bool Update_ParseVersion(const char *text, char *package, size_t package_capacity, char *version,
                         size_t version_capacity);
/* Semver precedence of two version strings: negative, zero or positive. Build metadata after + is ignored. */
int Update_CompareVersions(const char *a, const char *b);
/* One synchronous check against local (this build's version text) with the given seam. newer, when not NULL, receives
 * the served version when the result is UPDATE_NEWER; a buffer too small for it makes the result UPDATE_INVALID. An
 * answer that took UPDATE_TIMEOUT_MS or more counts as unreachable, and one that claims capacity bytes or more as
 * invalid. */
UpdateResult Update_Check(const char *local, const char *url, UpdateFetchFn fetch, void *fetch_context, char *newer,
                          size_t newer_capacity);
/* Formats the menu line (capitals only, as the menu font has) for a newer version and the host of url, cut to the
 * capacity. The line is empty without a version or a url. */
void Update_FormatNotice(char *line, size_t capacity, const char *version, const char *url);
/* Reads the cvars once. When the check is on and a URL is set, starts the worker and returns it at once, without
 * waiting. The caller owns the thread and ends it with SDL_WaitThread before the fetch and
 * notice contexts go away. It is never detached: SDL_DetachThread of a worker that is just ending reads the thread record the worker has freed.
 * fetch NULL means the platform HTTP (cl_update_http.c). Returns NULL when nothing was started. */
[[nodiscard]] SDL_Thread *Update_Start(const MoTechCvarRegistry *vars, const char *local, UpdateFetchFn fetch,
                                       void *fetch_context, UpdateNoticeFn notice, void *notice_context);
/* The clock seam: milliseconds the cap of Update_Check is measured with. NULL restores SDL_GetTicks. */
typedef Uint64 (*UpdateClockFn)(void);
void Update_SetClock(UpdateClockFn clock);
/* The platform HTTP seam: plain http:// only, no redirects, no TLS. */
bool Update_HttpFetch(void *context, const char *url, unsigned timeout_ms, char *body, size_t capacity,
                      size_t *length);
#endif
