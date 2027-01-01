/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Starts and stops the engine profiler plugin. Only a build with MOTECH_PROFILE compiles this unit. */
#include "sys/sys_profiler.h"
#include "qcommon/com_note.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_system.h>
#include <SDL3/SDL_time.h>
#include <stdio.h>

#include "motech_profiler.h"

/* One 60 Hz frame. */
static const uint64_t FRAME_BUDGET_NS = 16666667u;
/* The frames of trace.json, a minute of them at 60 Hz. */
static const uint64_t TRACE_FRAMES = 3600;
enum { THREADS = MOTECH_PROFILER_THREADS_MAX, SPANS = 1 << 14, ALLOCATIONS = 1 << 20, PATH_CAP = 4096 };

static MoTechProfiler *profiler;

/**
 * Starts the profiler and binds it to every profiler mark of the process.
 *
 * @param user_dir The user folder.
 * @param base_dir The program folder with its trailing separator.
 * @param version The version of the build.
 * @return MOTECH_OK, or the status of the refused step with its name on stderr.
 */
int Sys_ProfilerStart(const char *user_dir, const char *base_dir, const char *version) {
    if (!user_dir || !base_dir || !version)
        return MOTECH_ERR_INVALID;
    SDL_Time now = 0;
    if (!SDL_GetCurrentTime(&now)) {
        (void)fprintf(stderr, "profiler: no clock: %s\n", SDL_GetError());
        return MOTECH_ERR_IO;
    }
#ifdef SDL_PLATFORM_ANDROID
    user_dir = SDL_GetAndroidExternalStoragePath();
    if (!user_dir) {
        (void)fprintf(stderr, "profiler: no shared storage: %s\n", SDL_GetError());
        return MOTECH_ERR_IO;
    }
#endif
    /* A run needs a folder of its own, so it takes its start time in nanoseconds as its name. */
    char folder[PATH_CAP];
    const int length = snprintf(folder, sizeof folder, "%s/profile/%lld", user_dir, (long long)now);
    if (length < 0 || (size_t)length >= sizeof folder || !SDL_CreateDirectory(folder)) {
        (void)fprintf(stderr, "profiler: cannot make the run folder under %s: %s\n", user_dir, SDL_GetError());
        return MOTECH_ERR_IO;
    }
    const char *function_map = nullptr;
#ifdef SYS_PROFILER_MAP
    char map[PATH_CAP];
    const int map_length = snprintf(map, sizeof map, "%s%s", base_dir, SYS_PROFILER_MAP);
    if (map_length < 0 || (size_t)map_length >= sizeof map) {
        (void)fprintf(stderr, "profiler: the function map path is too long\n");
        return MOTECH_ERR_INVALID;
    }
    function_map = map;
#endif
    const MoTechProfilerConfig config = {.table = MOTECH_TABLE_HEADER(MoTechProfilerConfig),
                                         .product = "monkeywars",
                                         .commit = version,
                                         .out_dir = folder,
                                         .function_map = function_map,
                                         .budget_ns = FRAME_BUDGET_NS,
                                         .verbosity = MOTECH_PROFILER_NORMAL,
                                         .threads = THREADS,
                                         .spans = SPANS,
                                         .allocations = ALLOCATIONS,
                                         .trace_first = 0,
                                         .trace_frames = TRACE_FRAMES};
    int status = motech_profiler_create(&config, &profiler);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "profiler: the run did not start: %s\n", motech_status_name(status));
        return status;
    }
    status = motech_profile_bind(motech_profiler_api(profiler));
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "profiler: the bind was refused: %s\n", motech_status_name(status));
        (void)motech_profiler_close(profiler);
        profiler = nullptr;
        return status;
    }
    Com_Note("profiler: writing to %s", folder);
    return MOTECH_OK;
}

/** Ends the run of Sys_ProfilerStart and writes its totals. A failure of the run is named on stderr. */
void Sys_ProfilerStop(void) {
    if (!profiler)
        return;
    int status = motech_profile_unbind(motech_profiler_api(profiler));
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "profiler: the unbind was refused: %s\n", motech_status_name(status));
    status = motech_profiler_close(profiler);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "profiler: the run lost data: %s\n", motech_status_name(status));
    profiler = nullptr;
}
