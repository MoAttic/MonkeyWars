/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module End to end conformance of the MonkeyWars plugins against the MoTech checks.
 */
#include <stdio.h>
#include <string.h>

#include "assets/pack_plugin.h"
#include "audio/s_plugin.h"
#include "game/g_public.h"
#include "input/in_plugin.h"
#include "motech/conformance.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "qcommon/com_threads.h"
#include "renderer/r_plugin.h"
#include "sys/sys_engine.h"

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
    char base[1024];
    char config[1024];
    char scratch[1024];
    (void)snprintf(base, sizeof base, "%s/base", work);
    (void)snprintf(config, sizeof config, "%s/config", work);
    (void)snprintf(scratch, sizeof scratch, "%s/scratch", work);
    const MoTechFs *fs = motech_fs_posix();
    if (motech_fs_mkdirs(fs, base) != MOTECH_OK || motech_fs_mkdirs(fs, config) != MOTECH_OK ||
        motech_fs_mkdirs(fs, scratch) != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: cannot create %s\n", work);
        return 1;
    }
    MoTechVfs *vfs = motech_vfs_create();
    if (vfs == nullptr) {
        (void)fprintf(stderr, "conformance: motech_vfs_create failed\n");
        return 1;
    }
    motech_vfs_set_fs(vfs, fs);
    int status = Pack_Mount(vfs, work, nullptr);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "conformance: Pack_Mount failed with status %d\n", status);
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
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    motech_vfs_destroy(vfs);
    return result;
}
