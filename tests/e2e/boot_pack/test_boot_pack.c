/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module End to end boot of the imported pack: the us-rev1 ROM is converted by the installer into a fresh folder, the
 * pack is mounted, the engine boots with the five MonkeyWars plugins and runs ten fixed ticks, the 24 root sections map
 * and every one of the 37 levels opens and closes. Any G_Fatal of the game fails the run. A missing ROM skips it.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_plugin.h"
#include "qcommon/com_game.h"
#include "assets/pack_texture.h"
#include "audio/s_plugin.h"
#include "game/g_public.h"
#include "input/in_plugin.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "qcommon/com_threads.h"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "renderer/r_host.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"
#include "ui/ui_screen.h"

enum { SKIPPED = 77, TICKS = 10, LEVELS = 37, ROOT_SECTIONS = 24 };

/**
 * Prints one failure line.
 * @param what What failed.
 * @return 1, the exit code of a failed run.
 */
static int fail(const char *what)
{
    (void)fprintf(stderr, "boot_pack: %s\n", what);
    return 1;
}

/**
 * Imports the ROM into a fresh user folder the way the installer test does.
 * @param rom_path The us-rev1 ROM file.
 * @param user The user folder, created fresh.
 * @return 0 on success, 1 on a failure that is printed.
 */
static int import_rom(const char *rom_path, const char *user)
{
    char err[512] = "";
    if (motech_fs_host()->remove_all(motech_fs_host()->self, user) != MOTECH_OK) {
        return fail("cannot clean the work folder");
    }
    if (inst_user_prepare(user) != 0) {
        return fail("inst_user_prepare failed");
    }
    InstRom rom;
    if (inst_rom_load(&rom, &inst_game, rom_path) != INST_ROM_SUPPORTED) {
        return fail("the ROM is not a supported dump");
    }
    const int extracted =
        inst_assets_extract_pk3(&inst_game, user, &rom, nullptr, nullptr, nullptr, nullptr, 0, err, sizeof err);
    inst_rom_free(&rom);
    if (extracted != 0) {
        (void)fprintf(stderr, "boot_pack: the import failed: %s\n", err);
        return 1;
    }
    return 0;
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
    const int status = motech_engine_register_plugin(engine, info);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "boot_pack: the %s plugin was refused with status %d\n", name, status);
    }
    return status;
}

/**
 * Decodes one material image of a model for the renderer and names the image on stderr when the pack has no usable one.
 * @param user The mounted virtual file system.
 * @param path Pack path of the image.
 * @param out Receives the pixels.
 * @return MOTECH_OK or the status of the refused image.
 */
static int decode_material(void *user, const char *path, Pack_Image *out)
{
    const int status = Pack_ImageLoad(user, path, out);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "boot_pack: the model image %s was refused with status %d\n", path, status);
    }
    return status;
}

/**
 * Frees the pixels of one material image. An image without pixels was freed before and ends the run.
 * @param user The mounted virtual file system, unused.
 * @param image The image.
 */
static void free_material(void *user, Pack_Image *image)
{
    (void)user;
    if (image->rgba == nullptr) {
        exit(fail("a model image was released twice"));
    }
    Pack_ImageFree(image);
}

/**
 * Imports the ROM, boots the engine on the imported pack and checks ten ticks and the level sections.
 * @param argc Argument count.
 * @param argv argv[1] is the work directory of the run.
 * @return 0 when every check passed, 77 without a ROM, 1 otherwise.
 */
int main(int argc, char **argv)
{
    if (argc != 2) {
        return fail("usage: e2e_boot_pack <work dir>");
    }
    const char *rom_path = getenv("RAGE_TEST_ROM");
    if (rom_path == nullptr || rom_path[0] == '\0') {
        (void)fprintf(stderr, "boot_pack: RAGE_TEST_ROM is not set, skipped\n");
        return SKIPPED;
    }
    char user[1024];
    char config[1024];
    /* The import removes the user folder first, so a cut path must never reach it. */
    const int user_length = snprintf(user, sizeof user, "%s/user", argv[1]);
    const int config_length = snprintf(config, sizeof config, "%s/config", argv[1]);
    if (user_length < 0 || (size_t)user_length >= sizeof user || config_length < 0 ||
        (size_t)config_length >= sizeof config) {
        return fail("the work directory path is too long");
    }
    if (import_rom(rom_path, user) != 0) {
        return 1;
    }
    const MoTechFs *fs = motech_fs_host();
    if (motech_fs_mkdirs(fs, config) != MOTECH_OK) {
        return fail("cannot create the config folder");
    }
    MoTechVfs *vfs = motech_vfs_create();
    if (vfs == nullptr) {
        return fail("motech_vfs_create failed");
    }
    motech_vfs_set_fs(vfs, fs);
    if (Pack_MountGame(vfs, user, COM_GAME_RAGEWARS, nullptr) != MOTECH_OK) {
        motech_vfs_destroy(vfs);
        return fail("Pack_MountGame failed");
    }
    Geometry_ModelsBind(vfs);
    if (Scene_LevelsBind(vfs) != MOTECH_OK) {
        motech_vfs_destroy(vfs);
        return fail("Scene_LevelsBind failed");
    }
    const MoTechEngineConfig engine_config = {.table = {(uint32_t)sizeof(MoTechEngineConfig),
                                                        ((uint32_t)MOTECH_ABI_MAJOR << 16U) | (uint32_t)MOTECH_ABI_MINOR},
                                              .tick_rate = SYS_ENGINE_TICK_RATE,
                                              .config_dir = config,
                                              .fs = fs};
    MoTechEngine *engine = motech_engine_create(&engine_config);
    if (engine == nullptr) {
        motech_vfs_destroy(vfs);
        return fail("motech_engine_create failed");
    }
    Sys_EngineBind(engine);
    if (Sys_CvarsRegister(motech_engine_cvars(engine)) != MOTECH_OK) {
        Sys_EngineBind(nullptr);
        motech_engine_destroy(engine);
        motech_vfs_destroy(vfs);
        return fail("Sys_CvarsRegister failed");
    }
    UI_ScreensRegisterAll();
    const R_HostConfig host_config = {.application_id = "monkeywars-boot-pack",
                                      .window_title = "boot pack",
                                      .width = 640,
                                      .height = 480,
                                      .headless = true};
    R_Host *platform = R_HostOpen(R_HostGetSys(), &host_config);
    if (platform == nullptr) {
        Sys_EngineBind(nullptr);
        motech_engine_destroy(engine);
        motech_vfs_destroy(vfs);
        return fail("the headless platform did not open");
    }
    int result = 1;
    const R_ModelImageSource images = {.load = decode_material, .release = free_material, .user = vfs};
    if (R_ModelBindImages(&images) != MOTECH_OK) {
        (void)fprintf(stderr, "boot_pack: R_ModelBindImages failed\n");
        goto close_platform;
    }
    if (S_Open(Sys_Host()) != MOTECH_OK) {
        (void)fprintf(stderr, "boot_pack: S_Open failed\n");
        goto close_platform;
    }
    MoTechPluginInfo pack = Pack_Plugin(vfs);
    MoTechPluginInfo renderer = R_Plugin();
    MoTechPluginInfo input = IN_Plugin();
    MoTechPluginInfo audio = S_Plugin();
    MoTechPluginInfo game = G_Plugin();
    if (register_plugin(engine, &pack, "Pack") != MOTECH_OK || register_plugin(engine, &renderer, "Renderer") != MOTECH_OK ||
        register_plugin(engine, &input, "Input") != MOTECH_OK || register_plugin(engine, &audio, "Audio") != MOTECH_OK ||
        register_plugin(engine, &game, "GameMod") != MOTECH_OK) {
        goto close_audio;
    }
    const Com_ThreadingSettings threading = {.worker_threads = 2, .smp = false};
    if (!Com_ThreadsStart(&threading)) {
        (void)fprintf(stderr, "boot_pack: the job threads did not start\n");
        goto close_audio;
    }
    const int booted = motech_engine_boot(engine);
    if (booted != MOTECH_OK) {
        const char *why = motech_engine_contract_error(engine);
        (void)fprintf(stderr, "boot_pack: boot failed with status %d: %s\n", booted, why != nullptr ? why : "");
        goto shutdown_threads;
    }
    const double dt = motech_engine_fixed_dt(engine);
    for (int tick = 0; tick < TICKS; ++tick) {
        const int advanced = motech_engine_advance(engine, dt);
        if (advanced < 0) { /* the call returns the ticks it ran, or a negative status */
            (void)fprintf(stderr, "boot_pack: tick %d failed with status %d\n", tick, advanced);
            goto shutdown_engine;
        }
    }
    if (motech_engine_tick_count(engine) != TICKS) {
        (void)fprintf(stderr, "boot_pack: %llu ticks ran, %d wanted\n", (unsigned long long)motech_engine_tick_count(engine), TICKS);
        goto shutdown_engine;
    }
    if (Cache_RootSections()->count != ROOT_SECTIONS) {
        (void)fprintf(stderr, "boot_pack: %d root sections, %d wanted\n", (int)Cache_RootSections()->count, ROOT_SECTIONS);
        goto shutdown_engine;
    }
    for (uint32_t id = 0; id < LEVELS; ++id) {
        CacheSectionSet *level = Cache_LevelOpen(id);
        if (level == nullptr || level->count != 13) {
            (void)fprintf(stderr, "boot_pack: level %u did not open with 13 sections\n", (unsigned)id);
            Cache_LevelClose(level);
            goto shutdown_engine;
        }
        Cache_LevelClose(level);
    }
    result = 0;
    (void)fprintf(stdout, "boot_pack: %d ticks and %d levels\n", TICKS, LEVELS);
shutdown_engine:
    motech_engine_shutdown(engine);
shutdown_threads:
    Com_ThreadsShutdown();
close_audio:
    S_Close();
close_platform:
    R_HostClose(platform);
    Scene_LevelsUnbind();
    Geometry_ModelsRelease();
    (void)R_ModelBindImages(nullptr);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    motech_vfs_destroy(vfs);
    return result;
}
