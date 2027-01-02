/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The composition root's startup and error paths (sys/sys_game_entry.c). CMake includes that file
 * ahead of this one, with its main renamed to Test_EntryMain, so its static steps run on their own.
 * No display and no ROM bytes: a "supported dump" is a stub of the ROM reader, and packs are tiny
 * zips. */
#undef main

#include "../test_text.h"
#include "edge_support.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/tests/pack_made.h"

#include <stdlib.h>
#include <signal.h>
#include <sys/wait.h>

/* ---- Link time stubs. Each one is off until a scenario asks for it. ---- */

static int stub_rom_loads =
    -1; /* -1 reads files for real, else how many more loads answer "supported" */
static bool stub_pack_verified;
static bool stub_assets_ok;
static bool stub_frame_open;
static bool stub_reconcile_fails;
static Sys_StartupTaskFn stub_task;
static void *stub_task_context;
static int stub_notices;
static char stub_notice_title[256];
static char stub_prompt_notice[512];
static const char *stub_prompt_pick; /* the file the first run screen "picks", null to quit */
static bool stub_prompt_fails;       /* the first run screen cannot be shown */
static int stub_prompts, stub_presses; /* first run screens shown, and presses that ended a start */
static const char *stub_extract_user;  /* the user folder whose pack an extraction makes, null for one that fails */

#if MOTECH_PROFILE
/* A fake profiler: no profile folder is made and no run is recorded. */
int Sys_ProfilerStart(const char *user_dir, const char *version) {
    (void)user_dir, (void)version;
    return MOTECH_OK;
}

void Sys_ProfilerStop(void) {}
#endif

EDGE_REAL(InstRomClass, inst_rom_load, InstRom *rom, const InstGame *game, const char *path);
EDGE_STUB(InstRomClass, inst_rom_load, InstRom *rom, const InstGame *game, const char *path) {
    if (stub_rom_loads < 0)
        return real_inst_rom_load(rom, game, path);
    *rom = (InstRom){.kind = INST_ROM_NOT_ROM};
    if (!stub_rom_loads) {
        Test_Text(rom->message, sizeof rom->message, "the stub dump changed");
        return rom->kind;
    }
    --stub_rom_loads;
    rom->kind = INST_ROM_SUPPORTED;
    rom->dump = &game->dumps[0];
    rom->size = 16;
    rom->bytes = calloc(1, rom->size);
    if (!rom->bytes)
        abort();
    return rom->kind;
}

EDGE_STUB(int, inst_assets_extract_pk3, const InstGame *game, const char *user, const InstRom *rom,
          InstProgress *progress, InstExtractProgressFn cb, void *cb_ctx, char *out_path,
          size_t out_cap, char *err, size_t capacity) {
    (void)game, (void)user, (void)rom, (void)progress;
    if (cb)
        cb(0.5f, "Checking a.z64  (1 / 2)", cb_ctx);
    if (stub_extract_user) {
        static const char *const level[] = {"levels/0007/level.json"};
        pack_made(stub_extract_user, "us-rev1", PACK_US_REV1, nullptr, level, 1);
        pack_made_path(out_path, stub_extract_user, "us-rev1");
        Test_Check(strlen(out_path) < out_cap, "the path of the pack fits");
        return 0;
    }
    Test_Text(err, capacity, "stub extraction failed");
    return -1;
}

/* The stubbed dump holds no font: it gets a plain one. */
EDGE_STUB(int, inst_assets_hud_font, const InstRom *rom, uint8_t **rgba, uint32_t *width, uint32_t *height,
          uint8_t widths[96]) {
    (void)rom;
    *width = 192;
    *height = 72;
    *rgba = calloc((size_t)192 * 72, 4);
    if (!*rgba)
        abort();
    memset(*rgba, 255, (size_t)192 * 72 * 4);
    memset(widths, 5, 96);
    return 0;
}

EDGE_REAL(InstAssetsStatus, inst_assets_verify_pk3, const InstGame *game, const char *path,
          const InstDump **dump, char *err, size_t capacity);
EDGE_STUB(InstAssetsStatus, inst_assets_verify_pk3, const InstGame *game, const char *path,
          const InstDump **dump, char *err, size_t capacity) {
    if (!stub_pack_verified)
        return real_inst_assets_verify_pk3(game, path, dump, err, capacity);
    if (dump)
        *dump = &game->dumps[0];
    return INST_ASSETS_OK;
}

EDGE_REAL(InstAssetsStatus, inst_assets_check, InstAssets *assets, const InstGame *game,
          const char *user, const char *prog);
EDGE_STUB(InstAssetsStatus, inst_assets_check, InstAssets *assets, const InstGame *game,
          const char *user, const char *prog) {
    if (!stub_assets_ok)
        return real_inst_assets_check(assets, game, user, prog);
    *assets = (InstAssets){.status = INST_ASSETS_OK};
    Test_Text(assets->cart, sizeof assets->cart, "us-rev1.pk3");
    return assets->status;
}

/* The tee starts a helper that lives until exit: the runs here keep their own capture of stderr. */
EDGE_STUB(void, Sys_TeeStderr, const char *path) {
    (void)path;
}

/* The session log is the same capture, where a mark tells a note from a line of stderr. */
#define NOTE_MARK "note| "
EDGE_STUB(void, Sys_LogNote, const char *line) {
    (void)fprintf(stderr, NOTE_MARK "%s\n", line);
}

EDGE_STUB(bool, Sys_PrepackNotice, const char *title, const char *text, bool error) {
    (void)text, (void)error;
    ++stub_notices;
    Test_Text(stub_notice_title, sizeof stub_notice_title, "%s", title);
    return false;
}

/* The player presses a button as soon as the screen that exits is up. */
EDGE_STUB(bool, Sys_PrepackWaitPress, void (*draw)(void)) {
    draw();
    ++stub_presses;
    return true;
}

EDGE_STUB(Sys_FirstRunResult, Sys_FirstRunPromptRom, const InstDump *dumps, size_t dump_count, const char *notice,
          Sys_FirstRunImportFn import, void *context) {
    Test_Check(dumps == inst_game.dumps && dump_count == inst_game.dump_count, "the screen lists the known dumps");
    Test_Text(stub_prompt_notice, sizeof stub_prompt_notice, "%s", notice ? notice : "");
    ++stub_prompts;
    char err[512] = "";
    if (stub_prompt_fails)
        return SYS_FIRST_RUN_FAILED;
    return stub_prompt_pick && import(stub_prompt_pick, err, sizeof err, context) ? SYS_FIRST_RUN_IMPORTED
                                                                                  : SYS_FIRST_RUN_LEFT;
}

EDGE_REAL(void, Sys_VideoSetStartupTask, Sys_StartupTaskFn fn, void *context);
EDGE_STUB(void, Sys_VideoSetStartupTask, Sys_StartupTaskFn fn, void *context) {
    stub_task = fn;
    stub_task_context = context;
    real_Sys_VideoSetStartupTask(fn, context);
}

EDGE_REAL(int, Sys_FrameOpen, MoTechEngine *owner, bool offscreen);
EDGE_STUB(int, Sys_FrameOpen, MoTechEngine *owner, bool offscreen) {
    if (!stub_frame_open)
        return real_Sys_FrameOpen(owner, offscreen);
    return stub_task(stub_task_context) == SYS_STARTUP_READY ? MOTECH_OK : MOTECH_ERR_IO;
}

/* What the start drew: frames of the loading bar, and frames of the extraction screen, each laid out as the video does. */
typedef struct Drawn {
    int bars, frames, swaps;
    size_t swap_lines; /* the lines of the frame that changed the font, the label of the wordmark and the release with them */
    MoTechExtractFrame first, last;
} Drawn;

static Drawn drawn;
static MoTechExtractScreen *bound_screen;

EDGE_REAL(bool, Sys_VideoDrawLoadingBar, const struct SysBootLog *log);
EDGE_STUB(bool, Sys_VideoDrawLoadingBar, const struct SysBootLog *log) {
    ++drawn.bars;
    return real_Sys_VideoDrawLoadingBar(log);
}

EDGE_REAL(void, Sys_VideoSetBootExtract, struct MoTechExtractScreen *screen, const struct SysBootFont *font);
EDGE_STUB(void, Sys_VideoSetBootExtract, struct MoTechExtractScreen *screen, const struct SysBootFont *font) {
    bound_screen = screen;
    real_Sys_VideoSetBootExtract(screen, font);
}

static bool same_rect(MoTechRect a, MoTechRect b) {
    const bool placed = a.x == b.x && a.y == b.y;
    const bool sized = a.w == b.w && a.h == b.h;
    return placed && sized;
}

/* Checks that the frame that changes the font has the lines and the fill of the one before it, each in its place. */
static void swapped_in_place(const MoTechExtractFrame *before, const MoTechExtractFrame *after) {
    Test_Check(same_rect(before->fill, after->fill) && before->line_count == after->line_count,
               "the swap keeps the fill and the lines");
    for (size_t i = 0; i < before->line_count; ++i) {
        const MoTechExtractLine *a = &before->lines[i], *b = &after->lines[i];
        Test_Check(a->x == b->x && a->baseline_y == b->baseline_y && a->size == b->size, "the swap moves no line");
    }
}

EDGE_REAL(bool, Sys_VideoDrawExtract, void);
EDGE_STUB(bool, Sys_VideoDrawExtract, void) {
    MoTechExtractFrame now;
    Test_Check(bound_screen && motech_extract_screen_frame(bound_screen, 1280.0f, 720.0f, &now) == MOTECH_OK,
               "a frame of the extraction screen");
    if (!drawn.frames++) {
        drawn.first = now;
    } else {
        Test_Check(same_rect(drawn.first.track, now.track) &&
                       same_rect(drawn.first.wordmark[0].dst, now.wordmark[0].dst) &&
                       same_rect(drawn.first.wordmark[1].dst, now.wordmark[1].dst),
                   "the bar and the wordmark stand still");
        /* A second screen of one start begins in the built in font again, which is no swap. */
        if (drawn.last.font == MOTECH_EXTRACT_BUILTIN_FONT && now.font == SYS_EXTRACT_MENU_FONT) {
            swapped_in_place(&drawn.last, &now);
            drawn.swap_lines = now.line_count;
            ++drawn.swaps;
        }
    }
    drawn.last = now;
    return real_Sys_VideoDrawExtract();
}

/* The example mods of a start. Off, the library answers for itself. */
typedef struct ModsStub {
    bool on, slow;    /* slow: the look for the ROMs takes a second and reports once */
    size_t count;     /* ROMs that wait */
    size_t refused;   /* of them, from the last one on */
    MoaModsStatus scan_status;
    int scans, installs;
    size_t rows_at_start;
    float start, half; /* how full the bar of the screen was before the install and half way through it */
    char roms[INST_PATH], extra[INST_PATH], user[INST_PATH];
} ModsStub;

static ModsStub mods_stub;

EDGE_REAL(MoaModsStatus, moa_mods_identify, const char *path, MoaModsRom *out);
EDGE_STUB(MoaModsStatus, moa_mods_identify, const char *path, MoaModsRom *out) {
    if (!mods_stub.on || !strstr(path, "turok"))
        return real_moa_mods_identify(path, out);
    *out = (MoaModsRom){.id = "turok1", .title = "Turok", .serial = "NUS-NTUP-EUR"};
    return MOA_MODS_OK;
}

EDGE_REAL(MoaModsStatus, moa_mods_scan, const MoaModsFolders *folders, MoaModsProgressFn progress, void *context,
          MoaModsScan *out);
EDGE_STUB(MoaModsStatus, moa_mods_scan, const MoaModsFolders *folders, MoaModsProgressFn progress, void *context,
          MoaModsScan *out) {
    if (!mods_stub.on)
        return real_moa_mods_scan(folders, progress, context, out);
    static const char *const made[][2] = {{"turok1", "NUS-NTUP-EUR"}, {"gtasa", "SLUS-20946"}};
    ++mods_stub.scans;
    Test_Text(mods_stub.roms, sizeof mods_stub.roms, "%s", folders->roms);
    Test_Text(mods_stub.extra, sizeof mods_stub.extra, "%s", folders->extra_roms ? folders->extra_roms : "");
    Test_Text(mods_stub.user, sizeof mods_stub.user, "%s", folders->user);
    const MoaModsProgress quick = {.activity = MOA_MODS_CHECKING, .file = "gtasa.chd", .done = 1, .total = 4, .fraction = 0.25f};
    Test_Check(progress(&quick, context) && !drawn.frames, "a short look shows nothing");
    if (mods_stub.slow) {
        *(uint64_t *)context -= 1000000000u; /* it began a second ago */
        const MoaModsProgress late = {.activity = MOA_MODS_CHECKING, .file = "gtasa.chd", .done = 2, .total = 4, .fraction = 0.5f};
        Test_Check(progress(&late, context) && extract_start.open && drawn.frames > 0, "a long look shows on the screen");
        Test_Check(!strcmp(extract_start.screen.status, "Checking gtasa.chd  (2 / 4)") && extract_start.screen.fraction > 0.0f &&
                       extract_start.screen.fraction < SYS_EXTRACT_SCAN_TO,
                   "it names the file and fills the first part of the bar");
    }
    *out = (MoaModsScan){.count = mods_stub.count, .current = 2u - mods_stub.count};
    for (size_t i = 0; i < mods_stub.count; ++i)
        out->roms[i] = (MoaModsRom){.id = made[i][0], .title = made[i][0], .serial = made[i][1]};
    if (mods_stub.scan_status != MOA_MODS_OK)
        Test_Text(out->message, sizeof out->message, "the stub folder cannot be read");
    return mods_stub.scan_status;
}

EDGE_REAL(MoaModsStatus, moa_mods_install, const MoaModsFolders *folders, MoaModsScan *scan, MoaModsProgressFn progress,
          void *context);
EDGE_STUB(MoaModsStatus, moa_mods_install, const MoaModsFolders *folders, MoaModsScan *scan, MoaModsProgressFn progress,
          void *context) {
    if (!mods_stub.on)
        return real_moa_mods_install(folders, scan, progress, context);
    ++mods_stub.installs;
    Test_Check(!strcmp(folders->roms, mods_stub.roms) && !strcmp(folders->user, mods_stub.user), "the folders of the look");
    mods_stub.rows_at_start = extract_start.screen.rom_count;
    mods_stub.start = extract_start.screen.fraction;
    for (size_t i = 0; i < scan->count; ++i) {
        MoaModsRom *rom = &scan->roms[i];
        const float rows = (float)scan->count;
        const MoaModsProgress steps[] = {
            {.activity = MOA_MODS_UNPACKING, .file = "0000.png", .done = 7, .total = 7, .fraction = ((float)i + 0.5f) / rows},
            {.activity = MOA_MODS_INDEXING, .done = 1, .total = 2, .fraction = ((float)i + 0.9f) / rows},
            {.activity = MOA_MODS_WRITING, .file = "out.rompack", .rate = 24.5, .fraction = ((float)i + 1.0f) / rows}};
        for (size_t k = 0; k < sizeof steps / sizeof steps[0]; ++k) {
            MoaModsProgress step = steps[k];
            step.rom = rom;
            step.row = i;
            step.rows = scan->count;
            const float before = extract_start.screen.fraction;
            Test_Check(progress(&step, context), "the install goes on");
            Test_Check(extract_start.screen.fraction >= before, "the bar never falls");
            if (i == 0 && k == 0)
                mods_stub.half = extract_start.screen.fraction;
        }
        Test_Check(!strcmp(extract_start.screen.status, "Writing out.rompack  24.5 MB/s"), "the last step stands under the bar");
        rom->state = i + mods_stub.refused < scan->count ? MOA_MODS_INSTALLED : MOA_MODS_REFUSED;
        if (rom->state == MOA_MODS_INSTALLED) {
            rom->assets = 200;
            rom->bytes = 1000000;
        } else {
            Test_Text(rom->message, sizeof rom->message, "the stub image is cut");
        }
    }
    return mods_stub.refused ? MOA_MODS_FAILED : MOA_MODS_OK;
}

/* The pause before the font swap waits a frame at a time. No other wait of a start is that short. */
EDGE_REAL(void, SDL_Delay, Uint32 milliseconds);
EDGE_STUB(void, SDL_Delay, Uint32 milliseconds) {
    enum { PAUSE_FRAME_MS = 16 };
    if (milliseconds != PAUSE_FRAME_MS)
        real_SDL_Delay(milliseconds);
}

EDGE_REAL(int, SysLive_Reconcile, SysLive *seam);
EDGE_STUB(int, SysLive_Reconcile, SysLive *seam) {
    return stub_reconcile_fails ? -1 : real_SysLive_Reconcile(seam);
}

/* ---- Whole program runs ---- */

typedef struct Program {
    int argc;
    const char *argv[20];
} Program;

static int program(void *context) {
    Program *p = context;
    return Test_EntryMain(p->argc, (char **)p->argv);
}

static char output[EDGE_OUTPUT];

static int run(Program p) {
    return edge_run(program, &p, 0xA5, output, sizeof output);
}

static void expect(Program p, int code, const char *said, const char *what) {
    const int got = run(p);
    if (got != code || !strstr(output, said)) {
        (void)fprintf(stderr, "exit %d, wanted %d with \"%s\":\n%s", got, code, said, output);
        Test_Check(false, what);
    }
}

/* The last run said nothing but notes. */
static void expect_quiet(const char *what) {
    for (const char *line = output; *line;) {
        const size_t length = strcspn(line, "\n");
        if (strncmp(line, NOTE_MARK, strlen(NOTE_MARK)) != 0) {
            (void)fprintf(stderr, "a healthy start said \"%.*s\":\n%s", (int)length, line, output);
            Test_Check(false, what);
        }
        line += length + (line[length] == '\n');
    }
}

/* Runs a scenario in a child and checks that it ended in the crash reporter's abort, saying the text. */
static void expect_fatal(int (*scenario)(void *), void *context, const char *said, const char *what) {
    char path[EDGE_PATH];
    edge_path(path, sizeof path, edge_root, "fatal.txt");
    Test_Flush(nullptr);
    const pid_t child = fork();
    Test_Check(child >= 0, "fork");
    if (!child) {
        const int out = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out < 0 || dup2(out, STDOUT_FILENO) < 0 || dup2(out, STDERR_FILENO) < 0)
            _exit(122);
        (void)scenario(context);
        _exit(123);
    }
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child, "the child ends");
    static char text[EDGE_OUTPUT];
    FILE *file = fopen(path, "rb");
    if (!file) {
        Test_Check(false, "the child's output");
        return;
    }
    text[fread(text, 1, sizeof text - 1, file)] = '\0';
    Test_Close(file);
    if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT || !strstr(text, said)) {
        (void)fprintf(stderr, "status %d, wanted an abort with \"%s\":\n%s", status, said, text);
        Test_Check(false, what);
    }
}

static void expect_crash(Program p, const char *said, const char *what) {
    expect_fatal(program, &p, said, what);
}

/* The crash reporter left its record of the run in the user folder. */
static bool crash_recorded(const char *user) {
    char crashes[EDGE_PATH];
    edge_path(crashes, sizeof crashes, user, "crashes");
    DIR *dir = opendir(crashes);
    bool found = false;
    for (const struct dirent *entry; dir && (entry = readdir(dir)) != nullptr;)
        found = found || !strncmp(entry->d_name, "pending-", 8);
    if (dir)
        (void)closedir(dir);
    return found;
}

#define ARGS(...)                                                                                  \
    ((Program){.argc =                                                                             \
                   (int)(sizeof((const char *[]){"monkeywars", __VA_ARGS__}) / sizeof(char *)),    \
               .argv = {"monkeywars", __VA_ARGS__}})

/* A fresh user folder under the scratch tree. */
static const char *user_folder(const char *name) {
    static char path[16][EDGE_PATH];
    static unsigned next;
    char *out = path[next++ % 16];
    edge_path(out, EDGE_PATH, edge_root, name);
    edge_mkdirs(out);
    return out;
}

static void roms_file(const char *user, const char *name) {
    char roms[EDGE_PATH];
    edge_path(roms, sizeof roms, user, "roms");
    edge_write(roms, name, "not a cartridge");
}

/* A stored zip whose pack.json is the given text, at games/ragewars/<name>. */
static void pack(const char *user, const char *name, const char *manifest) {
    char games[EDGE_PATH], path[EDGE_PATH], err[256] = "";
    edge_path(games, sizeof games, user, "games/ragewars");
    edge_mkdirs(games);
    edge_path(path, sizeof path, games, name);
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    Test_Check(writer != nullptr, err);
    Test_Check(!inst_zip_writer_add(writer, "pack.json", manifest, strlen(manifest)), "pack.json");
    Test_Check(!inst_zip_writer_finish(writer, err, sizeof err), err);
}

static const char older_manifest[] = "{\n  \"format\": 4\n}\n";

static void command_line(void) {
    expect(ARGS("--no-such-option"), 2, "--no-such-option", "an unknown option is a usage error");
    expect(ARGS("--rom"), 2, "--rom", "--rom with no path is a usage error");
    expect(ARGS("--user-dir"), 2, "--user-dir", "--user-dir with no path is a usage error");
    expect(ARGS("--help"), 0, "--rom", "help prints and ends");
    expect(ARGS("--version"), 0, "supports us-rev1", "the version names the dumps");

    char file[EDGE_PATH];
    edge_write(edge_root, "plain-file", "x");
    edge_path(file, sizeof file, edge_root, "plain-file");
    expect_crash(ARGS("--user-dir", file), "cannot create the user folder", "a user folder that is a file");

    static char long_path[5000];
    memset(long_path, 'a', sizeof long_path - 1);
    long_path[0] = '/';
    expect_crash(ARGS("--user-dir", long_path), "startup error: user folder unavailable",
                 "a user folder path that is too long");

    const char *user = user_folder("cli");
    char folder[EDGE_PATH], kept[64] = "";
    edge_path(folder, sizeof folder, user, "config");
    edge_write(folder, "config.cfg", "seta r_fpsUnlock \"0\"\n");
    edge_write(folder, "session.cfg", "echo \"session marker\"\n");
    expect(ARGS("--user-dir", user, "+exec", "session.cfg", "+set", "no_such_cvar", "1"), 2,
           "\nrunline: unknown cvar: no_such_cvar\n", "an unknown cvar on the run line");
    edge_path(file, sizeof file, folder, "config.cfg");
    FILE *config = fopen(file, "rb");
    Test_Check(config && fread(kept, 1, sizeof kept - 1, config) > 0, "config.cfg reads");
    Test_Close(config);
    Test_Check(!strcmp(kept, "seta r_fpsUnlock \"0\"\n"), "a refused run line leaves config.cfg");
    /* Every seat's tuning row is known to the run line before the input plugin exists, so the run goes on to the data
     * check (3) instead of ending at the run line. */
    expect(ARGS("--user-dir", user, "+set", "in_pad1Vibration", "0", "+set", "in_pad2Vibration", "0", "+set",
                "in_pad3Vibration", "0", "+set", "in_pad4Vibration", "0", "+set", "in_mouseRaw", "0"),
           3, "needs your game cartridge data", "the input tuning rows on the run line");
    expect(ARGS("--user-dir", user, "+set", "in_vibration", "0"), 2, "runline: unknown cvar: in_vibration",
           "the old global vibration name stays unknown");
    /* The script is named. The run may end at the run line (2) or, as the console reports no status
     * for a file it cannot read, go on to the data check (3). It never succeeds. */
    const int code = run(ARGS("--user-dir", user, "+exec", "missing.cfg"));
    Test_Check((code == 2 || code == 3) && strstr(output, "missing.cfg"),
               "a missing run line script");
}

static void rom_argument(void) {
    const char *user = user_folder("rom");
    char rom[EDGE_PATH];
    edge_path(rom, sizeof rom, edge_root, "absent.z64");
    expect(ARGS("--user-dir", user, "--rom", rom), 3, "Can't use this ROM",
           "a ROM that does not exist");
    edge_write(edge_root, "junk.z64", "not a cartridge");
    edge_path(rom, sizeof rom, edge_root, "junk.z64");
    expect(ARGS("--user-dir", user, "--rom", rom), 3, "junk.z64", "a file that is no ROM");
    Test_Check(!edge_exists(user, "roms/junk.z64"), "a refused --rom leaves the inbox empty");
}

static void pack_states(void) {
    const char *user = user_folder("empty");
    expect(ARGS("--user-dir", user), 3, "needs your game cartridge data", "no pack at all");
    Test_Check(strstr(output, "starting, checking the game packs in") != nullptr, "the start leaves a log line");
    Test_Check(strstr(output, "does not include any game data") && strstr(output, "--rom /path/to/rom.z64") &&
                   !strstr(output, "Setup"),
               "the missing data message names --rom and never Setup");

    user = user_folder("older");
    pack(user, "us-rev1.pk3", older_manifest);
    expect(ARGS("--user-dir", user), 3, "needs your game cartridge data", "stale data reads as missing");

    user = user_folder("legacy");
    char base[EDGE_PATH];
    edge_path(base, sizeof base, user, "base");
    edge_write(base, "MANIFEST", "old");
    expect(ARGS("--user-dir", user), 3, "needs your game cartridge data", "the retired base tree");

    user = user_folder("legacy-manifest");
    edge_path(base, sizeof base, user, "base");
    edge_write(base, "pack.json", older_manifest);
    char saves[EDGE_PATH];
    edge_path(saves, sizeof saves, user, "saves");
    edge_write(saves, "slot1.sav", "kept save");
    expect(ARGS("--user-dir", user), 3, "needs your game cartridge data", "the retired base pack.json");
    Test_Check(edge_exists(user, "saves/slot1.sav"), "the save is kept");

    user = user_folder("damaged");
    char games[EDGE_PATH];
    edge_path(games, sizeof games, user, "games/ragewars");
    edge_write(games, "us-rev1.pk3", "this is no zip");
    expect(ARGS("--user-dir", user), EXIT_USER, "needs your game cartridge data", "a damaged pack");
    Test_Check(strstr(output, "us-rev1.pk3 is unreadable") && !crash_recorded(user), "says why and is no crash");

    user = user_folder("unrecognized");
    pack(user, "stray.pk3",
         "{\n  \"format\": 1,\n  \"game\": \"ragewars\",\n  \"dump\": \"nobody\",\n  "
         "\"dumpSha256\": \"0\"\n}\n");
    expect(ARGS("--user-dir", user), EXIT_USER, "needs your game cartridge data", "a pack of an unrecognized dump");
}

/* Runs that pass the data check on an inbox candidate and fail inside the engine start. */
static void window_start(void) {
    const char *user = user_folder("window");
    roms_file(user, "junk.z64");
    Test_Check(!setenv("SDL_VIDEODRIVER", "no-such-driver", 1), "environment");
    expect(ARGS("--user-dir", user), 1, "the platform did not start", "no display to open");
    Test_Check(edge_exists(user, "roms/junk.z64"),
               "a window that never opened leaves the inbox alone");

    char config[EDGE_PATH];
    user = user_folder("console");
    roms_file(user, "junk.z64");
    edge_path(config, sizeof config, user, "config");
    edge_write(config, "config.cfg", "echo \"console marker\"\n");
    expect(ARGS("--user-dir", user), 1, "\nconsole: console marker\n", "the log keeps what the console says");
    /* The engine reads the run line after config.cfg and before the plugins, so a seat row is bound by then. */
    expect(ARGS("--user-dir", user, "+set", "in_pad1Vibration", "0", "+set", "in_pad4Vibration", "0"), 1,
           "the platform did not start", "a seat row on the run line of a real engine start");

    user = user_folder("config");
    roms_file(user, "junk.z64");
    edge_path(config, sizeof config, user, "config/config.cfg");
    edge_mkdirs(config);
    expect_crash(ARGS("--user-dir", user), "startup error: corrupt settings", "a config.cfg that cannot be read");
    Test_Check(!unsetenv("SDL_VIDEODRIVER"), "environment");
}

/* A start whose fs_game names no mod folder says so and ends before the window, with no crash record. */
static void missing_mod(void) {
    Test_Check(!setenv("SDL_VIDEODRIVER", "no-such-driver", 1), "environment");
    const char *user = user_folder("nomod");
    roms_file(user, "junk.z64");
    expect(ARGS("--user-dir", user, "+set", "fs_game", "NoSuchMod"), EXIT_USER, "cannot find the mod NoSuchMod",
           "a run line that names a missing mod");
    Test_Check(strstr(output, "/mods/NoSuchMod") && !strstr(output, "the platform did not start"),
               "the message names the folder and no window is tried");
    Test_Check(!crash_recorded(user) && edge_exists(user, "roms/junk.z64"), "no crash record and the inbox is left");

    user = user_folder("gonemod");
    roms_file(user, "junk.z64");
    char config[EDGE_PATH];
    edge_path(config, sizeof config, user, "config");
    edge_write(config, "config.cfg", "seta fs_game \"gone\"\n");
    expect(ARGS("--user-dir", user), EXIT_USER, "cannot find the mod gone", "a saved setting that names a removed mod");
    Test_Check(!crash_recorded(user), "no crash record for the saved setting");

    char folder[EDGE_PATH];
    edge_path(folder, sizeof folder, user, "mods/gone");
    edge_mkdirs(folder);
    expect(ARGS("--user-dir", user), 1, "the platform did not start", "a mod folder that is there goes on");
    Test_Check(!unsetenv("SDL_VIDEODRIVER"), "environment");
}

/* A mod folder that is there under a name the packs reject says so and ends before the window, with no crash record. */
static void rejected_mod(void) {
    Test_Check(!setenv("SDL_VIDEODRIVER", "no-such-driver", 1), "environment");
    const char *user = user_folder("badmod");
    roms_file(user, "junk.z64");
    char folder[EDGE_PATH];
    edge_path(folder, sizeof folder, user, "mods/BadMod");
    edge_mkdirs(folder);
    expect(ARGS("--user-dir", user, "+set", "fs_game", "BadMod"), EXIT_USER, "cannot use the mod BadMod",
           "a run line that names a mod folder with capitals");
    Test_Check(strstr(output, "/mods/BadMod") && strstr(output, "clear fs_game") &&
                   !strstr(output, "the platform did not start"),
               "the message names the folder and the way out, and no window is tried");
    Test_Check(!crash_recorded(user) && edge_exists(user, "roms/junk.z64"), "no crash record and the inbox is left");

    user = user_folder("dotmod");
    roms_file(user, "junk.z64");
    edge_path(folder, sizeof folder, user, "mods/my.mod");
    edge_mkdirs(folder);
    char config[EDGE_PATH];
    edge_path(config, sizeof config, user, "config");
    edge_write(config, "config.cfg", "seta fs_game \"my.mod\"\n");
    expect(ARGS("--user-dir", user), EXIT_USER, "cannot use the mod my.mod", "a saved setting with a dot in the name");
    Test_Check(!crash_recorded(user), "no crash record for the saved setting");
    Test_Check(!unsetenv("SDL_VIDEODRIVER"), "environment");
}

/* Leaving the first run screen (ESC, Back, close) is a clean user exit: the window open path reports no failure. */
static void first_run_left(void) {
    Test_Check(!setenv("SDL_VIDEODRIVER", "dummy", 1) && !setenv("SDL_AUDIODRIVER", "dummy", 1) &&
                   !setenv("DISPLAY", ":4095", 1),
               "environment");
    const char *user = user_folder("left");
    expect(ARGS("--user-dir", user), EXIT_USER, "starting, checking the game packs in", "the player left the screen");
    Test_Check(!strstr(output, "the platform did not start") && !strstr(output, "MonkeyWars could not start"),
               "leaving the first run screen reports no window failure");
    Test_Check(strstr(output, NOTE_MARK "monkeywars: ") != nullptr, "the start is a note of the session log");
    Test_Check(!unsetenv("SDL_VIDEODRIVER") && !unsetenv("SDL_AUDIODRIVER") && !unsetenv("DISPLAY"), "environment");
}

/* The startup task's outcome through the engine start. */
static void task_start(void) {
    Test_Check(!setenv("SDL_VIDEODRIVER", "no-such-driver", 1), "environment");
    const char *user = user_folder("task");
    roms_file(user, "junk.z64");
    stub_frame_open = true;
    expect(ARGS("--user-dir", user), 3, "needs your game cartridge data",
           "the startup task's exit code is the program's");
    Test_Check(edge_exists(user, "roms/junk.z64") && !edge_exists(user, "roms/rejected"), "the refused file stays");
    stub_assets_ok = true;
    expect(ARGS("--user-dir", user, "+quit"), 0, "",
           "+quit ends after the window and the data check");
    expect_quiet("a clean start writes no warning");
    stub_assets_ok = false;
    stub_frame_open = false;
    Test_Check(!unsetenv("SDL_VIDEODRIVER"), "environment");
}

/* ---- The static steps one at a time ---- */

typedef struct Step {
    const char *user;
    const char *file;
} Step;

static int inbox_task(const char *user) {
    static const SysOptions options;
    Test_Text(user_dir, sizeof user_dir, "%s", user);
    StartupInboxCtx context = {.options = &options, .base = edge_root, .exit_code = -1};
    return startup_inbox_task(&context) == SYS_STARTUP_READY ? 0 : context.exit_code;
}

/* A first launch ROM in the program folder, a data folder that cannot be read and the --rom staging
 * outcomes. */
static char unreadable[INST_PATH - 4];

static int prepare_unreadable(void *context) {
    (void)context;
    SysOptions options = {0};
    int code = -1;
    return prepare_assets(&options, unreadable, edge_root, &code);
}

static int assets_step(void *context) {
    const Step *step = context;
    SysOptions options = {0};
    int code = -1;
    char program_dir[EDGE_PATH];
    edge_path(program_dir, sizeof program_dir, edge_root, "program");
    edge_write(program_dir, "shipped.z64", "not a cartridge");
    Test_Check(!prepare_assets(&options, step->user, program_dir, &code) && code == EXIT_USER,
               "a bad first launch ROM is refused");
    Test_Check(options.rom && strstr(options.rom, "shipped.z64"), "the first launch ROM was taken");

    memset(unreadable, 'a', sizeof unreadable - 1);
    unreadable[0] = '/';
    expect_fatal(prepare_unreadable, nullptr, "startup error: unreadable game data", "an unreadable data folder");

    /* A supported dump that cannot be copied, then one that can, then one already installed. */
    stub_rom_loads = 100;
    char absent[EDGE_PATH];
    edge_path(absent, sizeof absent, edge_root, "absent.z64");
    options = (SysOptions){.rom = absent};
    Test_Check(!prepare_assets(&options, step->user, edge_root, &code) && code == EXIT_RUNTIME,
               "a ROM that cannot be staged");
    options.rom = step->file;
    Test_Check(prepare_assets(&options, step->user, edge_root, &code),
               "a staged ROM goes on to the window");
    Test_Check(edge_exists(step->user, "roms/dump.z64"), "the ROM was copied into the inbox");
    stub_pack_verified = true;
    options.rom = step->file;
    Test_Check(stage_cli_rom(&options, step->user) == 0 && edge_exists(step->user, "roms/dump.z64") &&
                   !edge_exists(step->user, "roms/dump-1.z64"),
               "an installed edition keeps one copy of its ROM");
    stub_pack_verified = false;
    char games[EDGE_PATH];
    edge_path(games, sizeof games, step->user, "games/ragewars");
    edge_write(games, "us-rev1.pk3", "this is no zip");
    Test_Check(stage_cli_rom(&options, step->user) == 0 && !edge_exists(games, "us-rev1.pk3"),
               "--rom removes a damaged pack so it is extracted again");
    return 0;
}

static int inbox_step(void *context) {
    const Step *step = context;
    char path[EDGE_PATH];

    /* Headless: the refused candidate stays and the run ends with the data message. */
    roms_file(step->user, "junk.z64");
    Test_Check(inbox_task(step->user) == EXIT_USER, "headless with no pack");
    Test_Check(edge_exists(step->user, "roms/junk.z64") && !edge_exists(step->user, "roms/rejected"), "refused, never moved");
    Test_Check(stub_notices == 0, "no dialog without a display");

    /* Interactive: the first run screen shows why, and quitting it is a user exit. */
    Test_Check(!setenv("DISPLAY", ":0", 1), "environment");
    roms_file(step->user, "again.z64");
    Test_Check(inbox_task(step->user) == EXIT_USER, "the first run screen was quit");
    Test_Check(strstr(stub_prompt_notice, "again.z64") != nullptr,
               "the screen names the refused file");
    stub_prompt_pick = step->file;
    Test_Check(inbox_task(step->user) == EXIT_USER, "a picked file that is no ROM");

    /* A pack of another format opens the first run screen as a missing ROM does. */
    stub_prompt_pick = nullptr;
    edge_path(path, sizeof path, step->user, "old");
    pack(path, "us-rev1.pk3", older_manifest);
    Test_Check(inbox_task(path) == EXIT_USER && strstr(stub_prompt_notice, "the format of another version"),
               "an older pack says why the screen is back");

    /* A damaged pack is named on the extraction screen, whose press exits. */
    edge_path(path, sizeof path, step->user, "broken");
    char games[EDGE_PATH];
    edge_path(games, sizeof games, path, "games/ragewars");
    edge_write(games, "us-rev1.pk3", "this is no zip");
    const int prompts = stub_prompts;
    Test_Check(inbox_task(path) == EXIT_USER && stub_presses == 1 && stub_prompts == prompts, "a damaged pack ends the start");
    Test_Check(!strcmp(extract_start.screen.roms[0], "Failed Turok Rage Wars: pack corrupt") &&
                   extract_start.screen.phase == MOTECH_EXTRACT_DISMISSED,
               "the screen says so until the press");

    /* The inbox cannot prepare the user tree: a file stands where a folder belongs. */
    edge_path(path, sizeof path, step->user, "blocked");
    roms_file(path, "junk.z64");
    edge_write(path, "games", "a file");
    Test_Check(inbox_task(path) == EXIT_RUNTIME && stub_notices == 1, "a staging failure of the inbox");

    /* A supported dump whose extraction fails ends the run and keeps the ROM. */
    edge_path(path, sizeof path, step->user, "extract");
    roms_file(path, "dump.z64");
    stub_rom_loads = 100;
    Test_Check(inbox_task(path) == EXIT_RUNTIME && stub_notices == 2 && strstr(stub_notice_title, "extracted"),
               "a failed extraction says so");
    Test_Check(edge_exists(path, "roms/dump.z64"), "the ROM is kept after a failed extraction");

    stub_rom_loads = -1;
    stub_prompt_fails = true;
    edge_path(path, sizeof path, step->user, "unshown");
    edge_mkdirs(path);
    Test_Check(inbox_task(path) == EXIT_RUNTIME && stub_notices == 2, "a screen that cannot show is a failure");
    return 0;
}

/* The import behind the first run screen's file picker. */
static int import_step(void *context) {
    const Step *step = context;
    char err[512] = "", absent[EDGE_PATH];
    Test_Text(user_dir, sizeof user_dir, "%s", step->user);
    Test_Check(!first_run_import_cb(step->file, err, sizeof err, nullptr) &&
                   strstr(err, "dump.z64"),
               "a file that is no ROM names itself");

    edge_path(absent, sizeof absent, edge_root, "absent.z64");
    stub_rom_loads = 100;
    Test_Check(!first_run_import_cb(absent, err, sizeof err, nullptr) && strstr(err, "cannot open"),
               "a picked file that cannot be staged");
    Test_Check(!first_run_import_cb(step->file, err, sizeof err, nullptr) &&
                   strstr(err, "stub extraction failed"),
               "a failed extraction gives its cause");
    Test_Check(edge_exists(step->user, "roms/dump.z64") && !access(step->file, R_OK),
               "both copies are kept");

    char roms[EDGE_PATH];
    edge_path(roms, sizeof roms, step->user, "roms/dump.z64");
    Test_Check(!unlink(roms), "empty the inbox");
    stub_rom_loads = 1; /* the pick is supported, the inbox's own look is not */
    Test_Check(!first_run_import_cb(step->file, err, sizeof err, nullptr) &&
                   strstr(err, "the stub dump changed"),
               "the inbox's rejection reaches the screen");
    return 0;
}

static void expect_user(SysOptions options, const char *base, const char *want, const char *what) {
    char user[INST_PATH] = "";
    Test_Check(!resolve_user(&options, base, user, sizeof user) && !strcmp(user, want), what);
    static const char *const children[] = {"cache", "logs",  "saves",     "config",   "roms",
                                           "mods",  "packs", "downloads", "overrides"};
    for (size_t i = 0; i < sizeof children / sizeof children[0]; ++i)
        Test_Check(edge_exists(user, children[i]), children[i]);
}

/* A pack holding the menu font's widths, and its picture when it is asked for. */
static void font_pack(char *path, const char *name, bool whole) {
    static uint8_t rgba[192 * 72 * 4], widths[SYS_BOOT_FONT_COUNT];
    memset(rgba, 255, sizeof rgba);
    memset(widths, 5, sizeof widths);
    char err[256] = "";
    edge_path(path, EDGE_PATH, edge_root, name);
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    Test_Check(writer && !inst_zip_writer_add(writer, "data/ui_hud_font_widths.bin", widths, sizeof widths), "the widths");
    if (whole) {
        const InstPng png = {.width = 192, .height = 72, .depth = 8, .type = INST_PNG_RGBA, .stride = (size_t)192 * 4, .rows = rgba};
        uint8_t *bytes = nullptr;
        size_t size = 0;
        Test_Check(!inst_png_write(&png, &bytes, &size) &&
                       !inst_zip_writer_add(writer, "fonts/hud_font.png", bytes, size), "the picture");
        free(bytes);
    }
    Test_Check(!inst_zip_writer_finish(writer, err, sizeof err), err);
}

/* The reports of an inbox: under the bar of a start with no ROM, and on the extraction screen of one with a ROM. */
static int bar_step(void *context) {
    (void)context;
    StartupBarProgress bar = {.plan = sys_boot_plan()};
    Sys_BootFontRelease();
    Test_Check(Sys_BootFontDefault(20.0f), "the built in font");
    drawn = (Drawn){0};
    startup_bar_progress(0.5f, "Reading a.z64  (0 / 1)", &bar);
    Test_Check(!extract_start.open && drawn.bars == 1 && !drawn.frames, "with no screen the bar takes the report");

    extract_open(inst_game.dump_count + 1u, 0u, 0u);
    Test_Check(extract_start.open && extract_start.screen.rom_slots == inst_game.dump_count, "a place for every edition");
    extract_open(inst_game.dump_count + 1u, 2u, 0u);
    Test_Check(extract_start.screen.rom_slots == inst_game.dump_count + 2u, "and one for every mod that waits");
    extract_open(1u, 1u, 3u);
    Test_Check(extract_start.screen.rom_slots == 5u, "and for what is said of the packs");
    extract_open(inst_game.dump_count, MOTECH_EXTRACT_MAX_ROMS, 0u);
    Test_Check(extract_start.open && extract_start.screen.rom_slots == MOTECH_EXTRACT_MAX_ROMS, "the list has an end");
    extract_open(1u, 0u, 0u);
    Test_Check(extract_start.open && extract_start.screen.phase == MOTECH_EXTRACT_FONTS &&
                   extract_start.screen.rom_slots == 1u,
               "a screen at its font step with a place for the ROM");
    startup_bar_progress(0.5f, "Reading a.z64  (0 / 1)", &bar);
    Test_Check(!strcmp(extract_start.screen.status, "Reading a.z64  (0 / 1)") &&
                   fabsf(extract_start.screen.fraction - 0.35f) < 1e-6f,
               "the step stands under the bar, which the reading fills in part");
    startup_bar_progress(0.6f, "not a step", &bar);
    Test_Check(!strcmp(extract_start.screen.status, "Reading a.z64  (0 / 1)"), "a text that is no step changes nothing");
    extract_take_font();
    Test_Check(extract_start.screen.phase == MOTECH_EXTRACT_FONTS, "no menu font, no swap");
    char whole[EDGE_PATH];
    font_pack(whole, "whole.pk3", true);
    Test_Check(startup_font_from_pack(whole), "the font of a pack");
    extract_take_font();
    Test_Check(extract_start.screen.phase == MOTECH_EXTRACT_ROMS &&
                   extract_start.screen.theme.font == SYS_EXTRACT_MENU_FONT,
               "the pause ends with the menu font on the screen");
    Test_Check(motech_extract_screen_add_rom(&extract_start.screen, "NUS-NRWE-USA") == MOTECH_OK, "a row");
    extract_start.installed = true;
    extract_finish(false);
    Test_Check(!extract_start.open && extract_start.screen.phase == MOTECH_EXTRACT_COMPLETE, "a completed screen");

    extract_open(0u, 0u, 0u);
    extract_finish(false);
    Test_Check(!extract_start.open && extract_start.screen.phase != MOTECH_EXTRACT_COMPLETE,
               "a screen that installed nothing completes nothing");
    Sys_VideoSetBootFont(nullptr);
    Sys_BootFontRelease();
    return 0;
}

/* Runs the startup task on an inbox beside a pack that plays and checks that its screen is the only one. */
static void steady_start(const char *user, const char *what) {
    drawn = (Drawn){0};
    Test_Check(inbox_task(user) == 0, what);
    Test_Check(drawn.frames > 0 && drawn.bars == 0, "the extraction screen draws and the loading bar never does");
    Test_Check(drawn.first.font == MOTECH_EXTRACT_BUILTIN_FONT && drawn.first.line_count > 1u,
               "the first frame has text in the built in font");
    Test_Check(drawn.swaps == 1 && drawn.last.font == SYS_EXTRACT_MENU_FONT, "the font swaps once");
    Test_Check(extract_start.open && bound_screen == &extract_start.screen, "the prewarm gets the same screen");
}

/* One screen from the first frame to the prewarm, whatever the inbox held, where only the font changes. */
static int steady_step(void *context) {
    const Step *step = context;
    char path[EDGE_PATH], whole[EDGE_PATH];
    stub_assets_ok = true;
    font_pack(whole, "steady.pk3", true);

    /* The installed pack gives the menu font and the one file of the inbox is refused: nothing is installed. */
    Test_Check(startup_font_from_pack(whole), "the font of the installed pack");
    edge_path(path, sizeof path, step->user, "refused");
    roms_file(path, "junk.z64");
    steady_start(path, "a refused file leaves a start that plays");
    Test_Check(drawn.swap_lines == 3u && !extract_start.installed, "the font swaps under the line of the file");
    extract_finish(true);
    Test_Check(!extract_start.open && !bound_screen && !UI_UnpackHoldActive(), "with nothing installed there is no press");

    /* No menu font is held and the extraction fails: the ROM gives the font once its row stands. */
    Sys_BootFontRelease();
    stub_rom_loads = 100;
    edge_path(path, sizeof path, step->user, "failed");
    roms_file(path, "dump.z64");
    steady_start(path, "a failed extraction leaves a start that plays");
    Test_Check(drawn.swap_lines == 4u && extract_start.screen.rom_count == 1u, "the font swaps under the row of the ROM");
    Test_Check(!extract_start.installed && stub_notices == 0, "a failed run completes nothing");
    extract_finish(true);
    Test_Check(!extract_start.open && !UI_UnpackHoldActive(), "and asks for no press");

    /* With nothing in the inbox the loading bar is the one screen. */
    drawn = (Drawn){0};
    edge_path(path, sizeof path, step->user, "idle");
    edge_mkdirs(path);
    Test_Check(inbox_task(path) == 0 && drawn.bars > 0 && drawn.frames == 0, "a start with no file has the bar alone");
    Sys_VideoSetBootFont(nullptr);
    Sys_BootFontRelease();
    return 0;
}

/* A start whose game plays and that looks for example mods. */
static void mods_start(const Step *step, const char *name, ModsStub set, char path[EDGE_PATH]) {
    mods_stub = set;
    mods_stub.on = true;
    edge_path(path, EDGE_PATH, step->user, name);
    edge_mkdirs(path);
    drawn = (Drawn){0};
}

/* The mods that wait install on the screen of the start, each under its own row, and the rest of a start is as it was. */
static int mods_step(void *context) {
    const Step *step = context;
    char path[EDGE_PATH], whole[EDGE_PATH], extra[EDGE_PATH], roms[INST_PATH];
    stub_assets_ok = true;
    font_pack(whole, "mods.pk3", true);
    Test_Check(startup_font_from_pack(whole), "the font of the installed pack");

    /* Two mods wait, and the second is refused. */
    mods_start(step, "two", (ModsStub){.count = 2, .refused = 1}, path);
    edge_path(extra, sizeof extra, step->user, "library");
    Test_Check(!setenv("RAGE_EXTRA_ROM_DIR", extra, 1) && inbox_task(path) == 0, "a start with two mods");
    Test_Check(!unsetenv("RAGE_EXTRA_ROM_DIR"), "environment");
    Test_Text(roms, sizeof roms, "%s/roms", path);
    Test_Check(!strcmp(mods_stub.roms, roms) && !strcmp(mods_stub.extra, extra) && !strcmp(mods_stub.user, path),
               "the folders of the player");
    Test_Check(mods_stub.scans == 1 && mods_stub.installs == 1, "one look and one install");
    Test_Check(drawn.frames > 0 && drawn.bars == 0 && drawn.swaps == 1, "the extraction screen alone, whose font swaps once");
    Test_Check(extract_start.screen.rom_slots == 2u && extract_start.screen.rom_count == 2u, "a place and a row for each");
    Test_Check(strstr(extract_start.screen.roms[0], "NUS-NTUP-EUR") && strstr(extract_start.screen.roms[1], "SLUS-20946"),
               "the rows name the ROMs");
    Test_Check(mods_stub.start == 0.0f && fabsf(mods_stub.half - 0.25f * SYS_EXTRACT_PREWARM_FROM) < 1e-6f,
               "with no ROM of the game the mods fill its part of the bar");
    Test_Check(extract_start.installed && extract_start.summary.assets == 200u && extract_start.summary.bytes == 1000000u,
               "the summary holds the installed mod alone");
    extract_finish(false);
    Test_Check(extract_start.screen.phase == MOTECH_EXTRACT_COMPLETE, "the screen completes");

    /* Every mod is up to date: nothing is installed and the start has its loading bar. */
    mods_start(step, "two", (ModsStub){0}, path);
    Test_Check(inbox_task(path) == 0 && mods_stub.scans == 1 && mods_stub.installs == 0,
               "a start with every mod up to date installs none");
    Test_Check(!extract_start.open && drawn.frames == 0 && drawn.bars > 0, "and shows the bar alone");

    /* The ROM of a mod and one of the game whose extraction fails: two places, and the mod installs all the same. */
    Sys_BootFontRelease();
    mods_start(step, "both", (ModsStub){.count = 1}, path);
    roms_file(path, "dump.z64");
    stub_rom_loads = 1;
    Test_Check(inbox_task(path) == 0 && mods_stub.installs == 1, "a failed ROM of the game stops no mod");
    Test_Check(extract_start.screen.rom_slots == 2u && mods_stub.rows_at_start == 1u && extract_start.screen.rom_count == 2u,
               "the ROM of the game comes first");
    Test_Check(mods_stub.start < 0.5f * SYS_EXTRACT_PREWARM_FROM + 1e-6f && mods_stub.half > mods_stub.start,
               "each ROM fills its part of the bar");
    Test_Check(extract_start.installed && drawn.bars == 0, "the mod is installed");
    extract_finish(false);

    /* A cartridge that a mod is made from stays in the inbox and takes one place. */
    stub_rom_loads = -1;
    mods_start(step, "kept", (ModsStub){.count = 1}, path);
    roms_file(path, "turok.z64");
    Test_Check(startup_font_from_pack(whole) && inbox_task(path) == 0, "a start with the cartridge of a mod");
    Test_Check(edge_exists(path, "roms/turok.z64"), "the cartridge stays");
    Test_Check(extract_start.screen.rom_slots == 1u && extract_start.screen.rom_count == 1u, "one place for one ROM");
    extract_finish(false);

    /* A long look shows on the screen, which then goes on with the places of the ROMs, or to the prewarm with none. */
    mods_start(step, "slow", (ModsStub){.count = 2, .slow = true}, path);
    Test_Check(inbox_task(path) == 0 && drawn.bars == 0 && drawn.swaps == 1, "one screen from the look to the prewarm");
    const float looked = 0.5f * SYS_EXTRACT_SCAN_TO;
    Test_Check(extract_start.screen.rom_slots == 2u &&
                   fabsf(mods_stub.half - looked - 0.25f * (SYS_EXTRACT_PREWARM_FROM - looked)) < 1e-6f,
               "the install fills the bar from where the look ended");
    extract_finish(false);
    mods_start(step, "slow", (ModsStub){.slow = true}, path);
    Test_Check(inbox_task(path) == 0 && drawn.bars == 0 && extract_start.open && !extract_start.installed,
               "a long look that finds nothing keeps its screen");
    Test_Check(fabsf(extract_start.screen.fraction - SYS_EXTRACT_PREWARM_FROM) < 1e-6f, "and the prewarm fills the rest");
    extract_finish(true);
    Test_Check(!extract_start.open && !UI_UnpackHoldActive(), "with nothing installed there is no press");

    /* Every mod is refused, and a folder cannot be read: the start goes on. */
    mods_start(step, "refused", (ModsStub){.count = 1, .refused = 1}, path);
    Test_Check(inbox_task(path) == 0 && mods_stub.installs == 1 && !extract_start.installed,
               "a refused mod leaves a start that plays");
    extract_finish(true);
    Test_Check(!UI_UnpackHoldActive(), "and asks for no press");
    mods_start(step, "unread", (ModsStub){.count = 1, .scan_status = MOA_MODS_FAILED}, path);
    Test_Check(inbox_task(path) == 0 && mods_stub.installs == 0 && !extract_start.open, "a look that fails installs nothing");

    /* Without a game that plays the mods wait for it. */
    stub_assets_ok = false;
    mods_start(step, "first", (ModsStub){.count = 1}, path);
    Test_Check(inbox_task(path) == EXIT_USER && mods_stub.installs == 0, "no mod is installed before the game");

    /* A start that installed a mod alone holds its finished screen for the press, as one that extracted a ROM does. */
    stub_assets_ok = true;
    mods_start(step, "press", (ModsStub){.count = 1}, path);
    Test_Check(inbox_task(path) == 0, "a start with one mod");
    extract_finish(true);
    Test_Check(extract_start.screen.phase == MOTECH_EXTRACT_COMPLETE && UI_UnpackHoldActive(), "the screen waits for the press");
    mods_stub = (ModsStub){0};
    Sys_VideoSetBootFont(nullptr);
    Sys_BootFontRelease();
    return 0;
}

/* A user folder below the one of the step, which the start uses. */
static void integrity_user(const Step *step, const char *name, char path[EDGE_PATH]) {
    edge_path(path, EDGE_PATH, step->user, name);
    Test_Check(!inst_user_prepare_game(path, inst_game.game_id), "the user folder");
    drawn = (Drawn){0};
    stub_prompts = stub_presses = 0;
}

/* Whether the last picture has a line. The menu font holds capitals alone. */
static bool shows(const char *text) {
    for (size_t i = 0; i < drawn.last.line_count; ++i)
        if (!SDL_strcasecmp(drawn.last.lines[i].text, text))
            return true;
    return false;
}

/* The pack of a mod whose manifest lists a file that it lacks. */
static void broken_mod(const char *user) {
    static const char listed[] = "{\"files\":{\"models/turok1/a.glb\":{}}}";
    char folder[EDGE_PATH], path[EDGE_PATH], err[256] = "";
    edge_path(folder, sizeof folder, user, "packs/turok1");
    edge_mkdirs(folder);
    edge_path(path, sizeof path, folder, "turok1.rompack");
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    Test_Check(writer && !inst_zip_writer_add(writer, "data/turok1/extract-manifest.json", listed, strlen(listed)) &&
                   !inst_zip_writer_finish(writer, err, sizeof err),
               err);
}

/* What a start shows and asks when a pack is whole, lost or broken. */
static int integrity_step(void *context) {
    static const char *const level[] = {"levels/0007/level.json"};
    const Step *step = context;
    char path[EDGE_PATH], pack_file[INST_PATH], font[EDGE_PATH];
    Test_Check(!setenv("DISPLAY", ":0", 1), "environment");

    integrity_user(step, "never", path);
    Test_Check(inbox_task(path) == EXIT_USER && stub_prompts == 1 && stub_presses == 0, "a first start opens the ROM picker");

    integrity_user(step, "had", path);
    pack_made(path, "us-rev1", PACK_US_REV1, nullptr, level, 1);
    Test_Check(inbox_task(path) == 0 && drawn.frames == 0 && drawn.bars > 0, "a whole pack boots with no ROM and no question");
    Test_Check(edge_exists(path, "config/packs/ragewars/us-rev1.files"), "the config records it");
    Test_Check(edge_exists(path, "config/installs/ragewars.us-rev1.install"), "and ADD CONTENT knows it as installed");

    integrity_user(step, "had", path);
    pack_made(path, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    Test_Check(inbox_task(path) == EXIT_USER && stub_presses == 1 && stub_prompts == 0, "a lost file ends the start at a press");
    Test_Check(shows("Failed Turok Rage Wars: 1 file missing") && shows("us-rev1.pk3/levels/0007/level.json") &&
                   shows("No ROM found: NUS-NRWE-USA v1.1") && shows("Stopped. Turok Rage Wars is required to play") &&
                   shows("Press any button to exit"),
               "the screen names the file, the ROM and the exit");
    Test_Check(extract_start.screen.phase == MOTECH_EXTRACT_DISMISSED && !extract_start.open, "the press takes the screen away");

    /* The ROM brings it back on the same screen, and stays. */
    integrity_user(step, "had", path);
    roms_file(path, "dump.z64");
    stub_rom_loads = 100;
    Test_Check(inbox_task(path) == EXIT_USER && shows("Failed NUS-NRWE-USA"), "an extraction that fails repairs nothing");
    integrity_user(step, "had", path);
    stub_extract_user = path;
    Test_Check(inbox_task(path) == 0 && stub_presses == 0 && extract_start.installed, "the ROM repairs the pack");
    Test_Check(shows("Turok Rage Wars: 1 file missing") && shows("Extracting NUS-NRWE-USA") && shows("Kept NUS-NRWE-USA v1.1"),
               "the screen tells the fault, the extraction and the ROM that stays");
    Test_Check(edge_exists(path, "roms/dump.z64"), "the ROM stays");
    extract_finish(false);
    stub_extract_user = nullptr;
    stub_rom_loads = -1;

    integrity_user(step, "gone", path);
    pack_made(path, "us-rev1", PACK_US_REV1, nullptr, level, 1);
    Test_Check(inbox_task(path) == 0, "a whole pack");
    pack_made_path(pack_file, path, "us-rev1");
    Test_Check(!unlink(pack_file), "the pack goes");
    Test_Check(inbox_task(path) == EXIT_USER && stub_presses == 1 && stub_prompts == 0 && shows("Failed Turok Rage Wars: pack missing"),
               "a lost pack is no first start");
    Test_Check(!setenv("DISPLAY", "", 1) && !unsetenv("DISPLAY"), "environment");
    Test_Check(inbox_task(path) == EXIT_USER && stub_presses == 1, "a run with no screen waits for no press");

    /* A broken optional pack: the game starts without what it lacks, after a press. */
    font_pack(font, "integrity.pk3", true);
    Test_Check(startup_font_from_pack(font), "the menu font");
    integrity_user(step, "mod", path);
    pack_made(path, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    broken_mod(path);
    Test_Check(inbox_task(path) == 0 && stub_presses == 0 && extract_start.open, "a broken optional pack leaves a start that plays");
    extract_finish(true);
    Test_Check(shows("Failed Turok 1: 1 file missing") && shows("models/turok1/a.glb") &&
                   shows("No ROM found: Turok 1") && shows("Starts without Turok 1") &&
                   shows("Press any button to continue"),
               "the screen names it and goes on");
    Test_Check(UI_UnpackHoldActive() && extract_start.screen.phase == MOTECH_EXTRACT_COMPLETE, "and waits for the press");

    /* One that holds every file and that the game refuses as it mounts it. */
    drawn = (Drawn){0};
    startup_packs = (StartupPacks){0};
    startup_packs.results[INST_PACK_GTASA] = (MoTechPackResult){.state = MOTECH_PACK_READY};
    packs_mounted(&startup_packs);
    extract_finish(true);
    Test_Check(shows("Failed San Andreas: 1 file corrupt") && shows("packs/gtasa/gtasa.rompack") &&
                   shows("Press any button to continue"),
               "a pack that the game refused is named too");
    Sys_VideoSetBootFont(nullptr);
    Sys_BootFontRelease();
    return 0;
}

/* Which user folder wins: --user-dir, RECOMPLAUNCHER_DATA, portable.txt, then XDG_DATA_HOME. */
static int folders_step(void *context) {
    const Step *step = context;
    char data[EDGE_PATH], standard[EDGE_PATH], program_dir[EDGE_PATH], portable[EDGE_PATH], launcher[EDGE_PATH],
        chosen[EDGE_PATH];
    edge_path(data, sizeof data, step->user, "xdg");
    edge_path(standard, sizeof standard, data, "monkeywars");
    edge_path(program_dir, sizeof program_dir, step->user, "program");
    edge_path(portable, sizeof portable, program_dir, "user");
    edge_path(launcher, sizeof launcher, step->user, "launcher");
    edge_path(chosen, sizeof chosen, step->user, "chosen");
    edge_mkdirs(program_dir);
    Test_Check(!setenv("XDG_DATA_HOME", data, 1), "environment");

    expect_user((SysOptions){0}, program_dir, standard, "the standard folder");
    edge_write(program_dir, "portable.txt", "");
    expect_user((SysOptions){0}, program_dir, portable, "portable.txt beats XDG");
    Test_Check(!setenv("RECOMPLAUNCHER_DATA", launcher, 1), "environment");
    expect_user((SysOptions){0}, program_dir, launcher, "RECOMPLAUNCHER_DATA beats portable.txt");
    expect_user((SysOptions){.user_dir = chosen}, program_dir, chosen, "--user-dir beats the launcher");
    expect_user((SysOptions){.portable = true}, program_dir, portable, "--portable beats the launcher");
    Test_Check(!unsetenv("RECOMPLAUNCHER_DATA"), "environment");

    /* A portable zip unpacked over an earlier release: its root pak and shader archive are carried over on the start. */
    edge_write(portable, "controller-pak.mpk", "marked card");
    edge_write(program_dir, "fast3d-shaders.o2r", "old shaders");
    expect_user((SysOptions){.user_dir = chosen}, program_dir, chosen, "--user-dir is no portable start");
    Test_Check(edge_exists(portable, "controller-pak.mpk") && edge_exists(program_dir, "fast3d-shaders.o2r"),
               "and leaves the portable folder alone");
    expect_user((SysOptions){0}, program_dir, portable, "a portable start over an earlier release");
    Test_Check(!edge_exists(portable, "controller-pak.mpk") && !edge_exists(program_dir, "fast3d-shaders.o2r"),
               "the root pak and the shader archive are gone");
    char pak[EDGE_PATH], held[32] = "";
    edge_path(pak, sizeof pak, portable, "saves/controller-pak-1.mpk");
    FILE *file = fopen(pak, "rb");
    Test_Check(file && fread(held, 1, sizeof held - 1, file) == strlen("marked card") && !fclose(file) &&
                   !strcmp(held, "marked card"),
               "the marked card is the saved pak");
    return 0;
}

static uint64_t stub_level_loads, stub_models_made, stub_looks_made;
static R_RenderStats stub_stats;
static int stub_loads_noted;
EDGE_STUB(uint64_t, Scene_LevelLoads, void) {
    return stub_level_loads;
}
EDGE_STUB(uint64_t, R_ModelsMade, void) {
    return stub_models_made;
}
EDGE_STUB(uint64_t, Fighter_LooksMade, void) {
    return stub_looks_made;
}
EDGE_STUB(bool, Sys_GetRenderStats, R_RenderStats *stats) {
    *stats = stub_stats;
    return true;
}
EDGE_STUB(void, Sys_PlayClockLoaded, void) {
    stub_loads_noted++;
}

/* A picture that loaded a level, as a flyover and the arena bay do, a model, or a texture or a pipeline, as the first look
 * at a fighter does, tells the clock of the engine once. Any other picture tells it nothing. */
static int loads_step(void *context) {
    (void)context;
    Test_Check(play_config().clock == Sys_PlaySeconds, "the engine runs on the clock that leaves loads out");
    frame_picture(0);
    Test_Check(stub_loads_noted == 0, "a picture that loaded nothing");
    stub_level_loads = 1;
    frame_picture(0);
    Test_Check(stub_loads_noted == 1, "a picture that loaded a level");
    frame_picture(1);
    Test_Check(stub_loads_noted == 1, "the picture after it");
    stub_models_made = 3;
    frame_picture(0);
    frame_picture(0);
    Test_Check(stub_loads_noted == 2, "a picture that loaded models counts once");
    stub_stats.textures_made = 7;
    frame_picture(0);
    frame_picture(0);
    Test_Check(stub_loads_noted == 3, "a picture that sent textures to the GPU");
    stub_stats.pipelines_made = 1;
    frame_picture(0);
    stub_stats.frames_drawn = 9;
    frame_picture(0);
    Test_Check(stub_loads_noted == 4, "a picture that made a pipeline, and not one that only drew");
    stub_looks_made = 1;
    frame_picture(0);
    frame_picture(0);
    Test_Check(stub_loads_noted == 5, "a picture that made a pack fighter ready");
    return 0;
}

/* Refusals of the live platform calls, and the unknown live state that ends the frame loop. */
static int live_step(void *context) {
    (void)context;
    char error[256] = "";
    Test_Check(!live_brightness(nullptr, -1, error, sizeof error) &&
                   !live_brightness(nullptr, 101, error, sizeof error),
               "brightness out of range");
    Test_Check(!live_texture_filter(nullptr, 3, error, sizeof error), "no such texture filter");
    Test_Check(menu_cue_play(3703) == MOTECH_OK, "a cue with no audio output is silent");

    /* MOTECH_TABLE_HEADER, written out with an unsigned shift count. */
    const MoTechEngineConfig config = {
        .table = {(uint32_t)sizeof(MoTechEngineConfig), MOTECH_ABI_MAJOR << 16u | MOTECH_ABI_MINOR},
        .tick_rate = SYS_ENGINE_TICK_RATE,
        .fs = motech_fs_host()};
    engine = motech_engine_create(&config);
    Test_Check(engine && register_all_cvars(motech_engine_cvars(engine)), "engine");
    Test_Check(live_reconcile(nullptr) == MOTECH_OK, "nothing dirty reconciles");
    stub_reconcile_fails = true;
    Sys_FrameReconcileSet(live_reconcile, nullptr);
    Test_Check(Sys_FrameRun(engine) == MOTECH_ERR_UNSUPPORTED,
               "an unknown live state ends the loop");
    Sys_FrameReconcileSet(nullptr, nullptr);
    motech_engine_destroy(engine);
    engine = nullptr;
    return 0;
}

static void step(int (*scenario)(void *), const char *name) {
    const char *user = user_folder(name);
    char file[EDGE_PATH];
    edge_write(edge_root, "dump.z64", "not a cartridge");
    edge_path(file, sizeof file, edge_root, "dump.z64");
    Step context = {.user = user, .file = file};
    /* Each step starts with every stub off. */
    stub_rom_loads = -1;
    stub_pack_verified = stub_assets_ok = stub_frame_open = stub_reconcile_fails = false;
    stub_notices = 0;
    stub_prompt_pick = nullptr;
    stub_prompt_fails = false;
    const int code = edge_run(scenario, &context, 0xA5, output, sizeof output);
    if (code) {
        (void)fprintf(stderr, "%s", output);
        Test_Check(false, name);
    }
}

/* ---- Scripts against the match commands ---- */

static Com_MatchSpec demo_spec;

static bool demo_start(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    (void)context, (void)error, (void)capacity;
    demo_spec = *spec;
    return true;
}

/* autoexec.cfg and +exec set the match the +demo copies, and a +set wins over autoexec.cfg. */
static int scripts_step(void *context) {
    const Step *scenario = context;
    const MoTechEngineConfig config = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = SYS_ENGINE_TICK_RATE,
                                       .fs = motech_fs_host()};
    engine = motech_engine_create(&config);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Text(config_dir, sizeof config_dir, "%s", scenario->user);
    motech_console_set_reader(motech_engine_console(engine), script_read, config_dir);
    edge_write(config_dir, "autoexec.cfg", "fraglimit 20\nset com_hangSeconds 7\nset g_badgeSeed 5\n");
    edge_write(config_dir, "match.cfg", "skill 4\n");
    Test_Check(register_all_cvars(cvars), "cvars");

    const Com_AwardStore awards = {award_present, award_get, award_set};
    const SysCheatOps cheats = {CHEAT_COUNT, Cheat_IsOn, Cheat_Set, Cheat_Need, Cheat_Total, Cheat_Locked,
                                Cheat_UnlockAll};
    const SysCommandHooks hooks = {.start_match = demo_start, .awards = &awards, .cheats = &cheats};
    const SysOptions options = {.demo = true,
                                .items = {{.name = SYS_CVAR_HANG_SECONDS, .value = "9"},
                                          {.exec = true, .name = "match.cfg"}},
                                .item_count = 2};
    char error[256] = "";
    int hang = 0, seed = 0;
    Test_Check(Sys_OptionsSet(engine, &options, error, sizeof error) &&
                   !Sys_CvarInt(cvars, SYS_CVAR_HANG_SECONDS, &hang) && hang == 9,
               "+set applies before the commands register");
    Test_Check(commands_start(&options, &hooks) == 0, "the commands, the scripts and the demo start");
    Test_Check(demo_spec.frag_limit == 20, "autoexec.cfg sets the frag limit of the demo");
    Test_Check(demo_spec.difficulty == 4, "+exec sets the skill of the demo");
    Test_Check(!Sys_CvarInt(cvars, SYS_CVAR_BADGE_SEED, &seed) && seed == 5, "autoexec.cfg sets cvars");
    Test_Check(!Sys_CvarInt(cvars, SYS_CVAR_HANG_SECONDS, &hang) && hang == 9, "+set wins over autoexec.cfg");

    Sys_CommandsUnregister(engine);
    Sys_OptionsRelease(cvars);
    motech_engine_destroy(engine);
    engine = nullptr;
    return 0;
}

/* ---- r_smp ---- */

static bool smp_render_frame(const R_CommandList *commands) {
    return R_Validate(commands);
}

static bool smp_present_frame(void) {
    return true;
}

static bool smp_capture_frame(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb, (void)width, (void)height;
    return false;
}

static void smp_free_frame(unsigned char *rgb) {
    (void)rgb;
}

static bool smp_target_size(uint32_t *width, uint32_t *height) {
    *width = *height = 64;
    return true;
}

static bool smp_keep_textures(const R_Mesh *resources, size_t keep) {
    (void)resources, (void)keep;
    return true;
}

static bool smp_size_target(uint32_t width, uint32_t height) {
    (void)width, (void)height;
    return true;
}

/* The teardown of a run that drew with r_smp 1 joins the render thread: one left for SDL_Quit is reported as leaked. */
static int smp_step(void *context) {
    const Step *scenario = context;
    const MoTechEngineConfig config = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = SYS_ENGINE_TICK_RATE,
                                       .fs = motech_fs_host()};
    engine = motech_engine_create(&config);
    Test_Check(engine && register_all_cvars(motech_engine_cvars(engine)), "engine");
    Test_Text(config_dir, sizeof config_dir, "%s", scenario->user);
    const R_HostSys platform = {.present = smp_present_frame,
                                .capture_to_memory = smp_capture_frame,
                                .free_capture = smp_free_frame,
                                .render_target_size = smp_target_size,
                                .update_resources = smp_keep_textures,
                                .render = smp_render_frame,
                                .set_render_size = smp_size_target};
    Test_Check(R_PluginBind(&platform, true) == MOTECH_OK && R_PluginSmp(), "the render thread runs");
    Test_Check(engine_teardown(false, false, 0) == 0, "the run ends clean");
    Test_Check(!R_PluginSmp(), "the teardown stops the render thread");
    return 0;
}

/* ---- Determinism ---- */

static void erase_root(char *text) {
    const size_t length = strlen(edge_root);
    for (char *at; (at = strstr(text, edge_root)) != nullptr;) {
        *at = '$';
        memmove(at + 1, at + length, strlen(at + length) + 1);
    }
}

/* Blanks the clock of each startup line: two runs may fall on different seconds. */
static void erase_start_times(char *text) {
    const size_t stamp = strlen("0000-00-00T00:00:00Z");
    for (char *at = text; (at = strstr(at, " starting, checking")) != nullptr; ++at) {
        Test_Check((size_t)(at - text) >= stamp, "the startup line carries a time");
        memset(at - stamp, '#', stamp);
    }
}

/* Exit code, everything said and what the inbox holds, of the same runs on a fresh folder. */
static uint64_t digest(int pattern) {
    const char *user = user_folder("determinism");
    char rom[EDGE_PATH];
    edge_write(edge_root, "junk.z64", "not a cartridge");
    edge_path(rom, sizeof rom, edge_root, "junk.z64");
    const Program runs[] = {
        ARGS("--user-dir", user),
        ARGS("--user-dir", user, "--rom", rom),
        ARGS("--bogus"),
    };
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; ++i) {
        Program p = runs[i];
        const int code = edge_run(program, &p, pattern, output, sizeof output);
        erase_root(output);
        erase_start_times(output);
        hash = edge_hash(hash, &code, sizeof code);
        hash = edge_hash(hash, output, strlen(output));
    }
    const unsigned char left =
        (unsigned char)(edge_exists(user, "roms/junk.z64") + 2 * edge_exists(user, "games"));
    hash = edge_hash(hash, &left, 1);
    char command[EDGE_PATH];
    edge_path(command, sizeof command, edge_root, "determinism");
    Test_Check(!edge_remove_tree(command), "fresh folder");
    return hash;
}

static void determinism(void) {
    Test_Check(digest(0xA5) == digest(0x5A), "poisoned fresh runs end the same way");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "one group name");
    edge_begin();
    /* Decodes the installer icon once, here, ahead of the first run that counts descriptors. */
    (void)inst_shimmy_game();
    if (!strcmp(argv[1], "cli")) {
        command_line();
    } else if (!strcmp(argv[1], "rom")) {
        rom_argument();
    } else if (!strcmp(argv[1], "packs")) {
        pack_states();
    } else if (!strcmp(argv[1], "engine")) {
        window_start();
        missing_mod();
        rejected_mod();
    } else if (!strcmp(argv[1], "task")) {
        task_start();
        first_run_left();
    } else if (!strcmp(argv[1], "steps")) {
        step(assets_step, "assets");
        step(import_step, "import");
        step(bar_step, "bar");
        step(live_step, "live");
        step(loads_step, "loads");
        step(folders_step, "folders");
    } else if (!strcmp(argv[1], "scripts")) {
        step(scripts_step, "scripts");
    } else if (!strcmp(argv[1], "inbox")) {
        step(inbox_step, "inbox");
    } else if (!strcmp(argv[1], "steady")) {
        step(steady_step, "steady");
    } else if (!strcmp(argv[1], "smp")) {
        step(smp_step, "smp");
        Test_Check(!strstr(output, "Leaked"), "SDL_Quit finds no thread left");
    } else if (!strcmp(argv[1], "mods")) {
        step(mods_step, "mods");
    } else if (!strcmp(argv[1], "integrity")) {
        step(integrity_step, "integrity");
    } else if (!strcmp(argv[1], "determinism")) {
        determinism();
    } else {
        Test_Check(false, "a known group name");
    }
    edge_cleanup();
    return 0;
}
