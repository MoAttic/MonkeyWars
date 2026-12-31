/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Runs monkeywars_server on a generated pack. The pack passes the check of the shipped
 * program and holds no byte of a cartridge: the sections of the world are empty tables or zeros and
 * every picture is one pixel. The server must refuse a folder without a pack, come up, count ticks,
 * answer commands, take a weapon of an additive pack by its name, outlive the end of its input and
 * end well on quit, SIGTERM and SIGINT.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "assets/tests/pack_weapon_fixture.h"
#include "motech/fs.h"
#include "motech/status.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_format.h"
#include "test_check.h"

/** The pack version the check of inst_assets.c asks of this dump. */
#define DUMP "us-rev1"
#define PACK_VERSION "ragewars-us-rev1-recipe-3"

enum {
    ANSWER_MS = 30000,
    PAUSE_MS = 50,
    EXIT_USAGE = 2,
    EXIT_NO_PACK = 3,
    WANTED_TICKS = 30,
    MOST_TICKS = 1200
};

/** The entries the check asks for beside the world sections. */
static const char *const media[] = {
    "data/catalog.json",       "data/audio/cues.json",        "audio/music/0052.mid",
    "data/music/0052.json",    "data/ui/buttons/atlas.json", "data/ui/buttons/cap-metrics.json",  "data/ui_menu_font.bin",
    "data/ui_prompt_font.bin", "data/ui_hud_font_widths.bin", "textures/world/index.txt",
};
static const char *const pictures[] = {
    "textures/ui/0000.png",
    "fonts/menu_font.png",
    "fonts/prompt_font.png",
    "fonts/hud_font.png",
    "textures/ui/focus_bar.png",
    "textures/ui/cursor.png",
    "textures/ui/cursor_hover.png",
    "textures/ui/cursor_tekbow.png",
    "textures/ui/cursor_tekbow_hover.png",
    "textures/ui/logo.png",
    "textures/ui/rock.png",
    "textures/ui/rock_inset.png",
    "textures/ui/whoosh_00.png",
};
/** The root sections of the world (Cache_RootSectionName) that may be empty. */
static const char *const sections[] = {
    "objects_index",
    "scene_geometry",
    "object_types",
    "textures_index",
    "levels_index",
    "section_06",
    "section_07",
    "warp_dests",
    "binaries_index",
    "object_types_extra",
    "particle_swooshes",
    "section_12",
    "curves",
    "rumble_labels",
    "section_15",
    "sprites_index",
    "section_17",
    "link_group_types",
    "bloodlust_levels_index",
};

/** One run of the server. */
typedef struct Server {
    pid_t pid;
    int input;
    int output;
    size_t length;
    char text[65536];
} Server;

static const char *program;
static char packed_user[1024], empty_user[1024];

/**
 * Adds one entry to the pack.
 * @param pack The pack.
 * @param name Path of the entry.
 * @param data Its bytes.
 * @param size Their number.
 */
static void add(InstZipWriter *pack, const char *name, const void *data, size_t size) {
    Test_Check(inst_zip_writer_add(pack, name, data, size) == 0, name);
}

/**
 * Adds one root section of the world.
 * @param pack The pack.
 * @param name Name of the section.
 * @param data Its bytes.
 * @param size Their number.
 */
static void add_section(InstZipWriter *pack, const char *name, const void *data, size_t size) {
    char path[128];
    Com_Text(path, sizeof path, "data/world/%s.bin", name);
    add(pack, path, data, size);
}

/**
 * Adds the root sections. A section is a table: its count, the offset of each entry and its size.
 * @param pack The pack.
 */
static void add_world(InstZipWriter *pack) {
    static const uint32_t empty[] = {0, 8};
    for (size_t i = 0; i < sizeof sections / sizeof sections[0]; ++i)
        add_section(pack, sections[i], empty, sizeof empty);

    /* One particle effect: an empty pool, its key and a template of 60 bytes that names nothing. */
    enum { POOL = 24, KEYS = 24, TEMPLATES = 40, END = 112, TEMPLATE_BYTES = 60, UNUSED_KEY = 1 };
    uint32_t effects[END / 4];
    memset(effects, 0xff, sizeof effects);
    const uint32_t directory[] = {3, POOL,       KEYS, TEMPLATES,      END, 0, 4,
                                  1, UNUSED_KEY, 0,    TEMPLATE_BYTES, 1};
    memcpy(effects, directory, sizeof directory);
    add_section(pack, "particle_effects", effects, sizeof effects);

    /* The one entry of the cinemas is a directory with no cinema in it. */
    static const uint32_t cinemas[] = {1, 16, 24, 0, 0, 8};
    add_section(pack, "cinemas_index", cinemas, sizeof cinemas);

    /* A pair of settings for each of the 22 weapons, all of them the same zeros. */
    enum { SETTINGS = 44, HEAD = (SETTINGS + 2) * 4, SETTINGS_END = 512 };
    uint32_t weapons[SETTINGS_END / 4] = {SETTINGS};
    for (int i = 0; i < SETTINGS; ++i)
        weapons[1 + i] = HEAD;
    weapons[1 + SETTINGS] = SETTINGS_END;
    add_section(pack, "bloodlust_weapon_data", weapons, sizeof weapons);
}

/**
 * Adds level 0, which stands behind the menus. It has no wall, no actor and no waypoint.
 * @param pack The pack.
 */
static void add_level(InstZipWriter *pack) {
    static const char json[] =
        "{\"id\": 0, \"sections\": [\"level_info\", \"collision\", \"level_paths\", "
        "\"animated_instances\", \"grid_bounds\", \"scene_index\", \"sky_layers\", "
        "\"actor_links\", \"section_08\", \"nav_points\", \"nav_links\", \"nav_vision\", "
        "\"visibility\"]}";
    add(pack, "levels/0000/level.json", json, sizeof json - 1);
    /* A table of records with a count of 0, and the settings of a level without light. */
    static const char *const flat[] = {"level_info",  "level_paths", "animated_instances",
                                       "grid_bounds", "scene_index", "sky_layers",
                                       "nav_points",  "nav_links",   "nav_vision"};
    static const uint32_t zeros[256];
    char path[128];
    for (size_t i = 0; i < sizeof flat / sizeof flat[0]; ++i) {
        Com_Text(path, sizeof path, "levels/0000/%s.bin", flat[i]);
        add(pack, path, zeros, sizeof zeros);
    }
    /* Four tables with a count of 0. */
    static const uint32_t four[70] = {4, 24, 88, 152, 216, sizeof four};
    static const char *const grouped[] = {"collision", "actor_links", "visibility"};
    for (size_t i = 0; i < sizeof grouped / sizeof grouped[0]; ++i) {
        Com_Text(path, sizeof path, "levels/0000/%s.bin", grouped[i]);
        add(pack, path, four, sizeof four);
    }
    add(pack, "levels/0000/section_08.bin", "EMPTY", 5);
}

/** Writes the pack of the packed user folder. */
static void write_pack(void) {
    const InstDump *dump = inst_dump_by_id(&inst_game, DUMP);
    Test_Check(dump != nullptr, "the dump of the pack is known");
    char path[1200], error[256] = "";
    Com_Text(path, sizeof path, "%s/games/%s", packed_user, inst_game.game_id);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, "the pack folder");
    Com_Text(path, sizeof path, "%s/games/%s/" DUMP ".pk3", packed_user, inst_game.game_id);
    InstZipWriter *pack = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(pack != nullptr, error);

    InstManifest manifest = {.format = INST_FORMAT};
    Com_Text(manifest.game, sizeof manifest.game, "%s", inst_game.game_id);
    Com_Text(manifest.dump, sizeof manifest.dump, "%s", dump->id);
    Com_Text(manifest.dump_sha256, sizeof manifest.dump_sha256, "%s", dump->sha256);
    Com_Text(manifest.source_order, sizeof manifest.source_order, "z64");
    Com_Text(manifest.extracted, sizeof manifest.extracted, PACK_VERSION " generated by a test");
    size_t length = 0;
    char *text = inst_manifest_text(&manifest, &length);
    Test_Check(text != nullptr, "the pack index");
    add(pack, INST_PACK_FILE, text, length);
    free(text);

    for (size_t i = 0; i < sizeof media / sizeof media[0]; ++i)
        add(pack, media[i], "{}", 2);
    uint8_t pixel[4] = {0, 0, 0, 255};
    const InstPng picture = {.width = 1,
                             .height = 1,
                             .depth = 8,
                             .type = INST_PNG_RGBA,
                             .rows = pixel,
                             .stride = sizeof pixel};
    size_t png_size = 0;
    uint8_t *png = nullptr;
    Test_Check(inst_png_write(&picture, &png, &png_size) == 0, "a picture of one pixel");
    for (size_t i = 0; i < sizeof pictures / sizeof pictures[0]; ++i)
        add(pack, pictures[i], png, png_size);
    free(png);
    add_world(pack);
    add_level(pack);
    Test_Check(inst_zip_writer_finish(pack, error, sizeof error) == 0, error);
}

/**
 * Starts the server with pipes on its input and output.
 * @param server Receives the run.
 * @param arguments Its arguments, ended by a null.
 */
static void start(Server *server, const char *const *arguments) {
    int input[2], output[2];
    *server = (Server){0};
    Test_Check(pipe2(input, O_CLOEXEC) == 0 && pipe2(output, O_CLOEXEC) == 0,
               "the pipes of the server");
    server->pid = fork();
    Test_Check(server->pid >= 0, "the server forks");
    if (server->pid == 0) {
        if (dup2(input[0], STDIN_FILENO) >= 0 && dup2(output[1], STDOUT_FILENO) >= 0 &&
            dup2(output[1], STDERR_FILENO) >= 0)
            (void)execv(program, (char *const *)(uintptr_t)arguments);
        _exit(127);
    }
    (void)close(input[0]);
    (void)close(output[1]);
    server->input = input[1];
    server->output = output[0];
}

/**
 * Reads what the server wrote.
 * @param server The run.
 * @param milliseconds The longest wait for more.
 * @return False when nothing came or the output ended.
 */
static bool more(Server *server, int milliseconds) {
    struct pollfd ready = {.fd = server->output, .events = POLLIN};
    int count;
    do
        count = poll(&ready, 1, milliseconds);
    while (count < 0 && errno == EINTR);
    if (count <= 0)
        return false;
    Test_Check(server->length + 1 < sizeof server->text, "the output fits");
    const ssize_t got = read(server->output, server->text + server->length,
                             sizeof server->text - 1 - server->length);
    if (got <= 0)
        return false;
    server->length += (size_t)got;
    server->text[server->length] = '\0';
    return true;
}

/**
 * Stops the test with the output of the server.
 * @param server The run.
 * @param what What failed.
 */
[[noreturn]] static void give_up(const Server *server, const char *what) {
    (void)fprintf(stderr, "FAIL: %s\n--- the server wrote ---\n%s\n", what, server->text);
    (void)kill(server->pid, SIGKILL);
    exit(EXIT_FAILURE);
}

/**
 * Waits until the server wrote a text and forgets everything up to its end.
 * @param server The run.
 * @param text The text.
 */
static void expect(Server *server, const char *text) {
    for (;;) {
        char *at = strstr(server->text, text);
        if (at) {
            at += strlen(text);
            server->length = strlen(at);
            memmove(server->text, at, server->length + 1);
            return;
        }
        if (!more(server, ANSWER_MS))
            give_up(server, text);
    }
}

/**
 * Types a command.
 * @param server The run.
 * @param line The command with its line end.
 */
static void type(const Server *server, const char *line) {
    if (write(server->input, line, strlen(line)) != (ssize_t)strlen(line))
        give_up(server, "the server takes a command");
}

/**
 * Waits for the end of the server.
 * @param server The run.
 * @param code The exit code it must end with.
 */
static void expect_exit(Server *server, int code) {
    while (more(server, ANSWER_MS)) {
    }
    int status = 0;
    if (waitpid(server->pid, &status, 0) != server->pid || !WIFEXITED(status) ||
        WEXITSTATUS(status) != code) {
        (void)fprintf(stderr, "exit %d, signal %d, wanted exit %d\n",
                      WIFEXITED(status) ? WEXITSTATUS(status) : -1,
                      WIFSIGNALED(status) ? WTERMSIG(status) : 0, code);
        give_up(server, "the server ends with its code");
    }
    (void)close(server->input);
    (void)close(server->output);
}

/**
 * Asks for the tick the server is at.
 * @param server The run.
 * @return The tick.
 */
static unsigned long long tick_of(Server *server) {
    type(server, "status\n");
    expect(server, "status: tick ");
    while (!strchr(server->text, '\n'))
        if (!more(server, ANSWER_MS))
            give_up(server, "a whole status line");
    (void)printf("status: tick %.*s\n", (int)strcspn(server->text, "\n"), server->text);
    return strtoull(server->text, nullptr, 10);
}

/** Runs that must end before the simulation starts. */
static void check_refusals(void) {
    static Server server;
    start(&server, (const char *const[]){program, nullptr});
    expect(&server, "usage: monkeywars_server --user-dir PATH");
    expect_exit(&server, EXIT_USAGE);
    start(&server, (const char *const[]){program, "--user-dir", empty_user, nullptr});
    expect(&server, "server: no game pack to run in");
    expect_exit(&server, EXIT_NO_PACK);
    start(&server, (const char *const[]){program, "--user-dir", packed_user, "+set",
                                         "no_such_variable", "1", nullptr});
    expect(&server, "no_such_variable");
    expect_exit(&server, EXIT_USAGE);
}

/** A run by commands: it comes up, its ticks go on, it answers and quits. */
static void check_commands(void) {
    static Server server;
    start(&server, (const char *const[]){program, "--user-dir", packed_user, nullptr});
    expect(&server, "server: up, 60 ticks a second");
    unsigned long long tick = tick_of(&server);
    /* The skipped intro ends on the main menu, where the frontend takes a queued match. */
    while (tick < WANTED_TICKS || !strstr(server.text, "screen Main menu, match none")) {
        (void)more(&server, PAUSE_MS);
        const unsigned long long later = tick_of(&server);
        if (later < tick || later > MOST_TICKS)
            give_up(&server, "the ticks go on and reach the main menu");
        tick = later;
    }
    type(&server, "trial 1\n");
    expect(&server, "a dedicated server has no player for a trial");
    type(&server, "view_next\n");
    expect(&server, "a dedicated server has no view");
    type(&server, "endmatch\n");
    expect(&server, "no match is in play");
    type(&server, "quit\n");
    expect(&server, "server: down after ");
    if (strtoull(server.text, nullptr, 10) < tick)
        give_up(&server, "the last count is no smaller");
    expect_exit(&server, EXIT_SUCCESS);
}

/**
 * A run whose input ends at once. It goes on and ends on a signal.
 * @param number The signal.
 */
static void check_signal(int number) {
    static Server server;
    start(&server, (const char *const[]){program, "--user-dir", packed_user, nullptr});
    (void)close(server.input);
    server.input = -1;
    expect(&server, "server: up");
    (void)more(&server, PAUSE_MS);
    Test_Check(waitpid(server.pid, nullptr, WNOHANG) == 0,
               "the server outlives the end of its input");
    Test_Check(kill(server.pid, number) == 0, "the signal reaches the server");
    expect(&server, "server: down after ");
    expect_exit(&server, EXIT_SUCCESS);
}

/** Writes the additive pack zest: the weapon zapper and the weapon mute, which has no word in the
 * cue table. */
static void write_weapons(void) {
    static const char manifest[] =
        "{\"schema\":\"motech.pack/1\",\"id\":\"zest\",\"kind\":\"modpak\",\"title\":\"Zest\","
        "\"content\":{\"characters\":[],\"arenas\":[]," FX_ARMS_POOLS ",\"weapons\":["
        "{\"id\":\"zapper\",\"title\":\"Zapper\",\"order\":1,"
        "\"weapon\":\"data/zest/zapper/weapon.json\"},"
        "{\"id\":\"mute\",\"title\":\"Mute\",\"order\":2,"
        "\"weapon\":\"data/zest/mute/weapon.json\"}]}}";
    static const char cues[] =
        "{\"schema\":\"motech.cues/1\",\"pack\":\"zest\",\"owners\":[{\"owner\":"
        "{\"kind\":\"weapon\",\"id\":\"zapper\"},\"missing\":[\"raise\",\"lower\",\"fire\","
        "\"alt_fire\",\"reload\",\"empty\",\"charge\",\"spin_up\",\"flight\",\"impact\","
        "\"explode\",\"pickup\"]}],\"cues\":[]}";
    static const char mute[] =
        "{" FX_ARMS_HEAD("mute") FX_ARMS_USE("cells") FX_ARMS_FILES FX_ARMS_HIGH
            FX_ARMS_PLACES FX_ARMS_AMMO FX_ARMS_MODES FX_ARMS_BOT "}";
    static const char *const named[] = FX_ARMS_NAMED;
    char path[1200], error[256] = "";
    Com_Text(path, sizeof path, "%s/packs/zest", packed_user);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, "the weapon pack folder");
    Com_Text(path, sizeof path, "%s/packs/zest/zest.modpak", packed_user);
    InstZipWriter *pack = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(pack != nullptr, error);
    add(pack, "data/zest/pack.json", manifest, sizeof manifest - 1);
    add(pack, "data/zest/cues.json", cues, sizeof cues - 1);
    add(pack, "data/zest/zapper/weapon.json", FX_ARMS, sizeof FX_ARMS - 1);
    add(pack, "data/zest/mute/weapon.json", mute, sizeof mute - 1);
    for (size_t i = 0; i < sizeof named / sizeof named[0]; ++i)
        add(pack, named[i], "{}", 2);
    Test_Check(inst_zip_writer_finish(pack, error, sizeof error) == 0, error);
}

/** A run beside the weapon pack: only the weapon without cues is hidden, and a match takes the
 * other by its name. */
static void check_weapons(void) {
    static Server server;
    write_weapons();
    start(&server, (const char *const[]){program, "--user-dir", packed_user, nullptr});
    expect(&server, "owner mute has no entry");
    expect(&server, "server: up");
    type(&server, "weapons zest:mute\n");
    expect(&server, "zest:mute");
    type(&server, "weapons zest:zapper\n");
    type(&server, "weapons\n");
    expect(&server, "\"weapons\" is \"zest:zapper");
    type(&server, "quit\n");
    expect_exit(&server, EXIT_SUCCESS);
}

/** A run that only proves the start. */
static void check_once(void) {
    static Server server;
    start(&server, (const char *const[]){program, "--user-dir", packed_user, "+quit", nullptr});
    expect(&server, "server: up");
    expect(&server, "server: down after 0 ticks");
    expect_exit(&server, EXIT_SUCCESS);
}

/**
 * Runs the checks.
 * @param argc Argument count.
 * @param argv argv[1] is the program and argv[2] the work folder.
 * @return 0 when all pass.
 */
int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_server_boot <monkeywars_server> <work folder>");
    program = argv[1];
    const MoTechFs *fs = motech_fs_host();
    Test_Check(fs->remove_all(fs->self, argv[2]) == MOTECH_OK, "an old work folder goes");
    Com_Text(packed_user, sizeof packed_user, "%s/packed", argv[2]);
    Com_Text(empty_user, sizeof empty_user, "%s/empty", argv[2]);
    Test_Check(motech_fs_mkdirs(fs, empty_user) == MOTECH_OK, "a folder without a pack");
    write_pack();
    check_refusals();
    check_commands();
    check_signal(SIGTERM);
    check_signal(SIGINT);
    check_weapons();
    check_once();
    return 0;
}
