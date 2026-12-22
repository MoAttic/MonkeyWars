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
#include "input/in_plugin.h"
#include "motech/conformance.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "packaging/native/inst_zip.h"
#include "motech/pack.h"
#include "qcommon/com_threads.h"
#include "SCENE/LEVEL_SECTIONS.H"
#include "renderer/r_host.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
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

/** Shape of the pack table tree a world section holds: each table has this many entries and the tree is this deep, so
 * every nested lookup the game boot makes finds its entry, and the leaves are zeroed blocks that read as empty. All 13
 * level sections are written. The bloodlust weapon group is a flat directory of 22 pairs of 32 byte queries. */
enum { WORLD_FANOUT = 16, WORLD_DEPTH = 4, WORLD_LEAF_BYTES = 32, WORLD_ZERO_SECTION_BYTES = 4096,
       BLOODLUST_WEAPON_GROUP = 23, BLOODLUST_WEAPON_ENTRIES = 44 };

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
 * Appends one pack table tree to a buffer: the word count, one offset per entry from the table start, the total size,
 * then the entries.
 * @param buffer Growing buffer of the section.
 * @param size Bytes used in the buffer.
 * @param depth Levels of tables still to write, 0 for a zeroed leaf.
 * @return Bytes this node took, or 0 when memory ran out.
 */
static size_t append_table(unsigned char **buffer, size_t *size, int depth)
{
    const size_t start = *size;
    const size_t header = depth == 0 ? WORLD_LEAF_BYTES : (2 + WORLD_FANOUT) * sizeof(uint32_t);
    unsigned char *grown = realloc(*buffer, start + header);
    if (grown == nullptr) {
        return 0;
    }
    memset(grown + start, 0, header);
    *buffer = grown;
    *size = start + header;
    if (depth == 0) {
        return header;
    }
    uint32_t words[2 + WORLD_FANOUT] = {WORLD_FANOUT};
    for (int entry = 0; entry < WORLD_FANOUT; ++entry) {
        words[1 + entry] = (uint32_t)(*size - start);
        if (append_table(buffer, size, depth - 1) == 0) {
            return 0;
        }
    }
    words[1 + WORLD_FANOUT] = (uint32_t)(*size - start);
    memcpy(*buffer + start, words, header);
    return *size - start;
}

/**
 * Writes one section file holding a pack table tree.
 * @param folder Folder of the file.
 * @param name Section name without the extension.
 * @return MOTECH_OK, or MOTECH_ERR_IO when the file cannot be written.
 */
static int write_empty_table(const char *folder, const char *name, int depth)
{
    unsigned char *tree = nullptr;
    size_t size = 0;
    if (append_table(&tree, &size, depth) == 0) {
        free(tree);
        return MOTECH_ERR_IO;
    }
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
        const int written = index == BLOODLUST_WEAPON_GROUP ? write_directory(folder, name, BLOODLUST_WEAPON_ENTRIES, 32)
                                                            : write_empty_table(folder, name, WORLD_DEPTH);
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
    const MoTechFs *fs = motech_fs_posix();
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
    MoTechEngineConfig engine_config = {.config_dir = config, .fs = fs};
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
    MoTechPluginInfo renderer = R_Plugin();
    MoTechPluginInfo input = IN_Plugin();
    MoTechPluginInfo audio = S_Plugin();
    MoTechPluginInfo game = G_Plugin();
    status = register_plugin(engine, &pack, "Pack");
    if (status == MOTECH_OK) {
        status = register_plugin(engine, &renderer, "Renderer");
    }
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
        int run = motech_conformance_run_all(&report, engine, scratch);
        (void)fprintf(stdout, "conformance: passed %u failed %u skipped %u\n", (unsigned)report.passed,
                      (unsigned)report.failed, (unsigned)report.skipped);
        if (report.failed != 0 || run != MOTECH_OK) {
            (void)fprintf(stderr, "conformance: first failure: %s\n", report.first_failure);
        } else {
            result = 0;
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
