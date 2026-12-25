/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module End to end conformance of the MonkeyWars plugins against the MoTech checks.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include "assets/pack_plugin.h"
#include "audio/s_plugin.h"
#include "game/g_public.h"
#include "COMMON/FIXED_STEP.H"
#include "input/in_plugin.h"
#include "motech/conformance.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/net.h"
#include "packaging/native/inst_zip.h"
#include "motech/pack.h"
#include "motech_netudp.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_threads.h"
#include "SCENE/LEVEL_SECTIONS.H"
#include "renderer/r_host.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"
#include "ui/ui_screen.h"

/**
 * Prints one conformance line to standard output.
 * @param user Unused.
 * @param line Text of the line.
 */
static void log_line(void *user, const char *line)
{
    (void)user;
    (void)fprintf(stdout, "conformance: %s\n", line);
}

/**
 * Registers one plugin and reports the refusal.
 * @param engine Engine receiving the plugin.
 * @param info Plugin descriptor.
 * @param name Name used in the failure line.
 * @return MOTECH_OK or the refusal status.
 */
static int register_plugin(MoTechEngine *engine, const MoTechPluginInfo *info, const char *name)
{
    int status = motech_engine_register_plugin(engine, info);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: the %s plugin was refused with status %d\n", name, status);
    }
    return status;
}

/**
 * Runs the game's tick for a step of the game's own rate. The engine checks also tick the engine at rates of their own,
 * which the game, fixed at its rate, never runs.
 * @param self The game's own state.
 * @param fixed_dt Length of the tick in seconds.
 */
static void own_rate_tick(void *self, double fixed_dt)
{
    if (Game_IsFixedStep(fixed_dt)) {
        G_Tick(self, fixed_dt);
    }
}

/**
 * Checks one netplay cvar: its default, one value it takes and one it refuses. The default is put back.
 * @param cvars Registry that holds the cvar.
 * @param name Cvar name.
 * @param def Expected default.
 * @param good Value the cvar takes.
 * @param bad Value the cvar refuses.
 * @return True when all three hold.
 */
static bool net_cvar_holds(MoTechCvarRegistry *cvars, const char *name, const char *def, const char *good, const char *bad)
{
    const char *text = Sys_CvarText(cvars, name);
    const bool holds = text != nullptr && strcmp(text, def) == 0 && motech_cvar_set(cvars, name, good) == MOTECH_OK &&
                       motech_cvar_set(cvars, name, bad) == MOTECH_ERR_INVALID &&
                       strcmp(Sys_CvarText(cvars, name), good) == 0 && motech_cvar_set(cvars, name, def) == MOTECH_OK;
    if (!holds) {
        (void)fprintf(stderr, "conformance: the cvar %s does not hold its contract\n", name);
    }
    return holds;
}

/**
 * Checks the netplay settings and that the linked UDP backend hands out a whole table of this ABI.
 * @param cvars Registry of the engine.
 * @return True when the settings and the backend hold.
 */
static bool netplay_is_ready(MoTechCvarRegistry *cvars)
{
    bool ready = net_cvar_holds(cvars, SYS_CVAR_NET_PORT, "27960", "65535", "0");
    ready = net_cvar_holds(cvars, SYS_CVAR_NET_SCOPE, "lan", "direct", "internet") && ready;
    ready = net_cvar_holds(cvars, SYS_CVAR_NET_NAME, "Player", "Thirty one bytes is the longest", "Thirty two bytes is one too long") && ready;
    ready = net_cvar_holds(cvars, SYS_CVAR_NET_NAME, "Player", "Mo", "a\"b") && ready;
    ready = net_cvar_holds(cvars, SYS_CVAR_NET_MAX_PEERS, "7", "1", "8") && ready;
    MoTechNetUdp *transport = nullptr;
    MoTechNetApi api = {0};
    int status = motech_netudp_create(&transport);
    if (status == MOTECH_OK) {
        status = motech_netudp_api(transport, &api);
    }
    if (status == MOTECH_OK) {
        status = motech_table_check(&api.table, sizeof api);
    }
    motech_netudp_destroy(transport);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: the UDP backend was refused with status %d\n", status);
        return false;
    }
    return ready;
}

/**
 * Runs the random number contract on its own report, then checks that the reseed hook of the game takes the seed of
 * the engine and that each fixed tick is one step.
 * @param engine Booted engine that holds the GameMod.
 * @return True when the contract holds and the Shared record follows the engine.
 */
static bool reseed_reaches_game(MoTechEngine *engine)
{
    MoTechConformance report;
    motech_conformance_init(&report, log_line, nullptr);
    const int contract = motech_conformance_rng(&report, engine);
    (void)fprintf(stdout, "conformance: rng passed %u failed %u skipped %u\n", (unsigned)report.passed,
                  (unsigned)report.failed, (unsigned)report.skipped);
    if (contract != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: first rng failure: %s\n", report.first_failure);
        return false;
    }
    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES] = {0};
    if (motech_engine_reset_rng(engine) != MOTECH_OK || Com_RngSharedWrite(bytes) != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: the game was not reseeded\n");
        return false;
    }
    uint64_t seed = 0;
    for (size_t i = 0; i < sizeof seed; ++i) {
        seed |= (uint64_t)bytes[i] << (8 * i);
    }
    const int ticks = motech_engine_advance(engine, 2.0 * motech_engine_fixed_dt(engine));
    if (seed != motech_engine_rng_seed(engine) || ticks < 1 || Com_RngSharedStep() != (uint64_t)ticks) {
        (void)fprintf(stderr, "conformance: the shared record does not follow the engine seed and its ticks\n");
        return false;
    }
    (void)fprintf(stdout, "conformance: the shared record follows the engine seed and its ticks\n");
    return true;
}

/** Shape of the pack table tree a world section holds: each table has this many entries and the tree is this deep, so
 * every nested lookup the game boot makes finds its entry, and the leaves are zeroed blocks that read as empty. All 13
 * level sections are written. The bloodlust weapon group is a flat directory of 22 pairs of 32 byte queries. */
enum {
    WORLD_FANOUT = 16,
    WORLD_DEPTH = 4,
    WORLD_LEAF_BYTES = 32,
    WORLD_ZERO_SECTION_BYTES = 4096,
    BLOODLUST_WEAPON_GROUP = 23,
    BLOODLUST_WEAPON_ENTRIES = 44,
    PARTICLE_WORDS = 28,
    PARTICLE_RANGE_MODE_WORD = 17
};

/**
 * Writes one section file holding a flat pack directory of zeroed entries.
 * @param folder Folder of the file.
 * @param name Section name without the extension.
 * @param count Entries of the directory.
 * @param entry_bytes Bytes of each entry.
 * @return MOTECH_OK, or MOTECH_ERR_IO when the file cannot be written.
 */
static int write_directory(const char *folder, const char *name, uint32_t count, uint32_t entry_bytes)
{
    const size_t head = ((size_t)(count + 2) * sizeof(uint32_t) + 7u) & ~(size_t)7u;
    const size_t size = head + (size_t)count * entry_bytes;
    unsigned char *bytes = calloc(1, size);
    if (bytes == nullptr) {
        return MOTECH_ERR_IO;
    }
    uint32_t word = count;
    memcpy(bytes, &word, sizeof word);
    for (uint32_t entry = 0; entry < count; ++entry) {
        word = (uint32_t)(head + (size_t)entry * entry_bytes);
        memcpy(bytes + (1 + (size_t)entry) * sizeof word, &word, sizeof word);
    }
    word = (uint32_t)size;
    memcpy(bytes + (1 + (size_t)count) * sizeof word, &word, sizeof word);
    char path[1200];
    (void)snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == nullptr) {
        free(bytes);
        return MOTECH_ERR_IO;
    }
    const size_t written = fwrite(bytes, 1, size, file);
    free(bytes);
    return fclose(file) == 0 && written == size ? MOTECH_OK : MOTECH_ERR_IO;
}

/**
 * Counts the bytes of one pack table tree.
 * @param depth Levels of tables, 0 for a zeroed leaf.
 * @return Bytes of the whole tree.
 */
static size_t table_bytes(int depth)
{
    size_t bytes = WORLD_LEAF_BYTES;
    for (int level = 0; level < depth; ++level) {
        bytes = (2 + WORLD_FANOUT) * sizeof(uint32_t) + WORLD_FANOUT * bytes;
    }
    return bytes;
}

/**
 * Fills one pack table tree in place: the word count, one offset per entry from the table start, the total size, then
 * the entries. The caller allocates the whole tree once: AddressSanitizer copies a block each time it grows, so a tree
 * grown node by node takes minutes there.
 * @param table Zeroed memory of table_bytes(depth) bytes.
 * @param depth Levels of tables to write, 0 for a leaf, which stays zeroed.
 */
static void fill_table(unsigned char *table, int depth)
{
    if (depth == 0) {
        return;
    }
    uint32_t words[2 + WORLD_FANOUT] = {WORLD_FANOUT};
    const size_t entry_bytes = table_bytes(depth - 1);
    for (int entry = 0; entry <= WORLD_FANOUT; ++entry) {
        words[1 + entry] = (uint32_t)(sizeof words + (size_t)entry * entry_bytes);
    }
    memcpy(table, words, sizeof words);
    for (int entry = 0; entry < WORLD_FANOUT; ++entry) {
        fill_table(table + words[1 + entry], depth - 1);
    }
}

/**
 * Writes one section file holding a pack table tree.
 * @param folder Folder of the file.
 * @param name Section name without the extension.
 * @param depth Levels of tables in the tree.
 * @return MOTECH_OK, or MOTECH_ERR_IO when the file cannot be written.
 */
static int write_empty_table(const char *folder, const char *name, int depth)
{
    const size_t size = table_bytes(depth);
    unsigned char *tree = calloc(1, size);
    if (tree == nullptr) {
        return MOTECH_ERR_IO;
    }
    fill_table(tree, depth);
    char path[1200];
    (void)snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == nullptr) {
        free(tree);
        return MOTECH_ERR_IO;
    }
    const size_t written = fwrite(tree, 1, size, file);
    free(tree);
    if (fclose(file) != 0 || written != size) {
        return MOTECH_ERR_IO;
    }
    return MOTECH_OK;
}

/**
 * Writes one section file of zero bytes, which every table inside it reads as holding no entry.
 * @param folder Folder of the file.
 * @param name Section name without the extension.
 * @return MOTECH_OK, or MOTECH_ERR_IO when the file cannot be written.
 */
static int write_zero_section(const char *folder, const char *name)
{
    static const unsigned char zeros[WORLD_ZERO_SECTION_BYTES];
    char path[1200];
    (void)snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == nullptr) {
        return MOTECH_ERR_IO;
    }
    const size_t written = fwrite(zeros, 1, sizeof zeros, file);
    if (fclose(file) != 0 || written != sizeof zeros) {
        return MOTECH_ERR_IO;
    }
    return MOTECH_OK;
}

/**
 * Writes the particle effects section: the three section directory the sound repair reads, an empty
 * component pool, one zero key and one zeroed template whose range mode is -1, so the game boot
 * clears it without loading a model.
 * @param folder Folder of the file.
 * @param name Section name without the extension.
 * @return MOTECH_OK, or MOTECH_ERR_IO when the file cannot be written.
 */
static int write_particle_effects(const char *folder, const char *name) {
    /* Little endian words: the directory (count, three section offsets, size), the key section at
     * byte 24 (stride, count, key) and the template section at byte 40 (stride, count, one 60 byte
     * template). */
    uint32_t words[PARTICLE_WORDS] = {3, 24, 24, 40, 112, 0, 4, 1, 0, 0, 60, 1};
    words[PARTICLE_RANGE_MODE_WORD] = UINT32_MAX;
    char path[1200];
    (void)snprintf(path, sizeof path, "%s/%s.bin", folder, name);
    FILE *file = fopen(path, "wb");
    if (file == nullptr) {
        return MOTECH_ERR_IO;
    }
    const size_t written = fwrite(words, 1, sizeof words, file);
    return fclose(file) == 0 && written == sizeof words ? MOTECH_OK : MOTECH_ERR_IO;
}

/**
 * Writes one file of the pack layer, making its folder.
 * @param fs File system of the run.
 * @param base Folder of the pack layer.
 * @param folder Folder inside the layer.
 * @param name File name.
 * @param bytes File content.
 * @param size Bytes of the content.
 * @return MOTECH_OK, or MOTECH_ERR_IO when the folder or file cannot be written.
 */
static int write_pack_file(const MoTechFs *fs, const char *base, const char *folder,
                           const char *name, const void *bytes, size_t size) {
    char path[1200];
    (void)snprintf(path, sizeof path, "%s/%s", base, folder);
    if (motech_fs_mkdirs(fs, path) != MOTECH_OK) {
        return MOTECH_ERR_IO;
    }
    (void)snprintf(path, sizeof path, "%s/%s/%s", base, folder, name);
    FILE *file = fopen(path, "wb");
    if (file == nullptr) {
        return MOTECH_ERR_IO;
    }
    const size_t written = fwrite(bytes, 1, size, file);
    return fclose(file) == 0 && written == size ? MOTECH_OK : MOTECH_ERR_IO;
}

/**
 * Writes the music the boot starts on its way to the menu: the title and menu tracks, one short
 * song, and a bank of one sound over a two frame sample.
 * @param fs File system of the run.
 * @param base Folder of the pack layer.
 * @return MOTECH_OK, or MOTECH_ERR_IO when a file cannot be written.
 */
static int write_music(const MoTechFs *fs, const char *base) {
    static const char cues[] =
        "{\"cues\":[],\"tracks\":["
        "{\"id\":16,\"path\":\"music/song.mid\",\"gain\":1,\"loop\":true,\"fade_ms\":100},"
        "{\"id\":52,\"path\":\"music/song.mid\",\"gain\":1,\"loop\":true,\"fade_ms\":100}]}\n";
    /* Format 0, one track, 96 ticks a quarter: the track ends after one quarter. */
    static const unsigned char song[] = {'M', 'T', 'h', 'd', 0,    0,    0,    6,   0,
                                         0,   0,   1,   0,   96,   'M',  'T',  'r', 'k',
                                         0,   0,   0,   4,   0x60, 0xFF, 0x2F, 0x00};
    /* MWIB version 3, one instrument, one sound: sample 0, every velocity and key, root key 60,
     * full volume, an instrument of full volume at the centre. */
    static const unsigned char bank[64] = {'M', 'W', 'I', 'B', 3, 0,   0,  0, 1, 0,  0,
                                           0,   1,   0,   0,   0, 0,   0,  0, 0, 0,  0,
                                           0,   0,   0,   127, 0, 127, 60, 0, 0, 127,
                                           [60] = 127, 64, 200};
    /* 16 bit mono PCM at 22050 Hz. */
    static const unsigned char sample[] = {
        'R', 'I', 'F', 'F', 40,  0,   0,   0,   'W',  'A',  'V', 'E', 'f',  'm',  't', ' ',
        16,  0,   0,   0,   1,   0,   1,   0,   0x22, 0x56, 0,   0,   0x44, 0xAC, 0,   0,
        2,   0,   16,  0,   'd', 'a', 't', 'a', 4,    0,    0,   0,   0,    0,    0,   0};
    if (write_pack_file(fs, base, "data/audio", "cues.json", cues, sizeof cues - 1) != MOTECH_OK ||
        write_pack_file(fs, base, "music", "song.mid", song, sizeof song) != MOTECH_OK ||
        write_pack_file(fs, base, "data/music", "bank.bin", bank, sizeof bank) != MOTECH_OK) {
        return MOTECH_ERR_IO;
    }
    return write_pack_file(fs, base, "audio/sfx", "00000000.wav", sample, sizeof sample);
}

/**
 * Tells whether the game boot reads a level section as a pack table with entries, instead of an empty one.
 * @param name Level section name.
 * @return Nonzero when the section is written as a table.
 */
static int level_section_is_table(const char *name)
{
    return strcmp(name, "collision") == 0 || strcmp(name, "actor_links") == 0 || strcmp(name, "visibility") == 0;
}

/**
 * Writes the world the game boot reads from the pack: every root section and level 0 with its sections, all empty.
 * @param fs File system of the run.
 * @param base Folder of the base pack layer.
 * @return MOTECH_OK, or MOTECH_ERR_IO when a folder or file cannot be written.
 */
static int write_world_sections(const MoTechFs *fs, const char *base)
{
    char folder[1100];
    (void)snprintf(folder, sizeof folder, "%s/data/world", base);
    if (motech_fs_mkdirs(fs, folder) != MOTECH_OK) {
        return MOTECH_ERR_IO;
    }
    /* Every named root section is required: the 22 live groups. Groups 20 and 22 are retired and have no file. */
    for (int index = 0; index < CACHE_SECTION_MAX; ++index) {
        const char *name = Cache_RootSectionName(index);
        if (name == nullptr) {
            continue;
        }
        int written;
        if (strcmp(name, "particle_effects") == 0) {
            written = write_particle_effects(folder, name);
        } else if (index == BLOODLUST_WEAPON_GROUP) {
            written = write_directory(folder, name, BLOODLUST_WEAPON_ENTRIES, 32);
        } else {
            written = write_empty_table(folder, name, WORLD_DEPTH);
        }
        if (written != MOTECH_OK) {
            return MOTECH_ERR_IO;
        }
    }
    (void)snprintf(folder, sizeof folder, "%s/levels/0000", base);
    if (motech_fs_mkdirs(fs, folder) != MOTECH_OK) {
        return MOTECH_ERR_IO;
    }
    char manifest[1200];
    (void)snprintf(manifest, sizeof manifest, "%s/level.json", folder);
    FILE *json = fopen(manifest, "wb");
    if (json == nullptr) {
        return MOTECH_ERR_IO;
    }
    (void)fputs("{\"id\":0,\"sections\":[", json);
    for (int index = 0; Cache_LevelSectionName(index) != nullptr; ++index) {
        (void)fprintf(json, "%s\"%s\"", index == 0 ? "" : ",", Cache_LevelSectionName(index));
        const char *name = Cache_LevelSectionName(index);
        const int status = level_section_is_table(name) ? write_empty_table(folder, name, 1) : write_zero_section(folder, name);
        if (status != MOTECH_OK) {
            (void)fclose(json);
            return MOTECH_ERR_IO;
        }
    }
    (void)fputs("]}\n", json);
    return fclose(json) == 0 ? MOTECH_OK : MOTECH_ERR_IO;
}

/**
 * Boots the engine with the five MonkeyWars plugins and runs motech_conformance_run_all.
 * @param argc Argument count.
 * @param argv argv[1] is the work directory of the run, it is created.
 * @return 0 when every check passed, 1 otherwise.
 */
int main(int argc, char **argv)
{
    if (argc != 2) {
        (void)fprintf(stderr, "usage: e2e_conformance <work dir>\n");
        return 1;
    }
    const char *work = argv[1];
    char games_dir[1024];
    char pk3_path[1100];
    char overrides[1024];
    char config[1024];
    char scratch[1024];
    (void)snprintf(games_dir, sizeof games_dir, "%s/games/ragewars", work);
    (void)snprintf(pk3_path, sizeof pk3_path, "%s/conformance.pk3", games_dir);
    (void)snprintf(overrides, sizeof overrides, "%s/overrides/ragewars", work);
    (void)snprintf(config, sizeof config, "%s/config", work);
    (void)snprintf(scratch, sizeof scratch, "%s/scratch", work);
    const MoTechFs *fs = motech_fs_host();
    if (motech_fs_mkdirs(fs, games_dir) != MOTECH_OK || motech_fs_mkdirs(fs, overrides) != MOTECH_OK ||
        motech_fs_mkdirs(fs, config) != MOTECH_OK || motech_fs_mkdirs(fs, scratch) != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: cannot create %s\n", work);
        return 1;
    }
    char zip_err[256] = "";
    InstZipWriter *zw = inst_zip_writer_create(pk3_path, zip_err, sizeof zip_err);
    if (zw == nullptr || inst_zip_writer_add(zw, "pack.json", "{}\n", 3u) != 0 ||
        inst_zip_writer_finish(zw, zip_err, sizeof zip_err) != 0) {
        (void)fprintf(stderr, "conformance: cannot create %s: %s\n", pk3_path, zip_err);
        return 1;
    }
    MoTechVfs *vfs = motech_vfs_create();
    if (vfs == nullptr) {
        (void)fprintf(stderr, "conformance: motech_vfs_create failed\n");
        return 1;
    }
    motech_vfs_set_fs(vfs, fs);
    int status = write_world_sections(fs, overrides);
    if (status == MOTECH_OK) {
        status = write_music(fs, overrides);
    }
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: cannot write the world sections under %s\n", overrides);
        motech_vfs_destroy(vfs);
        return 1;
    }
    status = Pack_Mount(vfs, work, nullptr);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: Pack_Mount failed with status %d\n", status);
        motech_vfs_destroy(vfs);
        return 1;
    }
    status = Scene_LevelsBind(vfs);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: Scene_LevelsBind failed with status %d\n", status);
        motech_vfs_destroy(vfs);
        return 1;
    }
    /* MOTECH_TABLE_HEADER spelled out: its version packs signed halves, which the lint refuses here */
    const MoTechEngineConfig engine_config = {.table = {(uint32_t)sizeof(MoTechEngineConfig),
                                                        (uint32_t)MOTECH_ABI_MAJOR << 16U | (uint32_t)MOTECH_ABI_MINOR},
                                              .tick_rate = SYS_ENGINE_TICK_RATE,
                                              .config_dir = config,
                                              .fs = fs};
    MoTechEngine *engine = motech_engine_create(&engine_config);
    if (engine == nullptr) {
        (void)fprintf(stderr, "conformance: motech_engine_create failed\n");
        motech_vfs_destroy(vfs);
        return 1;
    }
    Sys_EngineBind(engine);
    status = Sys_CvarsRegister(motech_engine_cvars(engine));
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: Sys_CvarsRegister failed with status %d\n", status);
        Sys_EngineBind(nullptr);
        motech_engine_destroy(engine);
        motech_vfs_destroy(vfs);
        return 1;
    }
    /* The logo boot screens need image resources this world does not carry, so the boot goes to the
     * title. */
    status = motech_cvar_set(motech_engine_cvars(engine), "g_skipIntro", "1");
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: setting g_skipIntro failed with status %d\n", status);
        Sys_EngineBind(nullptr);
        motech_engine_destroy(engine);
        motech_vfs_destroy(vfs);
        return 1;
    }
    UI_ScreensRegisterAll();
    /* The game draws a frame on every tick, so the run needs the real platform open without a visible window. */
    const R_HostConfig host_config = {.application_id = "monkeywars-conformance",
                                      .window_title = "conformance",
                                      .width = 640,
                                      .height = 480,
                                      .headless = true};
    R_Host *platform = R_HostOpen(R_HostGetSys(), &host_config);
    if (platform == nullptr) {
        (void)fprintf(stderr, "conformance: the headless platform did not open\n");
        Sys_EngineBind(nullptr);
        motech_engine_destroy(engine);
        motech_vfs_destroy(vfs);
        return 1;
    }
    status = S_Open(Sys_Host());
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: S_Open failed with status %d\n", status);
        R_HostClose(platform);
        Sys_EngineBind(nullptr);
        motech_engine_destroy(engine);
        motech_vfs_destroy(vfs);
        return 1;
    }
    MoTechPluginInfo pack = Pack_Plugin(vfs);
    MoTechPluginInfo input = IN_Plugin();
    MoTechPluginInfo audio = S_Plugin();
    MoTechPluginInfo game = G_Plugin();
    MoTechGameModApi game_api = *(const MoTechGameModApi *)game.api;
    game_api.tick = own_rate_tick;
    game.api = &game_api;
    status =register_plugin(engine, &pack, "Pack");
    if (status == MOTECH_OK) {
        status = register_plugin(engine, &input, "Input");
    }
    if (status == MOTECH_OK) {
        status = register_plugin(engine, &audio, "Audio");
    }
    if (status == MOTECH_OK) {
        status = register_plugin(engine, &game, "GameMod");
    }
    if (status == MOTECH_OK) {
        const Com_ThreadingSettings threading = {.worker_threads = 2, .smp = false};
        (void)Com_ThreadsStart(&threading);
        status = motech_engine_boot(engine);
        if (status != MOTECH_OK) {
            const char *why = motech_engine_contract_error(engine);
            (void)fprintf(stderr, "conformance: boot failed with status %d: %s\n", status, why != nullptr ? why : "");
        }
    }
    int result = 1;
    if (status == MOTECH_OK) {
        MoTechConformance report;
        motech_conformance_init(&report, log_line, nullptr);
        /* The renderer is checked here, before any tick: a booted game holds its frame open between ticks, and the
         * check opens and ends frames of its own. run_all then finds no renderer and checks the engine's reference. */
        const MoTechPluginInfo renderer = R_Plugin();
        (void)motech_conformance_render(&report, (const MoTechRendererApi *)renderer.api);
        int run = motech_conformance_run_all(&report, engine, scratch);
        (void)fprintf(stdout, "conformance: passed %u failed %u skipped %u\n", (unsigned)report.passed,
                      (unsigned)report.failed, (unsigned)report.skipped);
        if (report.failed != 0 || run != MOTECH_OK) {
            (void)fprintf(stderr, "conformance: first failure: %s\n", report.first_failure);
        } else {
            result = 0;
        }
        /* Always runs, so a failure in another area never hides the state of the random contract. */
        if (!reseed_reaches_game(engine)) {
            result = 1;
        }
        if (!netplay_is_ready(motech_engine_cvars(engine))) {
            result = 1;
        }
        motech_engine_shutdown(engine);
    }
    Com_ThreadsShutdown();
    S_Close();
    R_HostClose(platform);
    Scene_LevelsUnbind();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    motech_vfs_destroy(vfs);
    return result;
}
