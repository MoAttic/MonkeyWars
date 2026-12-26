/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Repeat runs of the sys units give bit identical digests: the cvar table, the console commands, an
 * indexed reduction on the job pool at several worker counts and the per second performance lines.
 */
#include "../test_text.h"
#include "digest.h"
#include "motech/console.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_jobs.h"
#include "sys/sys_perf.h"

#include <unistd.h>

static void cvar_scenario(Digest *d, unsigned run) {
    static const char *const names[] = {"r_windowWidth", "r_windowHeight", "r_fpsCap",
                                        "r_fpsUnlock",   "r_renderScale",  "r_renderer",
                                        "r_fov",         "g_language",     "fs_game",
                                        "net_name",      "net_port",       "com_workerThreads"};
    static const char *const values[] = {"0",    "1",     "37",   "60",    "419",    "777",
                                         "984",  "1337",  "1999", "10984", "16384",  "20000",
                                         "007",  "-1",    "auto", "max",   "vulkan", "pt-BR",
                                         "../x", "Mod_1", "a\"b", "",      "65535"};
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *registry = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(registry) == MOTECH_OK, "register the cvars");
    for (size_t n = 0; n < sizeof names / sizeof names[0]; ++n) {
        for (size_t v = 0; v < sizeof values / sizeof values[0]; ++v) {
            digest_u64(d, (uint64_t)motech_cvar_set(registry, names[n], values[v]));
            digest_str(d, Sys_CvarText(registry, names[n]));
        }
        int number;
        memset(&number, (int)run * 0x55, sizeof number);
        Test_Check(Sys_CvarInt(registry, names[n], &number) == MOTECH_OK, "read as a number");
        digest_u64(d, (uint64_t)number);
    }
    for (size_t v = 0; v < sizeof values / sizeof values[0]; ++v) {
        unsigned hz = 0xC3C3;
        digest_u64(d, Sys_FpsCapParse(values[v], &hz));
        digest_u64(d, hz);
        const int workers = Sys_JobsParseWorkers(values[v]);
        digest_u64(d, (uint64_t)workers);
        digest_u64(d, Sys_JobsResolveWorkers(workers, 37));
    }
    motech_engine_destroy(engine);
}

enum { CHEATS = 6 };

typedef struct {
    Digest *d;
    int on[CHEATS];
} Game;

static Game game;

static int cheat_is_on(int index) {
    return game.on[index];
}
static void cheat_set(int index, int on) {
    game.on[index] = on;
}
static int cheat_need(int index) {
    return index * 37;
}
static int cheat_total(void) {
    return 60;
}
static int cheat_locked(int index) {
    return cheat_need(index) > cheat_total();
}
static void cheat_unlock_all(void) {
    digest_str(game.d, "unlock all");
}
static bool award_absent(void *context, int profile) {
    (void)context;
    return profile < 2;
}
static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return (profile + (int)bank + index) % 3 == 0;
}
static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    digest_u64(game.d, (uint64_t)profile);
    digest_u64(game.d, (uint64_t)bank);
    digest_u64(game.d, (uint64_t)index);
    digest_u64(game.d, on);
}
static bool start_match(void *context, const Com_MatchSpec *spec, char *err, size_t err_size) {
    (void)context;
    (void)err;
    (void)err_size;
    char line[256];
    Test_Check(Com_MatchSpecFormat(spec, line, sizeof line) > 0, "format the started match");
    digest_str(game.d, line);
    return true;
}
static bool end_match(void *context, char *err, size_t err_size) {
    (void)context;
    Test_Text(err, err_size, "no match is in play");
    return false;
}
static void print_line(void *user, const char *text) {
    (void)user;
    digest_str(game.d, text);
}

static void command_scenario(Digest *d, unsigned run) {
    (void)run;
    static const char *const lines[] = {
        "map 27",         "mode bloodlust",  "players 1",   "bots 3",          "skill 4",
        "timelimit 37",   "fraglimit 984",   "taglimit 60", "weapons 0,3,-,5", "characters 8,-,1,2",
        "matchspec",      "demo 4 4",        "endmatch",    "cheat list",      "cheat on all",
        "cheat toggle 0", "cheat off 5",     "cheat on 9",  "cheat unlock",    "badge grant 3 0",
        "medal all",      "icon revoke 0 3", "map 1337",    "nonsense 1"};
    const SysCheatOps cheats = {CHEATS,      cheat_is_on,  cheat_set,       cheat_need,
                                cheat_total, cheat_locked, cheat_unlock_all};
    const Com_AwardStore awards = {award_absent, award_get, award_set};
    const SysCommandHooks hooks = {
        .start_match = start_match, .end_match = end_match, .awards = &awards, .cheats = &cheats};
    memset(&game, 0, sizeof game);
    game.d = d;
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, print_line, nullptr);
    Test_Check(Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "register the launch cvars");
    Test_Check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK, "register the commands");
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        digest_u64(d, (uint64_t)motech_console_exec(console, lines[i]));
    for (int i = 0; i < CHEATS; ++i)
        digest_u64(d, (uint64_t)game.on[i]);
    Sys_CommandsUnregister(engine);
    motech_engine_destroy(engine);
}

enum { TILES = 61, SAMPLES = 16384 };

typedef struct {
    uint64_t first, last, width, stride;
    uint64_t sum;
    float light;
} Tile;

/* One tile's share of a picture. The float sum depends on its order, so only the fixed tile order
 * may combine it. */
static void reduce_tile(void *context) {
    Tile *tile = context;
    tile->sum = 0;
    tile->light = 0.0f;
    for (uint64_t i = tile->first; i < tile->last; ++i) {
        const uint64_t pixel = i * tile->stride;
        const uint64_t x = pixel % tile->width, y = pixel / tile->width;
        tile->sum += (x * 2654435761u) ^ (y * 40503u);
        tile->light += 1.0f / (float)(1 + x + y);
    }
}

static void jobs_scenario(Digest *d, unsigned run) {
    static const unsigned workers[] = {0, 1, 3, 16};
    static Tile tiles[TILES];
    for (size_t s = 0; s < SCREEN_SIZES; ++s) {
        const uint64_t pixels = (uint64_t)screen_sizes[s].width * (uint64_t)screen_sizes[s].height;
        const uint64_t stride = pixels / SAMPLES + 1;
        const uint64_t samples = (pixels + stride - 1) / stride;
        uint64_t single_sum = 0;
        uint32_t single_light = 0;
        for (size_t w = 0; w < sizeof workers / sizeof workers[0]; ++w) {
            Sys_Jobs *jobs = Sys_JobsCreate(workers[w], TILES);
            Test_Check(jobs != nullptr, "a job pool");
            memset(tiles, (int)run * 0x55, sizeof tiles);
            Sys_JobFence fence = {0};
            /* The submit order differs between runs, the reduction order does not. */
            for (unsigned n = 0; n < TILES; ++n) {
                const unsigned i = (n * (run + 1)) % TILES;
                tiles[i] = (Tile){.first = samples * i / TILES,
                                  .last = samples * (i + 1) / TILES,
                                  .width = (uint64_t)screen_sizes[s].width,
                                  .stride = stride};
                Test_Check(Sys_JobsSubmit(jobs, reduce_tile, &tiles[i], &fence), "submit a tile");
            }
            Sys_JobsWait(jobs, &fence);
            const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
            Test_Check(stats.submitted == TILES && stats.completed == TILES, "every tile ran");
            uint64_t sum = 0;
            float light = 0.0f;
            for (size_t i = 0; i < TILES; ++i) {
                sum += tiles[i].sum;
                light += tiles[i].light;
            }
            uint32_t light_bits;
            memcpy(&light_bits, &light, sizeof light_bits);
            if (w == 0) {
                single_sum = sum;
                single_light = light_bits;
            }
            Test_Check(sum == single_sum && light_bits == single_light,
                       "the pool matches the single thread");
            digest_u64(d, sum);
            digest_u64(d, light_bits);
            Sys_JobsDestroy(jobs);
        }
    }
}

/* The perf lines end with the memory of this process, which no two runs share: digest each line up
 * to it. */
static void digest_perf_lines(Digest *d, FILE *log, unsigned *lines) {
    Test_Check(fseek(log, 0, SEEK_SET) == 0, "rewind the perf log");
    char line[512];
    while (fgets(line, sizeof line, log)) {
        char *memory = strstr(line, " rss_mib=");
        Test_Check(memory != nullptr, "a perf line");
        *memory = '\0';
        digest_str(d, line);
        ++*lines;
    }
}

static void perf_scenario(Digest *d, unsigned run) {
    (void)run;
    FILE *log = tmpfile();
    Test_Check(log != nullptr, "a perf log");
    Test_Check(fflush(stderr) == 0, "flush stderr");
    const int saved = dup(STDERR_FILENO);
    Test_Check(saved >= 0 && dup2(fileno(log), STDERR_FILENO) >= 0, "capture stderr");
    for (size_t r = 0; r < PICTURE_RATES; ++r) {
        const uint64_t period = UINT64_C(1000000000) / picture_rates[r];
        Sys_PerfSet(true);
        uint64_t now = 984;
        for (unsigned frame = 0; frame <= 2 * picture_rates[r] + 2; ++frame) {
            const ScreenSize size = screen_sizes[frame % SCREEN_SIZES];
            const SysPerfPicture picture = {(size_t)(frame % 7), (size_t)size.width,
                                            (size_t)size.height,
                                            (size_t)size.width * (size_t)size.height};
            Sys_PerfNotePicture(&picture);
            Sys_PerfFrame(now);
            now += period + (frame * 7919u) % 1009u;
        }
        Sys_PerfSet(false);
    }
    const bool restored = fflush(stderr) == 0 && dup2(saved, STDERR_FILENO) >= 0;
    Test_Check(restored && close(saved) == 0, "restore stderr");
    unsigned lines = 0;
    digest_perf_lines(d, log, &lines);
    Test_Check(lines >= PICTURE_RATES * 2, "two seconds of each rate");
    Test_Check(fclose(log) == 0, "close the perf log");

    unsigned long long rss = 0, peak = 0;
    Test_Check(Sys_PerfParseStatus("VmHWM:\t 20000 kB\nVmRSS:\t 10984 kB\n", &rss, &peak),
               "parse a status text");
    digest_u64(d, rss);
    digest_u64(d, peak);
}

int main(void) {
    require_repeatable("cvars", cvar_scenario);
    require_repeatable("console commands", command_scenario);
    require_repeatable("job reduction", jobs_scenario);
    require_repeatable("perf lines", perf_scenario);
    return 0;
}
