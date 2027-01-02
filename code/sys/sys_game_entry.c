/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file
 * The MonkeyWars composition root. It reads the command line, finds the user folder and the game data, creates the one
 * MoTech engine, registers the five plugins (Pack, Renderer, Input, Audio, GameMod), boots, runs the frame loop and
 * shuts everything down in reverse order.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_time.h>
#include <SDL3/SDL_timer.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/award_art.h"
#include "assets/builtin_art.h"
#include "assets/pack_additive.h"
#include "assets/pack_cues.h"
#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "assets/pack_cheats.h"
#include "assets/pack_pickup.h"
#include "assets/pack_plugin.h"
#include "assets/pack_png.h"
#include "assets/pack_shelf.h"
#include "assets/pack_texture.h"
#include "audio/s_cues.h"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "client/cl_capture.h"
#include "client/cl_runner.h"
#include "client/cl_runner_match.h"
#include "client/cl_runner_render.h"
#include "client/cl_runner_rig.h"
#include "client/cl_update_check.h"
#include "debug/dbg_public.h"
#include "game/g_public.h"
#include "game/include/COMMON/FIXED_STEP.H"
#include "game/include/PORT/ACHIEVEMENTS.H"
#include "game/include/PORT/AWARDS.H"
#include "game/include/ONSCRN/HUD_DRAW.H"
#include "game/include/ONSCRN/PACK_PICTURE.H"
#include "game/include/CAMERA/CAMERA_LENS.H"
#include "game/include/PORT/CHEATS.H"
#include "game/include/PORT/FIGHTER_BODY.H"
#include "game/include/PORT/GAME_AUDIO.H"
#include "game/include/PORT/GAME_FAIL.H"
#include "game/include/PORT/LOAD_SOURCE.H"
#include "game/include/PORT/MENU_SEAM.H"
#include "game/include/PORT/NET_GAME.H"
#include "game/include/PORT/OBSERVER.H"
#include "game/include/PORT/PACK_ARMS.H"
#include "game/include/PORT/PAUSE_STATE.H"
#include "game/include/MENU/MENU_MODELS.H"
#include "game/include/PORT/SHOWCASE.H"
#include "game/include/RENDER/GEOMETRY_MODEL.H"
#include "game/include/SCENE/LEVEL_LIGHT.H"
#include "game/include/SCENE/LEVEL_LOADS.H"
#include "game/include/SCENE/LEVEL_SECTIONS.H"
#include "game/include/PORT/PLAYER_STORE.H"
#include "game/include/TRIALS/TRIALS_FLOW.H"
#include "input/in_keymap.h"
#include "input/in_pad.h"
#include "input/in_pak.h"
#include "input/in_pak_shelf.h"
#include "qcommon/com_screen.h"
#include "qcommon/com_format.h"
#include "qcommon/com_note.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_seat.h"
#include "input/in_plugin.h"
#include "input/in_runner.h"
#include "input/in_script.h"
#include "input/in_tune.h"
#include "moa_example_mods.h"
#include "motech/config.h"
#include "motech/engine.h"
#include "motech/extract_packs.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech_jolt.h"
#include "motech_ozz.h"
#include "motech_retroachievements.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_content.h"
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_packs.h"
#include "packaging/native/inst_record.h"
#include "packaging/native/inst_step.h"
#include "packaging/native/inst_portable.h"
#include "packaging/native/inst_setup_cli.h"
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/inst_upgrade.h"
#include "packaging/native/inst_version.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_threads.h"
#include "qcommon/pack_mods.h"
#include "renderer/r_level_light.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "renderer/r_smoke.h"
#include "renderer/r_smp.h"
#include "sys_add_content.h"
#include "sys_boot_font.h"
#include "sys_commands.h"
#include "sys_crash.h"
#include "sys_cvars.h"
#include "sys_engine.h"
#include "sys_extract_paint.h"
#include "sys_first_run.h"
#include "sys_play_clock.h"
#include "sys_prepack.h"
#include "sys_frame.h"
#include "sys_gpu.h"
#include "sys_live_apply.h"
#include "sys_menu_fire.h"
#include "sys_options.h"
#include "sys_process.h"
#include "sys_profiler.h"
#include "sys_public.h"
#include "sys_support.h"
#include "trials/trials_graph.h"
#include "ui/binding_menu.h"
#include "ui/menu_transition.h"
#include "ui/mwui_theme.h"
#include "ui/name_entry.h"
#include "ui/screens.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/expansions_screen.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pack_screen.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/player_select.h"
#include "ui/screens/players_state.h"
#include "ui/screens/select_state.h"
#include "ui/screens/support_state.h"
#include "ui/screens/trial_map.h"
#include "ui/screens/title_state.h"
#include "ui/ui_boot.h"
#include "ui/ui_fade.h"
#include "ui/ui_message.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_unpack_hold.h"

#if !defined(__ANDROID__)
#include "shimmy/uninstall.h"
#endif

/* The process exit codes: 3 is game data or a mod missing or refused, or a ROM refused, 4 is a broken install. */
enum { EXIT_RUNTIME = 1, EXIT_USAGE = 2, EXIT_USER = 3, EXIT_PROGRAM_TREE = 4 };

static MoTechEngine *engine;
static MoTechVfs *vfs;
static MoTechOzz *ozz;   /* the animation plugin of pack characters */
static MoTechJolt *jolt; /* the physics plugin of their ragdolls */
static char user_dir[INST_PATH];
static char config_dir[INST_PATH];
static char active_fs_game[65];
static SysLive live;
static SysLivePlatform live_platform;

/**
 * Registers every cvar the game names before config.cfg, default.cfg or a +set line is read: the options table, the
 * launch pair, the update check pair and the input tuning rows.
 *
 * @param registry Registry owned by the engine.
 * @return True when every cvar registered.
 */
static bool register_all_cvars(MoTechCvarRegistry *registry) {
    if (Sys_CvarsRegister(registry) != MOTECH_OK || Sys_CommandCvarsRegister(registry) != MOTECH_OK)
        return false;
    if (!Update_Register(registry)) {
        (void)fprintf(stderr, "cvars: cannot register the update check cvars\n");
        return false;
    }
    if (IN_TuneDeclare(registry) != MOTECH_OK) {
        (void)fprintf(stderr, "cvars: cannot register the input tuning cvars\n");
        return false;
    }
    return true;
}

/**
 * Prints a message on stderr and, when dialogs are allowed, in a message box.
 *
 * @param dialogs True to open a message box.
 * @param error True for an error box, false for an information box.
 * @param title Box title and first stderr line.
 * @param text Message text.
 */
static void message(bool dialogs, bool error, const char *title, const char *text) {
    (void)fprintf(stderr, "%s\n%s\n", title, text);
    if (dialogs)
        (void)Sys_PrepackNotice(title, text, error);
}

/**
 * Prints the version and every supported cartridge dump.
 */
static void print_version(void) {
    printf("%s\n", inst_game.version);
    for (size_t i = 0; i < inst_game.dump_count; ++i) {
        const InstDump *dump = &inst_game.dumps[i];
        if (dump->supported)
            printf("supports %s %s\n", dump->id, dump->label);
    }
}

/**
 * Names the cartridge dumps the game accepts, for the missing data message.
 *
 * @return The label of the one supported dump, or a general phrase when several are supported.
 */
static const char *supported_label(void) {
    const InstDump *first = nullptr;
    size_t count = 0;
    for (size_t i = 0; i < inst_game.dump_count; ++i) {
        if (!inst_game.dumps[i].supported)
            continue;
        if (!first)
            first = &inst_game.dumps[i];
        ++count;
    }
    if (count > 1)
        return "any supported release";
    return first ? first->label : inst_game.dumps[0].label;
}

/**
 * Says the game data is missing and how to cure it. Data of another version reads as missing.
 *
 * @param dialogs True when a message box may open.
 * @param user The user folder.
 * @param assets The check, which says why for a pack that cannot be used.
 * @return EXIT_USER.
 */
static int missing_data(bool dialogs, const char *user, const InstAssets *assets) {
    char title[256], text[2048];
    if (assets->status == INST_ASSETS_DAMAGED)
        (void)fprintf(stderr, "%s: %s\n", inst_game.game, assets->message);
    Com_Text(title, sizeof title, "%s needs your game cartridge data", inst_game.product);
    Com_Text(text, sizeof text,
             "%s does not include any game data. Drop your dump of %s (%s) into %s/roms, or start %s with: %s --rom /path/to/rom.z64",
             inst_game.product, inst_game.title, supported_label(), user, inst_game.product, inst_game.game);
    message(dialogs, true, title, text);
    return EXIT_USER;
}

/**
 * Ends a start whose user folder cannot be read in the crash reporter. Every other status returns: the audit of the packs
 * names what a broken pack lacks.
 *
 * @param status The status of the check.
 * @param assets The check.
 */
static void refuse_unreadable_data(InstAssetsStatus status, const InstAssets *assets) {
    if (status != INST_ASSETS_IO)
        return;
    char error[1024];
    Com_Text(error, sizeof error, "%s. Drop your ROM into %s/roms to extract the game data again", assets->message, user_dir);
    Sys_CrashFatal("unreadable game data", assets->dir, error);
}

/* The optional folder of ROMs the player keeps elsewhere. It is only read. nullptr when unset. */
static const char *extra_rom_dir(void) {
    return getenv("RAGE_EXTRA_ROM_DIR");
}

/**
 * Stages the ROM named by --rom into <user>/roms/ and runs the unified MoTech inbox pipeline.
 * Validates the ROM before staging so an invalid CLI --rom exits cleanly and never enters the inbox.
 */
static int stage_cli_rom(const SysOptions *options, const char *user) {
    InstRom rom;
    if (inst_rom_load(&rom, &inst_game, options->rom) != INST_ROM_SUPPORTED) {
        message(!Sys_CrashDetectHeadless(), true, "Can't use this ROM", rom.message);
        inst_rom_free(&rom);
        return EXIT_USER;
    }
    /* A pack with a damaged payload passes the quick check of the inbox, so it goes here and is extracted again. The
     * inbox keeps a sound one. */
    char existing_pk3[INST_PATH];
    if (snprintf(existing_pk3, sizeof existing_pk3, "%s/games/%s/%s.pk3", user, inst_game.game_id, rom.dump->id) <
            (int)sizeof existing_pk3 &&
        inst_assets_verify_pk3(&inst_game, existing_pk3, nullptr, nullptr, 0) == INST_ASSETS_DAMAGED) {
        /* A missing pack reads as damaged too, and there is nothing to remove then. */
        if (remove(existing_pk3) != 0 && errno != ENOENT)
            (void)fprintf(stderr, "%s: cannot replace %s: %s\n", inst_game.game, existing_pk3, strerror(errno));
    }
    inst_rom_free(&rom);
    char err[512] = "";
    if (inst_inbox_stage_rom(user, options->rom, nullptr, 0, err, sizeof err) != 0) {
        (void)fprintf(stderr, "%s: %s\n", inst_game.game, err);
        return EXIT_RUNTIME;
    }
    return 0;
}

/* Takes the menu font from a pack, when it holds both the font and its widths. */
static bool startup_font_from_pack(const char *pk3) {
    InstZip *zip = inst_zip_open(pk3, nullptr, 0);
    if (!zip)
        return false;
    size_t png_size = 0, widths_size = 0;
    void *png = nullptr, *widths = nullptr;
    for (size_t i = 0; i < inst_zip_count(zip); ++i) {
        const char *name = inst_zip_name(zip, i);
        if (!png && strcmp(name, "fonts/hud_font.png") == 0)
            png = inst_zip_extract(zip, i, 1u << 20u, &png_size, nullptr, 0);
        else if (!widths && strcmp(name, "data/ui_hud_font_widths.bin") == 0)
            widths = inst_zip_extract(zip, i, SYS_BOOT_FONT_COUNT, &widths_size, nullptr, 0);
    }
    inst_zip_close(zip);
    bool found = false;
    Pack_Image image = {0};
    const bool measured = widths && widths_size == SYS_BOOT_FONT_COUNT;
    if (png && measured && Pack_PngDecode(png, png_size, &image) == MOTECH_OK) {
        found = Sys_BootFontSet(image.rgba, image.width, image.height, widths);
        Pack_ImageFree(&image);
    }
    free(png);
    free(widths);
    return found;
}

/* The one startup bar of a start that reads no ROM: every stage of it fills a range of the bar (sys_boot_bar.h), from the
 * first check of the packs to the last shader, under a log of the steps and with the live text of the work. */
typedef struct {
    SysBootPlan plan;
    uint64_t last_ns, cost_ns; /* when the last frame ended and what it took */
} StartupBarProgress;

/* The opening extraction screen of a start with files in its inbox or example mods to install (motech/extract_screen.h).
 * Once open it is the one screen of the start, to the end of the shader prewarm whatever the files were, and only its font
 * changes. */
typedef struct {
    MoTechExtractScreen screen;
    bool open;
    bool installed; /* the run installed a pack, so the screen ends on its summary and the press */
    float from, to; /* the part of the bar that the work of now fills */
    uint64_t began_ns, last_ns, cost_ns;
    MoTechExtractSummary summary;
} StartupExtract;

static StartupExtract extract_start;

static int menu_cue_play(uint32_t cue);

/* Sounds the menu whoosh as the screen is dismissed. */
static void extract_whoosh(void *user) {
    (void)user;
    const int status = menu_cue_play(MENU_SOUND_WHOOSH);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "%s: the whoosh was refused: %s\n", inst_game.game, motech_status_name(status));
}

/* The boot font of the frame the screen shows now. */
static const SysBootFont *extract_font(void) {
    return extract_start.screen.theme.font == MOTECH_EXTRACT_BUILTIN_FONT ? Sys_BootFontBuiltin() : Sys_BootFontGet();
}

static void extract_draw(void) {
    const uint64_t began = Sys_Nanoseconds();
    Sys_VideoSetBootExtract(&extract_start.screen, extract_font());
    if (!Sys_VideoDrawExtract())
        (void)fprintf(stderr, "%s: the extraction screen could not be drawn\n", inst_game.game);
    extract_start.last_ns = Sys_Nanoseconds();
    extract_start.cost_ns = extract_start.last_ns > began ? extract_start.last_ns - began : 0;
}

static void extract_close(void) {
    extract_start.open = false;
    Sys_VideoSetBootExtract(nullptr, nullptr);
}

/* Makes the built in font, sized to the target. A run with no window draws nothing. */
static void startup_font_default(void) {
    if (Sys_BootFontBuiltin() || !Sys_Window())
        return;
    uint32_t width = 0, height = 0;
    if (!Sys_RenderTargetSize(&width, &height) || !Sys_BootFontDefault(sys_boot_text_height(width, height)))
        (void)fprintf(stderr, "%s: the built in font of the loading screen could not be made\n", inst_game.game);
}

/* Once the menu font is held, hands it to a screen at its font step, waits out the pause and swaps the font under the same
 * lines and bar. */
static void extract_take_font(void) {
    if (!extract_start.open || extract_start.screen.phase != MOTECH_EXTRACT_FONTS || !Sys_BootFontGet())
        return;
    const MoTechExtractTheme theme = sys_extract_theme();
    if (motech_extract_screen_fonts_ready(&extract_start.screen, &theme) != MOTECH_OK) {
        (void)fprintf(stderr, "%s: the extraction screen refused its theme\n", inst_game.game);
        return;
    }
    while (extract_start.screen.phase == MOTECH_EXTRACT_PAUSE &&
           motech_extract_screen_advance(&extract_start.screen, SYS_EXTRACT_STEP_SECONDS) == MOTECH_OK) {
        extract_draw();
        SDL_Delay(16);
    }
    extract_draw();
}

/* Lets the work that follows fill the bar from where it stands. A screen that was opened again has not shown its bar yet. */
static void extract_span(float to) {
    extract_start.from = fmaxf(extract_start.from, extract_start.screen.fraction);
    extract_start.to = to;
}

/* Gives a screen that was opened again the menu font it showed before, with no second pause. */
static void extract_keep_font(void) {
    const MoTechExtractTheme theme = sys_extract_theme();
    if (motech_extract_screen_fonts_ready(&extract_start.screen, &theme) != MOTECH_OK ||
        motech_extract_screen_advance(&extract_start.screen, MOTECH_EXTRACT_PAUSE_SECONDS) != MOTECH_OK)
        (void)fprintf(stderr, "%s: the extraction screen did not keep its font\n", inst_game.game);
}

/* Opens the screen for a run over that many ROMs of the game and of example mods, and that many rows about the packs. The list
 * keeps a place for each, at most one for every edition of the game, and one place for a run that has none. The first report of
 * the run draws it, so its first picture has text. A screen that shows the look for the ROMs already goes on, and one with a row
 * on it keeps its list. */
static void extract_open(size_t roms, size_t mods, size_t packs) {
    const bool goes_on = extract_start.open;
    if (goes_on && extract_start.screen.rom_count > 0) {
        extract_span(SYS_EXTRACT_PREWARM_FROM);
        return;
    }
    const bool swapped = goes_on && extract_start.screen.phase == MOTECH_EXTRACT_ROMS;
    const float filled = goes_on ? extract_start.screen.fraction : 0.0f;
    extract_start = (StartupExtract){.began_ns = goes_on ? extract_start.began_ns : Sys_Nanoseconds()};
    const MoTechExtractSounds sounds = {.whoosh = extract_whoosh};
    roms = roms < inst_game.dump_count ? roms : inst_game.dump_count;
    size_t slots = roms + mods;
    const float share = slots ? (float)roms / (float)slots : 1.0f; /* the mods fill the rest of the bar */
    slots += packs;
    slots = slots < MOTECH_EXTRACT_MAX_ROMS ? slots : MOTECH_EXTRACT_MAX_ROMS;
    if (motech_extract_screen_init(&extract_start.screen, slots ? slots : 1u, sounds, inst_build_version) != MOTECH_OK) {
        (void)fprintf(stderr, "%s: the extraction screen did not start\n", inst_game.game);
        return;
    }
    if (swapped)
        extract_keep_font();
    extract_start.open = true;
    extract_start.from = filled;
    extract_start.to = filled + (SYS_EXTRACT_PREWARM_FROM - filled) * share;
    startup_font_default();
    Sys_VideoSetBootExtract(&extract_start.screen, extract_font());
}

/* Writes a report under the bar of the screen. Its fraction is that of the work, which fills its part of the bar. False when
 * the screen refused it. */
static bool extract_report(MoTechExtractProgress report) {
    const MoTechExtractPhase phase = extract_start.screen.phase;
    if (phase != MOTECH_EXTRACT_FONTS && phase != MOTECH_EXTRACT_ROMS)
        return true;
    const float part = extract_start.to - extract_start.from;
    report.fraction = extract_start.from + part * sys_progress_clamp(report.fraction);
    return motech_extract_screen_progress(&extract_start.screen, &report) == MOTECH_OK;
}

/* Draws the screen when a frame is due. A menu font that is held already goes on it once it shows the text of a report. */
static void extract_frame(void) {
    if (sys_boot_frame_due(Sys_Nanoseconds(), extract_start.last_ns, extract_start.cost_ns))
        extract_draw();
    extract_take_font();
}

/* Writes a step of the import (inst_step.h) under the bar of the screen. */
static void extract_progress(float fraction, const char *text) {
    InstStep step;
    if (!inst_step_parse(text, &step)) {
        (void)fprintf(stderr, "%s: not a step of an extraction: %s\n", inst_game.game, text);
        return;
    }
    const MoTechExtractProgress progress = {
        .activity = (MoTechExtractActivity)step.activity,
        .file = step.activity == INST_STEP_INDEXING ? nullptr : step.file,
        .done = step.done,
        .total = step.total,
        .rate = step.rate,
        .fraction = fraction,
    };
    if (!extract_report(progress))
        (void)fprintf(stderr, "%s: the extraction screen refused: %s\n", inst_game.game, text);
}

/* Lists a ROM on the screen and draws its row. */
static void extract_row(const char *serial) {
    const int added = motech_extract_screen_add_rom(&extract_start.screen, serial);
    if (added != MOTECH_OK)
        (void)fprintf(stderr, "%s: the extraction screen lists no row for %s: %s\n", inst_game.game, serial,
                      motech_status_name(added));
    extract_draw();
}

/* Says on the screen that the ROM of the last row was not extracted. */
static void extract_row_failed(void) {
    const int failed = motech_extract_screen_fail_rom(&extract_start.screen, nullptr);
    if (failed != MOTECH_OK)
        (void)fprintf(stderr, "%s: the extraction screen marks no failed row: %s\n", inst_game.game, motech_status_name(failed));
    extract_draw();
}

/* Takes the menu font from the ROM itself before it is extracted, unless an installed pack gave it already. */
static bool extract_rom_font(const InstRom *rom, char *err, size_t err_cap) {
    if (Sys_BootFontGet())
        return true;
    uint8_t *rgba = nullptr;
    uint32_t width = 0, height = 0;
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    if (inst_assets_hud_font(rom, &rgba, &width, &height, widths) != 0) {
        Com_Text(err, err_cap, "cannot read the menu font of the ROM: %s", strerror(errno));
        return false;
    }
    const bool held = Sys_BootFontSet(rgba, width, height, widths);
    free(rgba);
    if (!held)
        Com_Text(err, err_cap, "the menu font of the ROM cannot be set");
    return held;
}

/* Adds an installed pack to what the screen says was extracted. */
static void extract_count(const char *pk3) {
    InstZip *zip = inst_zip_open(pk3, nullptr, 0);
    if (zip) {
        extract_start.summary.assets += (uint32_t)inst_zip_count(zip);
        inst_zip_close(zip);
    }
    SDL_PathInfo info;
    if (SDL_GetPathInfo(pk3, &info))
        extract_start.summary.bytes += info.size;
}

/* The importer's own extraction, which the screen's one stands in front of. */
static int (*rom_extract)(const void *media, const char *user, InstImportProgressFn progress, void *progress_ctx,
                          char *out_pk3, size_t out_cap, char *err, size_t err_cap, void *ctx);

/* Extracts one ROM with its row on the screen. The row stands before the first one gives the screen its font. */
static int extract_rom(const void *media, const char *user, InstImportProgressFn progress, void *progress_ctx,
                       char *out_pk3, size_t out_cap, char *err, size_t err_cap, void *ctx) {
    const InstRom *rom = media;
    char serial[SYS_ROM_SERIAL_MAX];
    Sys_RomSerial(rom->dump, serial, sizeof serial);
    extract_row(serial);
    int result = -1;
    if (extract_rom_font(rom, err, err_cap)) {
        extract_take_font();
        result = rom_extract(media, user, progress, progress_ctx, out_pk3, out_cap, err, err_cap, ctx);
    }
    if (result == 0)
        extract_count(out_pk3);
    else
        extract_row_failed();
    return result;
}

/* The importer of a start: the game's, with the screen in front of each extraction. */
static InstPackImporter startup_importer(void) {
    InstPackImporter importer = inst_ragewars_importer(&inst_game);
    rom_extract = importer.extract_pk3;
    importer.extract_pk3 = extract_rom;
    return importer;
}

/* Ends the screen of the start. One that installed a pack or names one that did not load completes and is held for the press,
 * where there is a screen to show it on. */
static void extract_finish(bool hold) {
    if (!extract_start.open)
        return;
    const bool failures = extract_start.screen.failures > 0;
    if (!extract_start.installed && !failures) {
        extract_close();
        return;
    }
    extract_start.summary.seconds = (double)(Sys_Nanoseconds() - extract_start.began_ns) * 1e-9;
    const int completed = failures ? motech_extract_screen_stop(&extract_start.screen)
                                   : motech_extract_screen_complete(&extract_start.screen, &extract_start.summary);
    if (completed != MOTECH_OK) {
        (void)fprintf(stderr, "%s: the extraction screen did not complete: %s\n", inst_game.game,
                      motech_status_name(completed));
        extract_close();
        return;
    }
    extract_draw();
    extract_close();
    if (hold)
        UI_UnpackHoldArm(&extract_start.screen, extract_font());
}

/* Draws the bar at a stage's own progress with the live text of the work, in the font held now. False when the frame could
 * not be drawn. */
static bool startup_bar_draw(StartupBarProgress *p, SysBootStage stage, float local, const char *activity) {
    const uint64_t began = Sys_Nanoseconds();
    SysBootLog log;
    sys_boot_log(&p->plan, sys_boot_fraction(&p->plan, stage, local), &log);
    sys_boot_log_live(&log, activity, began / 1000000u);
    Sys_VideoSetBootFont(Sys_BootFontNow());
    const bool drawn = Sys_VideoDrawLoadingBar(&log);
    p->last_ns = Sys_Nanoseconds();
    p->cost_ns = p->last_ns > began ? p->last_ns - began : 0;
    return drawn;
}

/* Shows a report on the extraction screen when one is open, else on the bar. */
static void startup_bar_progress(float frac, const char *stage, void *ctx) {
    StartupBarProgress *p = (StartupBarProgress *)ctx;
    if (extract_start.open) {
        extract_progress(frac, stage);
        extract_frame();
        return;
    }
    if (sys_boot_frame_due(Sys_Nanoseconds(), p->last_ns, p->cost_ns))
        (void)startup_bar_draw(p, SYS_BOOT_STAGE_VERIFY, frac, stage);
}

/* The ROMs in the ROM folders whose example mod is missing or out of date (moa_example_mods.h), from mods_find to
 * mods_install. */
static MoaModsScan mods_found;

/* The mods name their work as the screen does. */
static_assert((int)MOA_MODS_READING == (int)MOTECH_EXTRACT_READING);
static_assert((int)MOA_MODS_UNPACKING == (int)MOTECH_EXTRACT_UNPACKING);
static_assert((int)MOA_MODS_WRITING == (int)MOTECH_EXTRACT_WRITING);
static_assert((int)MOA_MODS_CHECKING == (int)MOTECH_EXTRACT_CHECKING);
static_assert((int)MOA_MODS_INDEXING == (int)MOTECH_EXTRACT_INDEXING);

/* Names the folders of the mods. The ROM folder is written to the buffer. */
static MoaModsFolders mods_folders(char roms[INST_PATH]) {
    const char *extra = extra_rom_dir();
    Com_Text(roms, INST_PATH, "%s/roms", user_dir);
    return (MoaModsFolders){.roms = roms, .extra_roms = extra && extra[0] ? extra : nullptr, .user = user_dir};
}

/* Writes a report of the mods under the bar of the screen. */
static void mods_report(const MoaModsProgress *at) {
    char file[INST_STEP_FILE_CAP];
    const bool named = at->file && at->activity != MOA_MODS_INDEXING;
    if (named)
        inst_step_file(file, at->file);
    const MoTechExtractProgress report = {
        .activity = (MoTechExtractActivity)at->activity,
        .file = named ? file : nullptr,
        .done = at->done,
        .total = at->total,
        .rate = at->rate,
        .fraction = at->fraction,
    };
    if (!extract_report(report))
        (void)fprintf(stderr, "%s: the extraction screen refused step %d of the mods at %s\n", inst_game.game,
                      (int)at->activity, named ? file : "no file");
}

/* Shows the look for the ROMs on the extraction screen, once it takes longer than a player would notice. */
static bool mods_find_progress(const MoaModsProgress *progress, void *ctx) {
    const uint64_t *began = ctx;
    if (!extract_start.open) {
        if (Sys_Nanoseconds() - *began < SYS_EXTRACT_SCAN_QUIET_NS)
            return true;
        extract_open(0u, 0u, 0u);
        extract_span(SYS_EXTRACT_SCAN_TO);
    }
    mods_report(progress);
    extract_frame();
    return true;
}

/* The pack that the scan takes a file of this name for, or nullptr. */
static const char *mods_pack_of(const char *name) {
    for (size_t k = 0; k < mods_found.count; k++) {
        const char *slash = strrchr(mods_found.roms[k].path, '/');
        if (slash && !strcmp(slash + 1, name))
            return mods_found.roms[k].id;
    }
    return nullptr;
}

/* Logs one name of the ROM folder, when it is a file of that folder itself. */
static void mods_note_file(const char *roms, const char *name) {
    char path[INST_PATH];
    SDL_PathInfo info;
    if (strchr(name, '/') || snprintf(path, sizeof path, "%s/%s", roms, name) >= (int)sizeof path)
        return;
    if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE)
        return;
    const unsigned long long size = info.size;
    const char *pack = mods_pack_of(name);
    if (pack)
        Com_Note("mods: %s: %llu bytes, taken for the pack %s", name, size, pack);
    else
        Com_Note("mods: %s: %llu bytes, no mod pack waits for it", name, size);
}

/* Logs each file of the ROM folder with its size and whether the scan takes it for a pack, for a player to send. */
static void mods_note(const char *roms) {
    int count = 0;
    char **names = SDL_GlobDirectory(roms, nullptr, 0, &count);
    for (int i = 0; names && i < count; i++)
        mods_note_file(roms, names[i]);
    SDL_free((void *)names);
}

/* Finds the ROMs of the example mods. It reads no file again that it knows, and none at all with every mod up to date. */
static void mods_find(void) {
    char roms[INST_PATH];
    const MoaModsFolders folders = mods_folders(roms);
    uint64_t began = Sys_Nanoseconds();
    mods_found = (MoaModsScan){0};
    const MoaModsStatus status = moa_mods_scan(&folders, mods_find_progress, &began, &mods_found);
    if (status == MOA_MODS_OK) {
        mods_note(roms);
        return;
    }
    (void)fprintf(stderr, "mods: no ROM is taken from %s (%d): %s\n", roms, (int)status, mods_found.message);
    mods_found.count = 0;
}

/* Ends the row of a mod, which says when it was refused. */
static void mods_row_end(const MoaModsRom *row) {
    if (row && row->state == MOA_MODS_REFUSED)
        extract_row_failed();
}

/* Shows the install of a mod under a row of its own. */
static bool mods_install_progress(const MoaModsProgress *progress, void *ctx) {
    const MoaModsRom **row = ctx;
    mods_report(progress);
    if (progress->rom && progress->rom != *row) {
        mods_row_end(*row);
        *row = progress->rom;
        extract_row(progress->rom->serial);
    }
    extract_frame();
    return true;
}

/* Installs the mods of a scan. The session log names each, and stderr those that are not installed. */
static void mods_run(MoaModsScan *scan) {
    char roms[INST_PATH];
    const MoaModsFolders folders = mods_folders(roms);
    const MoaModsRom *row = nullptr;
    extract_span(SYS_EXTRACT_PREWARM_FROM);
    const MoaModsStatus status = moa_mods_install(&folders, scan, mods_install_progress, (void *)&row);
    mods_row_end(row);
    for (size_t i = 0; i < scan->count; ++i) {
        const MoaModsRom *rom = &scan->roms[i];
        if (rom->state != MOA_MODS_INSTALLED) {
            (void)fprintf(stderr, "mods: %s is not installed from %s: %s\n", rom->id, rom->path, rom->message);
            continue;
        }
        Com_Note("mods: installed %s from %s", rom->pack_path, rom->path);
        extract_start.summary.assets += rom->assets;
        extract_start.summary.bytes += rom->bytes;
        extract_start.installed = true;
    }
    if (status != MOA_MODS_OK)
        (void)fprintf(stderr, "mods: not every mod is installed (%d)\n", (int)status);
}

/* Installs the mods that mods_find found, before the packs mount. A mod that is refused says why and leaves the others, the
 * game and its own older pack as they are. */
static void mods_install(void) {
    if (mods_found.count == 0)
        return;
    mods_run(&mods_found);
    mods_found.count = 0;
}

/* Makes the pack of one mod again, which mods_install then leaves alone. */
static bool mods_repair(const MoaModsRom *rom) {
    static MoaModsScan one;
    one = (MoaModsScan){.count = 1, .roms = {*rom}};
    one.roms[0].state = MOA_MODS_PENDING;
    mods_run(&one);
    size_t left = 0;
    for (size_t i = 0; i < mods_found.count; ++i) {
        if (strcmp(mods_found.roms[i].id, rom->id) != 0)
            mods_found.roms[left++] = mods_found.roms[i];
    }
    mods_found.count = left;
    return one.roms[0].state == MOA_MODS_INSTALLED;
}

typedef struct {
    const SysOptions *options;
    const char *base;
    int exit_code;
} StartupInboxCtx;

static bool first_run_import_cb(const char *rom_path, char *err, size_t err_cap, void *ctx) {
    (void)ctx;
    InstRom rom;
    if (inst_rom_load(&rom, &inst_game, rom_path) != INST_ROM_SUPPORTED) {
        Com_Text(err, err_cap, "%s", rom.message[0] ? rom.message : "Unsupported ROM file");
        inst_rom_free(&rom);
        return false;
    }
    inst_rom_free(&rom);
    if (inst_inbox_stage_rom(user_dir, rom_path, nullptr, 0, err, err_cap) != 0)
        return false;
    const InstPackImporter importer = startup_importer();
    InstInboxResult res = {0};
    StartupBarProgress bar = {.plan = sys_boot_plan()};
    mods_find();
    extract_open(inst_inbox_pending_roms(user_dir, nullptr, &importer, 1), mods_found.count, 0u);
    if (inst_inbox_process(user_dir, nullptr, &importer, 1, startup_bar_progress, &bar, &res) != 0) {
        extract_close();
        Com_Text(err, err_cap, "%s", res.error[0] ? res.error : "Extraction failed");
        return false;
    }
    if (res.installed_count + res.current_count == 0) {
        extract_close();
        Com_Text(err, err_cap, "%s",
                 res.rejected_count ? res.rejected[0].reason : "Selected file is not a supported ROM");
        return false;
    }
    extract_start.installed = res.installed_count > 0;
    mods_install();
    return true;
}

static char boot_cpak_path[INST_PATH];

/**
 * Ends a start whose ROM could not be extracted and that has no pack that plays.
 *
 * @param s The start. Receives its exit code.
 * @param error Why the extraction failed.
 */
static void startup_unpack_failed(StartupInboxCtx *s, const char *error) {
    extract_close();
    if (!Sys_CrashDetectHeadless())
        (void)Sys_PrepackNotice("The game data could not be extracted", error, true);
    s->exit_code = EXIT_RUNTIME;
}

/**
 * Runs the inbox behind the extraction screen, which is open.
 *
 * @param bar The progress of the start, which reports to the screen while it is open.
 * @param res Receives the result.
 * @return False when the run failed.
 */
static bool inbox_run(StartupBarProgress *bar, InstInboxResult *res) {
    const InstPackImporter importer = startup_importer();
    const bool failed =
        inst_inbox_process(user_dir, extra_rom_dir(), &importer, 1, startup_bar_progress, bar, res) != 0;
    if (failed)
        (void)fprintf(stderr, "%s: %s\n", inst_game.game, res->error);
    if (!failed && res->installed_count > 0)
        extract_start.installed = true;
    if (res->last_cpak_path[0])
        Com_Text(boot_cpak_path, sizeof boot_cpak_path, "%s", res->last_cpak_path);
    return !failed;
}

/**
 * Installs the ROMs of the inbox behind the extraction screen, which stays open for the rest of a start that goes on. A
 * failed update leaves an installed pack whole, so a start with one that plays goes on.
 *
 * @param s The start. Receives the exit code.
 * @param bar The progress of the start, which reports to the screen while it is open.
 * @param res Receives the result.
 * @param playable True when an installed pack plays.
 * @return False when the start ends here.
 */
static bool startup_unpack(StartupInboxCtx *s, StartupBarProgress *bar, InstInboxResult *res, bool playable) {
    const InstPackImporter importer = inst_ragewars_importer(&inst_game);
    extract_open(inst_inbox_pending_roms(user_dir, extra_rom_dir(), &importer, 1), mods_found.count, 0u);
    if (inbox_run(bar, res) || playable)
        return true;
    startup_unpack_failed(s, res->error);
    return false;
}

/* ---- The audit of the packs ---- */

/* The packs of the start (inst_packs.h) and how each one stands. */
typedef struct {
    InstPacks packs;
    InstPackImporter importer;
    MoTechPackResult results[INST_PACKS_COUNT];
    bool told[INST_PACKS_COUNT]; /* the screen names the pack as one that did not load */
    char reasons[INST_PACKS_COUNT][MOTECH_EXTRACT_TEXT_CAP]; /* why the game refused to mount it, "" else */
    StartupBarProgress *bar;
    InstInboxResult *inbox;
} StartupPacks;

static StartupPacks startup_packs;

/* Makes a pack again for the audit. */
static int packs_extract(void *ctx, size_t pack, const MoaModsRom *rom) {
    const StartupPacks *p = ctx;
    const bool made = pack == INST_PACK_RAGE_WARS ? inbox_run(p->bar, p->inbox) : mods_repair(rom);
    return made ? MOTECH_OK : MOTECH_ERR_IO;
}

/* What the screen says of a pack that lacks something. */
typedef struct {
    MoTechExtractFailure row;
    const char *items[MOTECH_PACK_ITEMS_MAX];
    char rom[SYS_ROM_SERIAL_MAX + 64];
} PackFault;

/* Names the ROM that a pack is made from. An optional pack takes any release of its game, so the game names it. */
static void packs_rom_name(const StartupPacks *p, size_t pack, char *out, size_t capacity) {
    if (pack != INST_PACK_RAGE_WARS) {
        Com_Text(out, capacity, "%s", inst_packs_entry(pack)->title);
        return;
    }
    /* Two editions share a serial, so the label tells them apart. It starts with the country, which the serial ends on. */
    const InstDump *dump = inst_packs_edition(&p->packs, &p->results[pack]);
    char name[SYS_ROM_SERIAL_MAX];
    Sys_RomSerial(dump, name, sizeof name);
    if (strncmp(dump->label, "USA ", 4) == 0)
        Com_Text(out, capacity, "%s %s", name, dump->label + 4);
    else
        Com_Text(out, capacity, "%s", name);
}

static void packs_fault(const StartupPacks *p, size_t pack, PackFault *out) {
    const MoTechPackResult *result = &p->results[pack];
    const MoTechPackEntry *entry = inst_packs_entry(pack);
    *out = (PackFault){.row = {.pack = entry->title,
                               .missing = result->missing,
                               .corrupt = result->corrupt,
                               .items = out->items,
                               .item_count = result->item_count,
                               .essential = entry->need == MOTECH_PACK_ESSENTIAL}};
    if (result->whole)
        out->row.fault = result->status == MOTECH_ERR_NOT_FOUND ? MOTECH_EXTRACT_FAULT_PACK_MISSING
                                                                : MOTECH_EXTRACT_FAULT_PACK_CORRUPT;
    for (size_t i = 0; i < result->item_count; ++i)
        out->items[i] = result->items[i];
    out->row.reason = result->whole && p->reasons[pack][0] ? p->reasons[pack] : nullptr;
    packs_rom_name(p, pack, out->rom, sizeof out->rom);
    out->row.rom = result->rom_found ? nullptr : out->rom;
}

/* Names a row that the screen refused on stderr. */
static void packs_row(const char *what, const char *title, int status) {
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "%s: the extraction screen has no %s row for %s: %s\n", inst_game.game, what, title,
                      motech_status_name(status));
}

/* Lists the packs that did not load on the screen and on stderr, each one once. */
static void packs_tell(StartupPacks *p) {
    enum { ROWS_MOST = MOTECH_EXTRACT_FAILURE_ROWS };
    size_t rows = 0;
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i) {
        const size_t files = p->results[i].missing + p->results[i].corrupt;
        if (p->results[i].state == MOTECH_PACK_FAILED && !p->told[i])
            rows += files < ROWS_MOST ? files + 1u : ROWS_MOST;
    }
    if (rows == 0)
        return;
    extract_open(0u, mods_found.count, rows + 1u); /* and one for the ROMs that were not found */
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i) {
        if (p->results[i].state != MOTECH_PACK_FAILED || p->told[i])
            continue;
        PackFault fault;
        packs_fault(p, i, &fault);
        (void)fprintf(stderr, "packs: %s did not load (%s), files missing: %zu, corrupt: %zu, the first is %s\n", fault.row.pack,
                      motech_status_name(p->results[i].status), fault.row.missing, fault.row.corrupt,
                      fault.row.item_count ? fault.items[0] : "the pack");
        packs_row("failure", fault.row.pack, motech_extract_screen_add_failure(&extract_start.screen, &fault.row));
        p->told[i] = true;
    }
    extract_draw();
    extract_take_font();
}

/* Makes one pack again from its ROM, with the fault and the ROM that stays on the screen. */
static void packs_repair(StartupPacks *p, size_t pack) {
    PackFault fault;
    packs_fault(p, pack, &fault);
    if (p->results[pack].state == MOTECH_PACK_FAILED)
        packs_row("repair", fault.row.pack, motech_extract_screen_add_repair(&extract_start.screen, &fault.row));
    extract_draw();
    MoTechPackResult *result = &p->results[pack];
    const int status = inst_packs_repair(&p->packs, pack, result);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "packs: %s is not audited: %s\n", fault.row.pack, motech_status_name(status));
    if (result->state == MOTECH_PACK_READY && result->reextract_status == MOTECH_OK)
        packs_row("ROM", fault.row.pack, motech_extract_screen_add_kept(&extract_start.screen, fault.rom));
}

/* Makes every pack again that lacks a file and whose ROM is there. A Rage Wars that stays broken ends the start, so no other
 * pack is worth the wait then. Returns whether one was tried. */
static bool packs_repair_all(StartupPacks *p) {
    enum { RAGE_WARS_ROWS = 2, MOD_ROWS = 3 }; /* the fault and the ROM, and for a mod its extraction too */
    bool repair[INST_PACKS_COUNT] = {false};
    size_t rows = 0;
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i) {
        repair[i] = inst_packs_repairable(&p->packs, i, &p->results[i]);
        if (repair[i])
            rows += i == INST_PACK_RAGE_WARS ? (size_t)RAGE_WARS_ROWS : (size_t)MOD_ROWS;
    }
    if (rows == 0)
        return false;
    const size_t roms = repair[INST_PACK_RAGE_WARS] ? inst_inbox_pending_roms(user_dir, extra_rom_dir(), &p->importer, 1) : 0u;
    extract_open(roms, mods_found.count, rows);
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i) {
        if (repair[i])
            packs_repair(p, i);
        if (p->results[INST_PACK_RAGE_WARS].state == MOTECH_PACK_FAILED)
            break;
    }
    return true;
}

/* A pack whose lost files the player's own stand in for plays as a whole one does. */
static InstAssetsStatus packs_settle(const StartupPacks *p, InstAssets *assets, InstAssetsStatus status) {
    const MoTechPackResult *rage = &p->results[INST_PACK_RAGE_WARS];
    const bool covered = status == INST_ASSETS_DAMAGED && rage->state == MOTECH_PACK_READY && rage->covered > 0;
    return covered ? inst_assets_check_covered(assets, &inst_game, user_dir) : status;
}

/**
 * Looks at the files of every installed pack and makes those again that lack one and whose ROM is there.
 *
 * @param bar The progress of the start.
 * @param res Receives the result of the inbox when it runs.
 * @param base The program folder.
 * @param assets The installed data, checked again after an extraction.
 * @return What is wrong with the installed data.
 */
static InstAssetsStatus packs_audit(StartupBarProgress *bar, InstInboxResult *res, const char *base, InstAssets *assets) {
    StartupPacks *p = &startup_packs;
    *p = (StartupPacks){.importer = inst_ragewars_importer(&inst_game), .bar = bar, .inbox = res};
    const char *mod = engine ? Sys_CvarText(motech_engine_cvars(engine), SYS_CVAR_FS_GAME) : nullptr;
    p->packs = (InstPacks){.game = &inst_game,
                           .importer = &p->importer,
                           .user = user_dir,
                           .extra_roms = extra_rom_dir(),
                           .mod = mod ? mod : "",
                           .extract = packs_extract,
                           .ctx = p};
    const int status = inst_packs_look(&p->packs, p->results);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "packs: the installed packs are not audited: %s\n", motech_status_name(status));
    /* A program that brings its own packs has the one that the user folder lost. */
    MoTechPackResult *rage = &p->results[INST_PACK_RAGE_WARS];
    const bool gone = rage->state == MOTECH_PACK_FAILED && rage->whole && rage->status == MOTECH_ERR_NOT_FOUND;
    if (gone && assets->status == INST_ASSETS_OK && assets->predistributed)
        *rage = (MoTechPackResult){.state = MOTECH_PACK_READY};
    if (!packs_repair_all(p))
        return packs_settle(p, assets, assets->status);
    return packs_settle(p, assets, inst_assets_check(assets, &inst_game, user_dir, base));
}

/**
 * Ends a start without Rage Wars: the screen names what is missing or broken, and a press of any button exits. A run with no
 * screen says it on stderr.
 *
 * @param s The start. Receives its exit code.
 * @return The start ended.
 */
static Sys_StartupResult packs_stop(StartupInboxCtx *s) {
    packs_tell(&startup_packs);
    (void)fprintf(stderr, "%s: Rage Wars is required to play. Put your ROM into %s/roms to extract it again\n", inst_game.game,
                  user_dir);
    s->exit_code = EXIT_USER;
    const int stopped = motech_extract_screen_stop(&extract_start.screen);
    if (stopped != MOTECH_OK) {
        (void)fprintf(stderr, "%s: the extraction screen did not stop: %s\n", inst_game.game, motech_status_name(stopped));
        s->exit_code = EXIT_RUNTIME;
    } else {
        extract_draw();
        const bool pressed = !Sys_CrashDetectHeadless() && !IN_RunnerActive() && Sys_PrepackWaitPress(extract_draw);
        if (pressed && motech_extract_screen_press(&extract_start.screen) != MOTECH_EXTRACT_PRESS_EXIT)
            (void)fprintf(stderr, "%s: the press did not exit the extraction screen\n", inst_game.game);
    }
    extract_close();
    return SYS_STARTUP_ENDED;
}

/* Names the optional packs that hold every file and that the game refused as it mounted them, with the reason of the loader when known. */
static void packs_mounted(StartupPacks *p) {
    bool refused = false;
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i) {
        const char *id = inst_packs_entry(i)->id;
        bool taken = i == INST_PACK_RAGE_WARS || p->results[i].state != MOTECH_PACK_READY;
        for (size_t k = 0; !taken && k < Pack_AdditiveCount(); ++k)
            taken = !strcmp(Pack_AdditiveAt(k)->id, id);
        if (taken)
            continue;
        const char *why = Pack_AdditiveRefusal(id);
        if (why) {
            (void)fprintf(stderr, "packs: %s was refused as it mounted: %s\n", inst_packs_entry(i)->title, why);
            inst_packs_refuse(&p->packs, i, why, &p->results[i], p->reasons[i], sizeof p->reasons[i]);
            refused = true;
            continue;
        }
        char archive[64];
        Com_Text(archive, sizeof archive, "packs/%s/%s.rompack", id, id);
        refused = motech_pack_result_fail(&p->results[i], archive, MOTECH_ERR_FORMAT) == MOTECH_OK || refused;
        p->results[i].rom_found = true; /* its ROM made this very pack, so it is not what is missing */
    }
    if (!refused)
        return;
    if (!extract_start.open) {
        extract_open(0u, 0u, 1u);
        if (Sys_BootFontGet())
            extract_keep_font();
    }
    packs_tell(p);
}

/**
 * Opens an installed pack: its levels get their light and the start goes on to the assets, on the screen the start has.
 *
 * @param bar The loading bar of a start with no extraction screen.
 * @param assets The installed pack.
 */
static void startup_open(StartupBarProgress *bar, const InstAssets *assets) {
    extract_span(SYS_EXTRACT_PREWARM_FROM);
    /* The inbox lights the packs it installs. One of an older version of the game has no light yet, or light of other files. A
     * level without it shows its original light. */
    char unlit[512] = "";
    if (inst_assets_light(&inst_game, user_dir, startup_bar_progress, bar, unlit, sizeof unlit) != 0)
        (void)fprintf(stderr, "%s: the levels keep their original light: %s\n", inst_game.game, unlit);
    const char *slash = strrchr(assets->cart, '/');
    const char *cart = slash ? slash + 1 : assets->cart;
    if (extract_start.open) {
        char step[INST_STEP_TEXT_CAP];
        inst_step_counted(step, INST_STEP_CHECKING, cart, 1, 1);
        extract_progress(1.0f, step);
        extract_draw();
        return;
    }
    char opening[SYS_BOOT_TEXT_MAX + 1];
    Com_Text(opening, sizeof opening, "Opening %.48s", cart);
    (void)startup_bar_draw(bar, SYS_BOOT_STAGE_ASSETS, 0.0f, opening);
    Sys_VideoSetBootSteps(&bar->plan);
}

/**
 * Asks for a ROM, since no installed pack plays. A run with no screen ends instead.
 *
 * @param s The start. Receives its exit code.
 * @param st What is wrong with the installed data.
 * @param assets The installed data.
 * @param res Result of the inbox.
 * @return How the start goes on.
 */
static Sys_StartupResult startup_first_run(StartupInboxCtx *s, InstAssetsStatus st, const InstAssets *assets,
                                           const InstInboxResult *res) {
    refuse_unreadable_data(st, assets);
    /* No pack installed yet: headless/CLI exits cleanly with EXIT_USER; interactive shows authentic screen. */
    if (Sys_CrashDetectHeadless()) {
        s->exit_code = missing_data(false, user_dir, assets);
        return SYS_STARTUP_ENDED;
    }
    /* ROM files that give no game say why, on every start. Else a refused Controller Pak, stale data, or a pack that is none
     * of the game's, says why the screen is back. */
    const InstPackImporter importer = inst_ragewars_importer(&inst_game);
    char refusal[512] = "";
    const char *notice = nullptr;
    if (inst_inbox_refusal(user_dir, extra_rom_dir(), &importer, 1, refusal, sizeof refusal))
        notice = refusal;
    else if (res->rejected_count > 0)
        notice = res->rejected[0].reason;
    else if (st == INST_ASSETS_OLDER || st == INST_ASSETS_DAMAGED)
        notice = assets->message;
    switch (Sys_FirstRunPromptRom(inst_game.dumps, inst_game.dump_count, notice, first_run_import_cb, s)) {
    case SYS_FIRST_RUN_IMPORTED:
        return SYS_STARTUP_READY;
    case SYS_FIRST_RUN_LEFT:
        s->exit_code = EXIT_USER;
        return SYS_STARTUP_ENDED;
    case SYS_FIRST_RUN_FAILED:
        break;
    }
    s->exit_code = EXIT_RUNTIME;
    return SYS_STARTUP_FAILED;
}

/* Runs inside Sys_VideoInit right after GPU opens and right before Sys_PrewarmPipelines(). */
static Sys_StartupResult startup_inbox_task(void *ctx) {
    StartupInboxCtx *s = (StartupInboxCtx *)ctx;
    const InstPackImporter importer = inst_ragewars_importer(&inst_game);
    InstInboxResult res = {0};
    bool pending = inst_inbox_has_pending(user_dir, extra_rom_dir(), &importer, 1);
    StartupBarProgress bar = {.plan = sys_boot_plan()};

    /* The screen has text from its first frame: the built in font, and an installed pack gives the menu font now. Packs
     * and ROM both missing show nothing, the first run screen follows. */
    InstAssets assets;
    InstAssetsStatus st = inst_assets_check(&assets, &inst_game, user_dir, s->base);
    const bool playable = st == INST_ASSETS_OK;
    if (playable)
        (void)startup_font_from_pack(assets.cart);
    if (playable || pending) {
        startup_font_default();
        mods_find();
    }
    st = packs_audit(&bar, &res, s->base, &assets);
    if (inst_packs_verdict(&startup_packs.packs, startup_packs.results) == MOTECH_PACK_EXIT)
        return packs_stop(s);
    pending = pending && inst_inbox_has_pending(user_dir, extra_rom_dir(), &importer, 1);
    if (pending) {
        if (!startup_unpack(s, &bar, &res, playable))
            return SYS_STARTUP_ENDED;
        st = packs_settle(&startup_packs, &assets, inst_assets_check(&assets, &inst_game, user_dir, s->base));
    } else if (mods_found.count > 0) {
        extract_open(0u, mods_found.count, 0u);
    } else if (playable && !extract_start.open) {
        (void)startup_bar_draw(&bar, SYS_BOOT_STAGE_VERIFY, 0.0f, "Checking the installed game packs");
    }
    if (st != INST_ASSETS_OK) {
        extract_close();
        return startup_first_run(s, st, &assets, &res);
    }
    mods_install();
    packs_tell(&startup_packs);
    startup_open(&bar, &assets);
    (void)inst_content_adopt(&inst_game, user_dir); /* so that ADD CONTENT knows the packs this start found or made */
    return SYS_STARTUP_READY;
}

#if !defined(__ANDROID__)

/** The crash reporter's folders for this run and the configuration built from them. */
typedef struct EntryCrash {
    ShimmyPaths paths;
    char log_path[INST_PATH];
    Sys_CrashConfig config;
} EntryCrash;

/**
 * Builds the crash reporter configuration: the install mode's crash folder and the session log in the user folder.
 *
 * @param user_option The --user-dir value, or nullptr.
 * @param headless True when no dialog may open.
 * @param crash Receives the configuration.
 * @param err Receives the refusal text.
 * @param err_size Size of the error buffer.
 * @return True when the folders resolved.
 */
static bool crash_config(const char *user_option, bool headless, EntryCrash *crash, char *err, size_t err_size) {
    if (!inst_shimmy_paths(user_option, &crash->paths, err, err_size))
        return false;
    if (snprintf(crash->paths.crash_dir, sizeof crash->paths.crash_dir, "%s/crashes", crash->paths.user_dir) >=
        (int)sizeof crash->paths.crash_dir) {
        Com_Text(err, err_size, "crash: crash folder path too long: %.400s", crash->paths.user_dir);
        return false;
    }
    if (snprintf(crash->log_path, sizeof crash->log_path, "%s/logs/%s.log", crash->paths.user_dir, inst_game.game) >=
        (int)sizeof crash->log_path) {
        Com_Text(err, err_size, "crash: session log path too long: %.400s", crash->paths.user_dir);
        return false;
    }
    crash->config = (Sys_CrashConfig){
        .game = inst_shimmy_game(),
        .build_commit = inst_game.version,
        .crash_dir = crash->paths.crash_dir,
        .log_path = crash->log_path,
        .headless = headless,
        .show_pending = true,
        .helper = !(user_option && user_option[0]),
    };
    return true;
}

/**
 * Shows the last run's report and captures this one. A second call while installed does nothing.
 *
 * @param user_option The --user-dir value, or nullptr.
 * @param headless True when no dialog may open.
 */
static void install_crash_reporter(const char *user_option, bool headless) {
    static EntryCrash crash;
    char err[512];
    if (Sys_CrashIsInstalled())
        return;
    if (!crash_config(user_option, headless, &crash, err, sizeof err)) {
        (void)fprintf(stderr, "crash: the capture is off: %s\n", err);
        return;
    }
    (void)Sys_CrashInstall(&crash.config);
}

/**
 * Runs the uninstaller, except for the deb's folder, which apt owns.
 *
 * @param argc Argument count.
 * @param argv Arguments.
 * @return The exit code when an uninstall ran, or a negative number when this is no uninstall.
 */
static int uninstall_main(int argc, char **argv) {
    ShimmyUninstallArgs args;
    char err[256];
    if (!shimmy_uninstall_parse_args(argc, argv, &args, err, sizeof err) || !args.uninstall)
        return inst_setup_uninstall(inst_shimmy_game(), argc, argv);
#ifndef _WIN32
    const char *dir = args.install_dir[0] ? args.install_dir : SDL_GetBasePath();
    static const char *const roots[] = {"/usr/", "/bin/", "/sbin/", "/lib/"};
    for (size_t i = 0; dir && i < sizeof roots / sizeof roots[0]; ++i) {
        if (!strncmp(dir, roots[i], strlen(roots[i]))) {
            (void)fprintf(stderr, "uninstall: %s belongs to the system package: run apt remove monkeywars\n", dir);
            return 1;
        }
    }
#endif
    return inst_setup_uninstall(inst_shimmy_game(), argc, argv);
}

#endif

/**
 * Ends a start that has no usable user folder in the crash reporter, which then keeps its record and its log in the
 * standard folder.
 *
 * @param path The folder asked for, or nullptr for the standard one.
 * @param error Why it cannot be used.
 */
[[noreturn]] static void fail_user_folder(const char *path, const char *error) {
#if !defined(__ANDROID__)
    static EntryCrash crash;
    char why[512];
    if (crash_config(nullptr, Sys_CrashDetectHeadless(), &crash, why, sizeof why)) {
        if (!inst_user_prepare(crash.paths.user_dir))
            Sys_TeeStderr(crash.log_path);
        (void)Sys_CrashInstall(&crash.config);
    } else {
        (void)fprintf(stderr, "crash: the capture is off: %s\n", why);
    }
#endif
    Sys_CrashFatal("user folder unavailable", path && path[0] ? path : "(standard folder)", error);
}

/**
 * Creates the folders of the user folder. A portable start also carries over what an earlier release left, as Setup does.
 * A start that can do neither ends here.
 *
 * @param user User folder.
 * @param unpacked Program folder of a portable start, or nullptr for any other start.
 */
static void prepare_user(const char *user, const char *unpacked) {
    char error[512];
    if (inst_user_prepare_game(user, inst_game.game_id)) {
        Com_Text(error, sizeof error, "cannot create the user folder: %s", strerror(errno));
        fail_user_folder(user, error);
    }
    if (unpacked && !inst_upgrade_carry(unpacked, user, error, sizeof error)) {
        fail_user_folder(user, error);
    }
}

/**
 * Finds the user folder: --user-dir, the portable folder, RECOMPLAUNCHER_DATA, else the standard folder.
 *
 * @param options Parsed options, the portable folder may change user_dir.
 * @param base Program folder.
 * @param user Receives the user folder.
 * @param capacity Size of the user buffer.
 * @return 0 on success, an exit code otherwise after saying why.
 */
static int resolve_user(SysOptions *options, const char *base, char *user, size_t capacity) {
    static char portable[INST_PATH];
    char error[512];
    const char *launcher = getenv("RECOMPLAUNCHER_DATA");
    /* RECOMPLAUNCHER_DATA keeps priority over a portable.txt marker. Only --portable beats it. */
    const bool launched = launcher && launcher[0];
    const bool chosen = options->user_dir && options->user_dir[0];
    const bool launcher_wins = launched && !options->portable;
    const bool unpacked = !launcher_wins && !chosen && inst_portable_requested(base, options->portable);
    if (unpacked) {
        if (inst_portable_user_dir(base, portable, sizeof portable)) {
            (void)fprintf(stderr, "%s: portable folder is too long: %s\n", inst_game.game, base);
            return EXIT_RUNTIME;
        }
        options->user_dir = portable;
    }
    if (inst_shimmy_user_dir(options->user_dir, user, capacity, error, sizeof error)) {
        fail_user_folder(options->user_dir, error);
    }
    prepare_user(user, unpacked ? base : nullptr);
    if (snprintf(config_dir, sizeof config_dir, "%s/config", user) >= (int)sizeof config_dir) {
        (void)fprintf(stderr, "%s: config folder path too long: %s\n", inst_game.game, user);
        return EXIT_RUNTIME;
    }
    const bool managed = launched && !(options->user_dir && options->user_dir[0]);
    if (managed) {
        char cache_dir[INST_PATH];
        if (snprintf(cache_dir, sizeof cache_dir, "%s/cache", user) < (int)sizeof cache_dir) {
            (void)SDL_setenv_unsafe("MESA_SHADER_CACHE_DIR", cache_dir, 0);
#if defined(__linux__)
            (void)SDL_setenv_unsafe("XDG_CACHE_HOME", cache_dir, 0);
#endif
        }
    }
    return 0;
}

/**
 * Checks the game data of the user folder, extracting a first launch ROM or the --rom dump when asked.
 *
 * @param options Parsed options.
 * @param user User folder.
 * @param base Program folder.
 * @param exit_code Receives the process exit code when the run must end here.
 * @return True when the game data is complete and the run goes on.
 */
static bool prepare_assets(SysOptions *options, const char *user, const char *base, int *exit_code) {
    static InstAssets assets;
    static char auto_rom[INST_PATH];
    (void)inst_content_recover(user); /* first, so that every look at the packs sees what an earlier run installed */
    InstAssetsStatus status = inst_assets_check(&assets, &inst_game, user, base);
    refuse_unreadable_data(status, &assets);
    /* An archive install has no setup to run: a ROM in the program folder is staged on first launch. */
    const InstPackImporter importer = inst_ragewars_importer(&inst_game);
    const char *extra = extra_rom_dir();
    const bool wanted = !options->rom && status != INST_ASSETS_OK;
    const bool idle = wanted && !inst_inbox_has_pending(user, extra, &importer, 1);
    if (idle && inst_portable_auto_rom(base, false, auto_rom, sizeof auto_rom)) {
        Com_Note("%s: first launch, staging %s", inst_game.game, auto_rom);
        options->rom = auto_rom;
    }
    if (options->rom) {
        const int rc = stage_cli_rom(options, user);
        if (rc) {
            *exit_code = rc;
            return false;
        }
    }
    /* A headless run with no ROM to extract and no pack that plays fails fast before the window opens. */
    const bool headless = Sys_CrashDetectHeadless();
    const bool missing = status != INST_ASSETS_OK && !inst_inbox_has_pending(user, extra, &importer, 1);
    if (headless && missing) {
        *exit_code = missing_data(false, user, &assets);
        return false;
    }
#ifndef SDL_PLATFORM_ANDROID
    /* The install screen opens the file picker, which would drop a fullscreen window: open windowed instead. A player who lost
     * the game data is told so and sees no picker. */
    const bool lost = status != INST_ASSETS_OLDER && inst_edition_recorded(&inst_game, user);
    if (missing && !lost)
        Sys_VideoHoldWindowed();
#endif
    return true;
}

/**
 * Writes the config text under the user folder. It replaces the config's own writer, which resolves against the working
 * folder.
 *
 * @param user The user folder.
 * @param path Relative file path from writeconfig or a save call.
 * @param text Config text.
 * @param size Byte count of the text.
 * @return MOTECH_OK, or the status of the file write.
 */
static int config_write(void *user, const char *path, const char *text, size_t size) {
    return motech_fs_write_file(motech_engine_fs(engine), user, path, text, size);
}

/**
 * Writes a line of the console to stderr, which the log of the run keeps, so a report of a match holds what the console
 * said of it. The console never prints a typed line back, so a passphrase stays out of the log.
 *
 * @param user Unused.
 * @param text The line.
 */
static void console_line(void *user, const char *text) {
    (void)user;
    (void)fprintf(stderr, "console: %s\n", text);
}

/**
 * Loads a console script from the user folder for the exec command.
 *
 * @param user The user folder.
 * @param path Relative script path.
 * @param text Receives the heap text, released by the console with free.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a path that leaves the folder, or the status of the read.
 */
static int script_read(void *user, const char *path, char **text) {
    if (!motech_config_path_valid(path))
        return MOTECH_ERR_INVALID;
    char full[INST_PATH + 256];
    if (snprintf(full, sizeof full, "%s/%s", (const char *)user, path) >= (int)sizeof full)
        return MOTECH_ERR_INVALID;
    const MoTechFs *fs = motech_engine_fs(engine);
    void *data;
    size_t size;
    const int status = fs->read(fs->self, full, 1u << 20u, &data, &size);
    if (status == MOTECH_OK)
        *text = data;
    return status;
}

/**
 * Binds the factory keys, then runs config.cfg from the user folder over them once, so a saved bind wins. It runs before
 * the plugins register, so fs_game and the other archived cvars are known when the packs mount. A missing file is the
 * first run and is no error.
 *
 * @return MOTECH_OK, or the status of the factory binds, of the read or of the script.
 */
static int config_load(void) {
    const int bound = IN_KeymapFactory(motech_engine_config(engine));
    if (bound != MOTECH_OK)
        return bound;
    const MoTechFs *fs = motech_engine_fs(engine);
    char path[INST_PATH + 32];
    Com_Text(path, sizeof path, "%s/%s", config_dir, SYS_CONFIG_FILE);
    if (fs->kind(fs->self, path) != MOTECH_FS_MISSING) {
        void *text;
        size_t size;
        int status = fs->read(fs->self, path, 1u << 20u, &text, &size);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "config: cannot read %s: %s\n", path, motech_status_name(status));
            return status;
        }
        status = motech_config_load_text(motech_engine_config(engine), text);
        free(text);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "config: %s did not run: %s\n", path, motech_status_name(status));
            return status;
        }
    }
    return IN_KeymapAddPages(motech_engine_config(engine));
}

/**
 * Starts a match the console asked for: the game's loader takes it from the main menu.
 *
 * @param context Unused.
 * @param spec The validated match.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the match was queued.
 */
static bool console_start_match(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    (void)context;
    if (!Runner_RequestMatch(spec, error, capacity))
        return false;
    char line[COM_MATCH_TEXT_BYTES + 16], seed[COM_MATCH_TEXT_BYTES];
    if (!Com_MatchSpecFormat(spec, seed, sizeof seed))
        seed[0] = '\0';
    MoTechConsole *console = motech_engine_console(engine);
    Com_Text(line, sizeof line, "%s queued: %s", spec->players ? "match" : "demo", seed);
    motech_console_print(console, line);
    motech_console_print(console, spec->players ? "It starts when the game is on the main menu."
                                               : "It starts when the game is on the main menu or Press Any Button.");
    return true;
}

/**
 * Starts a trial the console asked for: the game takes it from the main menu or Press Any Button.
 *
 * @param context Unused.
 * @param spec The checked launch.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the trial was queued.
 */
static bool console_start_trial(void *context, const Com_TrialSpec *spec, char *error, size_t capacity) {
    (void)context;
    if (!Runner_RequestTrial(spec, error, capacity))
        return false;
    char line[128], character[16] = "auto";
    if (spec->character != COM_TRIAL_CHARACTER_AUTO)
        Com_Text(character, sizeof character, "%d", spec->character);
    Com_Text(line, sizeof line, "%s queued: trial %d %s, character %s", spec->boss ? "boss fight" : "trial",
             spec->trial, Com_MatchLevelName(spec->trial), character);
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_print(console, line);
    motech_console_print(console, "It starts when the game is on the main menu or Press Any Button.");
    return true;
}

/**
 * Ends the match in play for the endmatch command: the round takes the request on its next tick.
 *
 * @param context Unused.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the request is pending, false outside a match.
 */
static bool console_end_match(void *context, char *error, size_t capacity) {
    (void)context;
    return Runner_RequestRoundEnd(Runner_MatchInPlay() != 0, error, capacity);
}

/**
 * Passes the view of a bot match for the view_next and view_prev commands on the next built frame.
 *
 * @param context Unused.
 * @param steps Bots to go on, back below 0.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the pass is pending, false outside a match.
 */
static bool console_step_view(void *context, int steps, char *error, size_t capacity) {
    (void)context;
    return G_ShowcaseViewStep(steps, error, capacity) != 0;
}

/**
 * Passes the view of a bot match to one player slot for the view_slot command on the next built frame.
 *
 * @param context Unused.
 * @param slot The player slot, 0 for the first.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the pass is pending, false outside a match.
 */
static bool console_show_slot(void *context, int slot, char *error, size_t capacity) {
    (void)context;
    return G_ShowcaseViewSlot(slot, error, capacity) != 0;
}

/**
 * Sets the cameras of the match in play for the viewports command on the next tick.
 *
 * @param context Unused.
 * @param count The cameras.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the count is pending, false when the match cannot show it.
 */
static bool console_set_viewports(void *context, int count, char *error, size_t capacity) {
    (void)context;
    return G_ShowcaseViewports(count, error, capacity) != 0;
}

/** Tells the pack command whether a match is in play. */
static bool console_match_in_play(void) {
    return Runner_MatchInPlay() != 0;
}

/** Tells the pack command whether the top of the menu is a page that of a pack may open over. */
static bool console_at_menu(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    return top == TITLE_OWNER_MAIN || top == TITLE_OWNER_PRESS || top == PACK_SCREEN_OWNER;
}

/**
 * Reads whether a profile slot is in use.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @return True when the slot is in use.
 */
static bool award_present(void *context, int profile) {
    (void)context;
    return Award_Present(profile) != 0;
}

/**
 * Reads one award bit.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @return True when the award is held.
 */
static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return Award_Get(profile, (int)bank, index) != 0;
}

/**
 * Writes one award bit.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @param on True to grant, false to revoke.
 */
static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    Award_Set(profile, (int)bank, index, on);
}

/**
 * Loads one material image of the model renderer from the mounted pack, or the program's own art. A missing or wrong image
 * is named on stderr, and the model that asked for it is refused.
 *
 * @param user The mounted virtual file system.
 * @param path Pack path of the image.
 * @param out Receives the decoded image.
 * @return MOTECH_OK, or the status of the refused load.
 */
static int model_image_load(void *user, const char *path, Pack_Image *out) {
    const int status = AwardArt_ImageLoad(user, path, out);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "models: the image %s did not load: %s\n", path, motech_status_name(status));
    return status;
}

/**
 * Loads the normal map beside a model image from the mounted pack, where a mod layer overrides it.
 *
 * @param user The mounted file system.
 * @param path Pack path of the image.
 * @param out Receives the pixels.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an image with no map, or the status of the failed load.
 */
static int model_normal_load(void *user, const char *path, Pack_Image *out) {
    const int status = Pack_NormalLoad(user, path, out);
    if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND)
        (void)fprintf(stderr, "models: the normal map of %s did not load: %s\n", path, motech_status_name(status));
    return status;
}

/**
 * Releases the pixels of an image model_image_load decoded.
 *
 * @param user Unused.
 * @param image The image to release, which must hold pixels.
 */
static void model_image_release(void *user, Pack_Image *image) {
    (void)user;
    if (!image->rgba) {
        (void)fprintf(stderr, "models: an image with no pixels was released\n");
        return;
    }
    Pack_ImageFree(image);
}

static bool assets_bound;
static bool audio_open;
static MoTechGameModApi game_api;
static const MoTechGameModApi *game_inner;
static double tick_seconds; /* the length of the newest tick, 0 before the first */
enum { PICTURE_TICKS_MAX = 8 }; /* the engine runs no more ticks for one picture and drops the time past them */
static uint32_t picture_ticks; /* ticks run since the last picture */

/**
 * Draws one picture of the held extraction screen. The game has built no frame yet, so this one is opened and ended here.
 */
static void unpack_hold_render(void) {
    uint32_t width = 0, height = 0;
    (void)Sys_SetRenderSize(0, 0);
    if (!Sys_RenderTargetSize(&width, &height) || width == 0 || height == 0)
        return;
    int status = R_FrameBegin(width, height);
    if (status == MOTECH_OK) {
        status = UI_Draw(R_RendererApi(), motech_engine_console(engine), (float)width, (float)height,
                         mwui_theme_shared()->design_h);
        const int ended = R_RendererApi()->end_frame(nullptr);
        status = status == MOTECH_OK ? ended : status;
    }
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "render: the start screen was refused: %s\n", motech_status_name(status));
}

/**
 * Draws the menus at the time of the render over the frame up now, then runs the game's render.
 *
 * @param self The game's own state.
 * @param alpha Fraction from 0 to 1 between the previous and the newest tick.
 */
static void game_render(void *self, double alpha) {
    picture_ticks = 0;
    /* The menus step with every tick, and a render stands the rest of the tick behind the newest one. */
    menu_lag_set((1.0 - alpha) * tick_seconds);
    if (UI_UnpackHoldActive()) {
        unpack_hold_render();
        return;
    }
    /* Every render presents: a render with no built frame open repeats the 3D and HUD of the last one and draws the
     * menus afresh. */
    const double built = G_FramePhase(alpha);
    UI_FadePhaseSet(built);
    if (!Hud_FrameIsOpen())
        (void)Hud_FrameReplay();
    /* A capture in lockstep compares built frames, so its pictures stand on the frame and never on the way to it. */
    const double shown = CL_CaptureLockstep() ? 1.0 : alpha;
    if (Hud_FrameIsOpen() && R_FramePhaseSet(CL_CaptureLockstep() ? 1.0 : built) != MOTECH_OK)
        (void)fprintf(stderr, "render: the phase %f was refused\n", built);
    if (Hud_FrameIsOpen() && R_FrameClockSet(G_FrameClockPassed(shown)) != MOTECH_OK)
        (void)fprintf(stderr, "render: the clock of the picture at %f was refused\n", shown);
    /* The game's render ends and publishes the open frame, so the menus and the console are drawn into it first. */
    uint32_t width, height;
    if (Hud_FrameIsOpen() && Sys_RenderTargetSize(&width, &height)) {
        /* The 3D in a console moves by the way its steel is drawn out of its place in this picture. */
        const float shift = UI_SceneDoorShift(UI_LAYER_MENU, (float)width, (float)height);
        if (R_FrameSlideSet(shift) != MOTECH_OK)
            (void)fprintf(stderr, "render: the slide %f was refused\n", (double)shift);
        const int status = UI_Draw(R_RendererApi(), motech_engine_console(engine), (float)width, (float)height,
                                   mwui_theme_shared()->design_h);
        if (status != MOTECH_OK)
            (void)fprintf(stderr, "render: the menus were refused: %s\n", motech_status_name(status));
    }
    game_inner->render(self, alpha);
}

/**
 * Plays one flat menu cue.
 *
 * @param cue The MenuSound.
 * @return MOTECH_OK or the status S_EventPlay refused with.
 */
static int menu_cue_play(uint32_t cue) {
    if (!audio_open)
        return MOTECH_OK;
    const S_EventSource flat = {.position = {0.0f, 0.0f, 0.0f}, .gain = 1.0f, .pitch = 1.0f, .player = -1,
                                .spatial = false, .ui = true};
    return S_EventPlay(cue, &flat, nullptr);
}

/* The share of the memory that the lights of the levels left last may keep: about two on a board of 256 MiB, all of them on a
 * desktop machine. */
enum { LIGHT_BUDGET_SHARE = 16 };

/** Waits for what workers read out of the packs ahead of the menus and lets it go. */
static void drop_reads(void) {
    Fighter_DropReading();
    Menu_DropPlan();
    Scene_DropLight();
}

static int register_pack_cues(void);

/** Has the next frame reload the packs, the sounds, the models and the page of the packs. */
static void content_reload(void) {
    SysLive_MarkDirty(&live, SYS_LIVE_VFS_MODS);
}

/** Takes a turn of the Content Packs tab or of the console. */
static void packs_turned(void *user) {
    (void)user;
    content_reload();
}

/** Puts the switches of the packs back to what stands after a reload, and saves them when one went back. */
static void keep_switches(void) {
    if (Pack_ShelfFollow() && motech_config_save(motech_engine_config(engine), SYS_CONFIG_FILE) != MOTECH_OK)
        (void)fprintf(stderr, "vfs: the switches of the packs are not saved\n");
}

/**
 * Gives the sounds, the unlock switches, the pickups and the Trials the packs that are mounted now. A match holds on to its pickups
 * and a run to its map, so those follow at the next reload without one.
 *
 * @return MOTECH_OK or the status of the first refusal, with its name on stderr.
 */
static int packs_follow(void) {
    char why[320] = "";
    int status = MOTECH_OK;
    if (!Runner_MatchInPlay())
        status = Pack_PickupsOpen(vfs, why, sizeof why);
    if (status == MOTECH_OK)
        status = register_pack_cues();
    if (status == MOTECH_OK)
        status = Pack_CheatsBind(motech_engine_cvars(engine));
    if (status == MOTECH_OK && !TrialsFlow_Run()) {
        Trials_AuthoredClose();
        status = Trials_AuthoredOpen();
    }
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "vfs: a part of the additive packs was not taken: %s\n", why[0] ? why : motech_status_name(status));
    return status;
}

/**
 * Remounts the packs and the mod and takes the packs the player turned on or off, then refreshes the UI, the audio cues and
 * cache, the models and the mods list in place.
 *
 * @param fs_game The mod id, empty or null for none.
 * @return MOTECH_OK or the status of the refused remount or cache flush.
 */
static int hot_reload_vfs(const char *fs_game) {
    const char *mod = (fs_game && fs_game[0]) ? fs_game : nullptr;
    drop_reads();
    R_LevelLightForget();
    Pack_ShelfLock(Runner_MatchInPlay() != 0);
    int status = Pack_Reload(vfs, user_dir, inst_game.game_id, mod);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "vfs: live hot-reload refused: %s\n", motech_status_name(status));
        return status;
    }
    keep_switches();
    Com_Text(active_fs_game, sizeof active_fs_game, "%s", mod ? mod : "");
    /* Refresh UI skins/font/rock/steel, audio cue table, model cache, and mods list immediately in place. */
    (void)UI_Reload(vfs);
    S_EventsReload();
    status = packs_follow();
    if (status != MOTECH_OK)
        return status;
    if (audio_open) {
        status = S_CacheFlush();
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "vfs: the audio cache did not flush: %s\n", motech_status_name(status));
            return status;
        }
    }
    Geometry_ModelsRelease();
    Geometry_ModelsBind(vfs);
    (void)Mods_Open(user_dir, active_fs_game, nullptr);
    PlayerStore_GameChanged();
    Awards_SetMod(Mods_Id(Mods_Current()), Mods_Name(Mods_Current()));
    /* Content Options was built before the remount and lists what was mounted then. */
    if (UI_ScreenTop(UI_LAYER_MENU) == CONTENT_SCREEN_OWNER && UI_ScreenRefresh(CONTENT_SCREEN_OWNER) != MOTECH_OK)
        (void)fprintf(stderr, "vfs: Content Options did not refresh\n");
    /* The page of a pack was built from the pack as it was. */
    if (UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER && UI_ScreenClose(PACK_SCREEN_OWNER) != MOTECH_OK)
        (void)fprintf(stderr, "vfs: the page of the pack did not close\n");
    Com_Note("vfs: live hot-reload complete (mod=%s)", active_fs_game[0] ? active_fs_game : "vanilla");
    return MOTECH_OK;
}

/**
 * Switches the render thread and the worker pool. In flight resource loads finish first and the render thread drains, so
 * nothing runs on a layout that is going away. A refused pool puts the render thread back.
 */
static bool live_threading(void *user, int workers, bool smp, char *error, size_t capacity) {
    (void)user;
    const Com_ThreadingSettings previous = Com_ThreadsSettings();
    Cache_WaitForResourceLoads();
    if (R_PluginSetSmp(smp, error, capacity) != MOTECH_OK)
        return false;
    const Com_ThreadingSettings next = {.worker_threads = workers, .smp = smp};
    if (!Com_ThreadsReconfigure(&next)) {
        char ignored[128];
        (void)R_PluginSetSmp(previous.smp, ignored, sizeof ignored);
        Com_Text(error, capacity, "the worker pool of %d threads did not start", workers);
        return false;
    }
    if (Cache_LoadStart() != MOTECH_OK) {
        Com_Text(error, capacity, "the resource load queue did not take the new worker pool");
        return false;
    }
    return true;
}

/** Drains the GPU and swaps the backend on the existing window. */
static bool live_backend(void *user, const char *renderer, const char *adapter, char *error, size_t capacity) {
    (void)user;
    R_SmpDrain();
    const bool swapped = Sys_VideoSwapBackend(renderer, adapter, error, capacity);
    if (R_PluginSmp())
        Sys_VideoUnbindThread(); /* the render thread takes the new device for each draw */
    return swapped;
}

/** Moves the window to a monitor. */
static bool live_monitor(void *user, unsigned monitor, char *error, size_t capacity) {
    (void)user;
    R_SmpDrain();
    Sys_DisplayInfo info;
    if (!Sys_GetDisplayInfo(&info)) {
        if (monitor == 0)
            return true;
        Com_Text(error, capacity, "the window has no display to move to monitor %u", monitor);
        return false;
    }
    if (info.monitor == monitor)
        return true;
    if (monitor >= info.monitor_count) {
        Com_Text(error, capacity, "monitor %u does not exist, %u present", monitor, info.monitor_count);
        return false;
    }
    if (!Sys_SetMonitor(monitor)) {
        Com_Text(error, capacity, "the window did not move to monitor %u", monitor);
        return false;
    }
    return true;
}

static bool live_display(void *user, const SysDisplay *want, SysDisplay *got, char *error, size_t capacity) {
    (void)user;
    R_SmpDrain();
    return Sys_FrameDisplayApply(want, got, error, capacity);
}

static bool live_presentation(void *user, const SysPresentation *want, SysPresentation *got, char *error,
                              size_t capacity) {
    (void)user;
    R_SmpDrain();
    return Sys_FramePresentationApply(want, got, error, capacity);
}

static bool live_brightness(void *user, int percent, char *error, size_t capacity) {
    (void)user;
    if (percent < 0 || percent > 100 || !Sys_SetBrightness((float)percent / 50.0f)) {
        Com_Text(error, capacity, "brightness %d is outside 0 to 100", percent);
        return false;
    }
    return true;
}

static bool live_texture_filter(void *user, int mode, char *error, size_t capacity) {
    (void)user;
    Sys_TextureFilter filter;
    /* r_textureFilter has the numbers of options_rows.c: 0 = N64 3-Point, 1 = Bilinear, 2 = Nearest. */
    switch (mode) {
    case 0:
        filter = SYS_TEXTURE_FILTER_THREE_POINT;
        break;
    case 1:
        filter = SYS_TEXTURE_FILTER_HARDWARE;
        break;
    case 2:
        filter = SYS_TEXTURE_FILTER_POINT;
        break;
    default:
        Com_Text(error, capacity, "texture filter %d is not a filter", mode);
        return false;
    }
    if (!Sys_SetTextureFilter(filter)) {
        Com_Text(error, capacity, "texture filter %d is not a filter", mode);
        return false;
    }
    return true;
}

/** Refuses a filter of the shown picture on a device that has none. */
static bool live_filter_taken(bool on, char *error, size_t capacity) {
    if (!on || Sys_ShowFiltersSupported())
        return true;
    Com_Text(error, capacity, "this device shows its picture without filters");
    return false;
}

static bool live_crt(void *user, bool on, char *error, size_t capacity) {
    (void)user;
    if (!live_filter_taken(on, error, capacity))
        return false;
    Sys_SetCrt(on);
    return true;
}

static bool live_oled_care(void *user, int mode, char *error, size_t capacity) {
    (void)user;
    if (!live_filter_taken(mode != SYS_OLED_CARE_OFF, error, capacity))
        return false;
    if (!Sys_SetOledCare((Sys_OledCare)mode)) {
        Com_Text(error, capacity, "OLED Care %d is not a mode", mode);
        return false;
    }
    return true;
}

/** Makes the render targets with the new sample count now, and puts the old count back when the device refuses. */
static bool live_msaa(void *user, unsigned samples, char *error, size_t capacity) {
    (void)user;
    R_SmpDrain();
    const unsigned previous = Sys_GetMsaa();
    if (!Sys_MsaaSupported(samples)) {
        Com_Text(error, capacity, "MSAA %ux is not supported by this device", samples);
        return false;
    }
    if (!Sys_SetMsaa(samples)) {
        Com_Text(error, capacity, "the device refused MSAA %ux", samples);
        return false;
    }
    if (!Sys_VideoTargetNow(error, capacity)) {
        char ignored[128];
        (void)Sys_SetMsaa(previous);
        (void)Sys_VideoTargetNow(ignored, sizeof ignored);
        return false;
    }
    return true;
}

static bool live_lighting(void *user, int mode, bool weapon, bool prop, int shadow, bool bump, char *error,
                          size_t capacity) {
    (void)user;
    if (mode != 0 && !Sys_DynamicLightsSupported()) {
        Com_Text(error, capacity, "this device draws no dynamic lights");
        return false;
    }
    R_LightsSetMode(mode);
    R_LightsSetWeaponLighting(weapon ? 1 : 0);
    R_LightsSetPropLighting(prop ? 1 : 0);
    R_LightsSetShadowQuality(shadow);
    R_LightsSetBumpMaps(bump ? 1 : 0);
    return true;
}

static void live_fog(void *user, int level) {
    (void)user;
    if (!R_FogSetLevel(level))
        G_Fatal("r_fog level %d is outside the fog levels", level);
}

static void live_particles(void *user, int level) {
    (void)user;
    if (!R_Smoke_SetLevel(level))
        G_Fatal("r_particles level %d is outside the particles levels", level);
}

static void live_texture_interp(void *user, bool on) {
    (void)user;
    R_ModelTextureInterpSet(on);
    menu_sweep_blend_set(on);
}

static void live_fov(void *user, int player, int degrees) {
    (void)user;
    /* The lens of the cartridge is the camera's own, which 0 leaves untouched. */
    const int lens = degrees == SYS_FOV_N64 ? 0 : degrees;
    if (player < 0)
        Camera_SetFov(lens);
    else
        Camera_SetPlayerFov(player, lens);
}

/** An audio setting could not go live. */
static void audio_refused(void *user, const char *id, const char *text, int status) {
    (void)user;
    (void)fprintf(stderr, "audio: %s \"%s\" refused: %s\n", id, text, motech_status_name(status));
}

/** Remounts the packs, overrides and the mod, and flushes the UI, audio and model caches. */
static bool live_mods(void *user, const char *fs_game, char *error, size_t capacity) {
    (void)user;
    const int status = hot_reload_vfs(fs_game);
    if (status != MOTECH_OK) {
        Com_Text(error, capacity, "the packs did not remount: %s", motech_status_name(status));
        return false;
    }
    return true;
}

static void live_textures_dirty(void *user) {
    (void)user;
    R_PluginTexturesDirty();
}

/**
 * The reconcile call of the top of the frame. A refusal is written to stderr.
 *
 * @return MOTECH_OK, or MOTECH_ERR_UNSUPPORTED when a rollback was refused too and the live state is unknown.
 */
static int live_reconcile(void *user) {
    (void)user;
    MoTechAudioOptions *audio = S_Options();
    if (audio) {
        const int muted = motech_audio_options_set_focus(audio, !Sys_VideoPaused());
        if (muted != MOTECH_OK)
            (void)fprintf(stderr, "audio: the output did not follow the window focus: %s\n", motech_status_name(muted));
    }
    const int refused = SysLive_Reconcile(&live);
    if (refused < 0)
        return MOTECH_ERR_UNSUPPORTED;
    if (refused > 0)
        (void)fprintf(stderr, "live: %s refused: %s\n", SysLive_DomainName(live.refusals[0].domain),
                      live.refusals[0].error);
    /* A refused setting went back to its last value, which can grey other rows of the options page that shows it. */
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    if (refused > 0 && Options_PageFind(top)) {
        const int status = UI_ScreenRefresh(top);
        if (status != MOTECH_OK)
            (void)fprintf(stderr, "live: options page %d did not refresh: %s\n", top, motech_status_name(status));
    }
    return MOTECH_OK;
}

/**
 * Starts the live seam on the engine cvars. The settings that were never applied to the live state, the graphics
 * uniforms and a chosen backend, start dirty so the first frame applies them.
 *
 * @return True when the seam started.
 */
static bool live_start(void) {
    live_platform = (SysLivePlatform){.threading = live_threading,
                                      .backend = live_backend,
                                      .monitor = live_monitor,
                                      .display = live_display,
                                      .presentation = live_presentation,
                                      .brightness = live_brightness,
                                      .texture_filter = live_texture_filter,
                                      .oled_care = live_oled_care,
                                      .crt = live_crt,
                                      .msaa = live_msaa,
                                      .lighting = live_lighting,
                                      .fog = live_fog,
                                      .particles = live_particles,
                                      .texture_interp = live_texture_interp,
                                      .fov = live_fov,
                                      .mods = live_mods,
                                      .textures_dirty = live_textures_dirty};
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    if (!SysLive_Init(&live, cvars, SysLive_Apply, &live_platform))
        return false;
    /* Startup opened the default GPU backend and unscaled graphics targets before live_start, so seed the rollback
     * baseline with those live defaults instead of the unapplied startup cvar values. */
    (void)SysLive_SetGood(&live, SYS_CVAR_RENDERER, "auto");
    (void)SysLive_SetGood(&live, SYS_CVAR_ADAPTER, "auto");
    (void)SysLive_SetGood(&live, "r_brightness", "50");
    (void)SysLive_SetGood(&live, "r_textureFilter", "0");
    (void)SysLive_SetGood(&live, "r_oledCare", "0");
    (void)SysLive_SetGood(&live, "r_crt", "0");
    (void)SysLive_SetGood(&live, "r_aaMethod", "0");
    (void)SysLive_SetGood(&live, "r_msaa", "0");
    (void)SysLive_SetGood(&live, "r_levelDynamicLighting", "0");
    SysLive_MarkDirty(&live, SYS_LIVE_GRAPHICS);
    const char *renderer = Sys_CvarText(cvars, SYS_CVAR_RENDERER);
    const char *adapter = Sys_CvarText(cvars, SYS_CVAR_ADAPTER);
    if (!renderer || !adapter)
        return false;
    if (strcmp(renderer, "auto") != 0 || strcmp(adapter, "auto") != 0)
        SysLive_MarkDirty(&live, SYS_LIVE_BACKEND);
    Sys_FrameReconcileSet(live_reconcile, nullptr);
    return true;
}

/**
 * Makes the file pickers follow the com_noDialog cvar as it stands now.
 */
static void sync_dialog_policy(void) {
    int refuse = 0;
    if (engine && Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_NO_DIALOG, &refuse) == MOTECH_OK)
        Sys_DialogsRefuse(refuse != 0);
}

static_assert((int)CONTENT_PATH_BYTES == (int)INST_PATH, "a picked path fits the page");

/**
 * Lets the player pick a Controller Pak file.
 * @param path Receives its path, empty when the player picked none.
 * @param capacity Bytes of path.
 * @return MOTECH_OK.
 */
static int pak_pick(char *path, size_t capacity) {
    sync_dialog_policy();
    if (!Sys_PickControllerPakDialog(path, capacity))
        path[0] = '\0';
    return MOTECH_OK;
}

/**
 * Reads the card of a picked file.
 * @param picked The file.
 * @param image Receives the card.
 * @return MOTECH_OK, or MOTECH_ERR_FORMAT for a file that is no Controller Pak or cannot be read.
 */
static int pak_read(const char *picked, uint8_t image[IN_CPAK_BYTES]) {
    char err[512] = "";
    if (inst_inbox_read_cpak(picked, image, err, sizeof err) == 0)
        return MOTECH_OK;
    (void)fprintf(stderr, "input: %s is not read as a Controller Pak: %s\n", picked, err);
    return MOTECH_ERR_FORMAT;
}

/** Gives the id of the pack or mod of a row of the tab. The mods follow the additive packs, as Pack_ShelfAt lists them, and the
 * first choice of the mod list is the game with no mod. */
static const char *expansions_id(size_t index) {
    const Pack_Additive *pack = Pack_AdditiveAt(index);
    return pack ? pack->id : Mods_Id((int)(index - Pack_AdditiveCount()) + 1);
}

/** Reads a row of the Content Packs tab. A match keeps its packs, so no row turns while one plays. */
static bool expansions_entry(void *ctx, size_t index, ExpansionsEntry *out) {
    (void)ctx;
    Pack_ShelfEntry entry;
    if (!Pack_ShelfAt(index, &entry))
        return false;
    *out = (ExpansionsEntry){.id = expansions_id(index), .title = entry.title, .on = entry.on, .fixed = Runner_MatchInPlay() != 0};
    return true;
}

/** Opens the page of the pack or mod of a row of the tab. */
static bool expansions_open(void *ctx, size_t index) {
    (void)ctx;
    return PackScreen_Open(expansions_id(index)) == MOTECH_OK;
}

/** Opens the page of Rage Wars. */
static bool expansions_open_rage_wars(void *ctx) {
    (void)ctx;
    return PackScreen_Open(PACK_RAGE_WARS_ID) == MOTECH_OK;
}

/** Turns a pack or mod and saves the choice. The settings it writes make the next frame reload the packs. */
static void expansions_turn(void *ctx, size_t index, bool on) {
    (void)ctx;
    int status = Pack_ShelfTurn(index, on);
    if (status == MOTECH_OK)
        status = motech_config_save(motech_engine_config(engine), SYS_CONFIG_FILE);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "content packs: the choice is not kept: %s\n", motech_status_name(status));
}

/* ---- ADD CONTENT: the installer of ROMs over the menus ---- */

/** Tells whether new packs have to wait. A match and a run hold what they loaded, and these pages alone show nothing of a pack. */
static bool content_waits(void) {
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    const bool menu = top == CONTENT_SCREEN_OWNER || top == PAUSE_EXIT_MULTIPLAYER_SETUP || console_at_menu();
    return Runner_MatchInPlay() || TrialsFlow_Run() || !menu;
}

/** The folders where a player may keep ROMs, and the root of each disk. They live until the next look. */
enum { FOLDERS_MOST = 4, DRIVES_MOST = 26, PLACES_MOST = FOLDERS_MOST + DRIVES_MOST };
typedef struct ContentPlaces {
    char paths[FOLDERS_MOST][INST_PATH], drives[DRIVES_MOST][4];
    MoTechInstallerPlace places[PLACES_MOST];
    size_t folders, count;
} ContentPlaces;

/** Adds a folder, its path with slashes alone and none at its end. One that is not there is left out. */
static void places_add(ContentPlaces *to, const char *title, const char *folder) {
    const MoTechFs *fs = motech_engine_fs(engine);
    char *path = to->paths[to->folders];
    Com_Text(path, INST_PATH, "%s", folder ? folder : "");
    for (char *c = path; *c; ++c)
        if (*c == '\\')
            *c = '/';
    for (size_t length = strlen(path); length > 1 && path[length - 1] == '/'; --length)
        path[length - 1] = '\0';
    if (!path[0] || fs->kind(fs->self, path) != MOTECH_FS_DIR)
        return;
    ++to->folders;
    to->places[to->count++] = (MoTechInstallerPlace){.title = title, .path = path};
}

/** Adds the root of each disk. */
static void places_add_disks(ContentPlaces *to) {
#ifdef _WIN32
    const MoTechFs *fs = motech_engine_fs(engine);
    for (int i = 'C' - 'A'; i < DRIVES_MOST; ++i) {
        Com_Text(to->drives[i], sizeof to->drives[i], "%c:/", 'A' + i);
        if (fs->kind(fs->self, to->drives[i]) == MOTECH_FS_DIR)
            to->places[to->count++] = (MoTechInstallerPlace){.title = to->drives[i], .path = to->drives[i]};
    }
#else
    to->places[to->count++] = (MoTechInstallerPlace){.title = "Computer", .path = "/"};
#endif
}

/** Opens the installer of ROMs over the page, also while a match is paused. */
static bool expansions_add(void *ctx) {
    (void)ctx;
    static const SysAddContentHooks hooks = {.waits = content_waits, .hold_music = G_PauseMusicHold, .reload = content_reload};
    static ContentPlaces at;
    if (Sys_AddContentActive())
        return false;
    char roms[INST_PATH];
    Com_Text(roms, sizeof roms, "%s/roms", user_dir);
    at = (ContentPlaces){0};
    places_add(&at, "ROM folder", roms);
    places_add(&at, "Second ROM folder", extra_rom_dir());
    places_add(&at, "Downloads", SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS));
    places_add(&at, "Home", SDL_GetUserFolder(SDL_FOLDER_HOME));
    places_add_disks(&at);
    const InstContentSetup setup = {
        .game = &inst_game, .user = user_dir, .places = at.places, .place_count = at.count, .in_match = content_waits()};
    startup_font_default();
    const int status = Sys_AddContentOpen(&setup, &hooks, Sys_BootFontBuiltin());
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "content: the installer did not open: %s\n", motech_status_name(status));
    return status == MOTECH_OK;
}

static void menu_poll_inputs(void);

/**
 * Steps the held extraction screen. The press that dismisses it is taken here, so neither the menus nor the game read it.
 */
static void unpack_hold_tick(void) {
    const MoTechConsole *con = motech_engine_console(engine);
    const bool pressed = IN_ConsumeAnyButtonPress() && !(con && motech_console_is_open(con));
    IN_ClearMenuInputs();
    IN_PadClearPending();
    if (UI_UnpackHoldTick(pressed, tick_seconds))
        Sys_FrameRequestQuit();
}

/** Tells the pause of the game about the console and the window. A scripted run has no player to wait for a focus. */
static void note_pause_reasons(void) {
    const MoTechConsole *con = motech_engine_console(engine);
    G_PauseReason(MOTECH_PAUSE_CONSOLE, con != nullptr && motech_console_is_open(con));
    G_PauseReason(MOTECH_PAUSE_FOCUS_LOST, !IN_RunnerActive() && Sys_VideoPaused());
}

/**
 * Tells whether another tick follows this one before the next picture, so nothing shows the frame that it builds. The engine
 * takes a tick off its clock before it runs it, so the alpha stands at 1 only while a further tick is due.
 *
 * @return True when no picture shows this tick.
 */
static bool tick_unseen(void) { return ++picture_ticks < PICTURE_TICKS_MAX && motech_engine_alpha(engine) >= 1.0; }

/**
 * Lets the achievement service see the game after a tick and steps its message.
 *
 * @param ran True when the tick ran the game.
 */
static void observer_tick(bool ran) {
    UI_MessageStep(tick_seconds);
    Observer_Tick(ran);
}

/**
 * Frees the songs that are over, runs the scenario script of the tick, which does nothing without a scenario, and the menu
 * inputs, then the game's tick, then steps the menus by the time of the tick and plays their sounds.
 *
 * @param self The game's own state.
 * @param fixed_dt Length of the tick in seconds.
 */
static void game_tick(void *self, double fixed_dt) {
    tick_seconds = fixed_dt;
    const bool unseen = tick_unseen();
    G_TickUnseen(unseen);
    S_Frame();
    RageRunner_Poll();
    if (UI_UnpackHoldActive()) {
        unpack_hold_tick();
        observer_tick(false);
        return; /* the boot sequence waits for the dismiss press */
    }
    note_pause_reasons();
    menu_poll_inputs();
    if (!unseen)
        Sys_AddContentTick(); /* once a picture, however many ticks it has */
    game_inner->tick(self, fixed_dt);
    G_PauseWorldHidden(UI_ScreenHidesWorld()); /* after the tick, which opens and closes the pages */
    S_EventsUpdate(); /* the tick moved the cameras and the sounds */
    G_MusicStep();
    const int status = UI_ScreenStep(fixed_dt, menu_cue_play);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "tick: the menus were refused: %s\n", motech_status_name(status));
    const int moved = UI_SelectStep(fixed_dt);
    if (moved != MOTECH_OK)
        (void)fprintf(stderr, "tick: the fighter bays were refused: %s\n", motech_status_name(moved));
    const int left = G_MenuReadyStep(fixed_dt);
    if (left != MOTECH_OK)
        (void)fprintf(stderr, "tick: the page after character select was refused: %s\n", motech_status_name(left));
    const int armed = G_EquipReadyStep(fixed_dt);
    if (armed != MOTECH_OK)
        (void)fprintf(stderr, "tick: the page after weapon select was refused: %s\n", motech_status_name(armed));
    const int scrolled = TrialMap_Step(fixed_dt);
    if (scrolled != MOTECH_OK)
        (void)fprintf(stderr, "tick: the map of the run was refused: %s\n", motech_status_name(scrolled));
    const int followed = Players_Step();
    if (followed != MOTECH_OK)
        (void)fprintf(stderr, "tick: the controllers were refused by the menu: %s\n", motech_status_name(followed));
    const int glided = UI_MatchMapStep(fixed_dt);
    if (glided != MOTECH_OK)
        (void)fprintf(stderr, "tick: the map page was refused: %s\n", motech_status_name(glided));
    observer_tick(true); /* last, so it sees what the tick did and the page it opened */
}

/** The menu input each menu action of the Input plugin sends. */
static const MwuiInput menu_inputs[IN_MENU_COUNT] = {
    [IN_MENU_UP] = MWUI_IN_UP,       [IN_MENU_DOWN] = MWUI_IN_DOWN,      [IN_MENU_LEFT] = MWUI_IN_LEFT,
    [IN_MENU_RIGHT] = MWUI_IN_RIGHT, [IN_MENU_CONFIRM] = MWUI_IN_ACCEPT, [IN_MENU_BACK] = MWUI_IN_BACK,
    [IN_MENU_OPTIONS] = MWUI_IN_OPTIONS, [IN_MENU_PREV_PAGE] = MWUI_IN_PREV_PAGE, [IN_MENU_NEXT_PAGE] = MWUI_IN_NEXT_PAGE,
};
static bool menu_fired[IN_MENU_SEATS][IN_MENU_COUNT];

/**
 * Sends one input of a seat to the open menu screen and names a refusal on stderr.
 *
 * @param input The menu input.
 * @param seat Zero based seat the input comes from.
 */
static void menu_send(MwuiInput input, int seat) {
    const int status = UI_ScreenInput(input, seat, 0.0f, 0.0f);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "input: the menu refused input %d of player %d: %s\n", (int)input, seat + 1, motech_status_name(status));
}

/**
 * Offers a typed key to the name of a player.
 *
 * @param key What the key types.
 * @param ch Its character, for a character.
 * @return True when the page took the key.
 */
static bool name_page_take(IN_TypedKey key, int ch) {
    static const int kinds[] = {[IN_TYPED_CHAR] = NAME_KEY_CHAR,
                                [IN_TYPED_BACKSPACE] = UI_NAME_KEY_BACKSPACE,
                                [IN_TYPED_CONFIRM] = NAME_KEY_CONFIRM,
                                [IN_TYPED_CANCEL] = UI_NAME_KEY_CANCEL};
    return name_entry_offer(kinds[key], ch) != 0;
}

/**
 * Applies the keys typed since the last tick to the name of a new player, for the player whose turn it is, or to the name that Content
 * Options changes.
 */
static void name_page_poll(void) {
    PlayerSelectAnswer answer;
    const int page = UI_ScreenTop(UI_LAYER_MENU);
    int status = MOTECH_OK;
    if (page == CONTENT_SCREEN_OWNER) {
        name_entry_tick(Content_Typist());
        status = G_MenuContentKeys();
    } else {
        name_entry_tick(page == PLAYER_SELECT_OWNER ? PlayerSelect_Typist() : -1);
        if (PlayerSelect_Keys(&answer))
            status = G_MenuPlayerSelectAnswer(&answer);
    }
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "input: the name page refused a typed key: %s\n", motech_status_name(status));
}

/**
 * Tells whether the console is down over the game.
 *
 * @return True while it takes the input.
 */
static bool console_is_open(void) {
    MoTechConsole *con = engine ? motech_engine_console(engine) : nullptr;
    return con && motech_console_is_open(con);
}

/**
 * Drops the inputs latched while no menu took them, and latches every action held or pressed on this tick until it is released.
 */
static void menu_inputs_drop(void) {
    IN_ClearMenuInputs();
    for (int seat = 0; seat < IN_MENU_SEATS; ++seat) {
        const uint32_t held = IN_MenuHeld(seat);
        for (int i = 0; i < IN_MENU_COUNT; ++i)
            sys_menu_hold(&menu_fired[seat][i], (held & (1u << (unsigned)i)) != 0u, false);
    }
}

/**
 * Hands every pointer event of the tick to the one pointer grammar of the menus, each serial once.
 *
 * @return One bit for each menu action a click of the tick sent.
 */
static uint32_t menu_poll_pointers(void) {
    MoTechPointerEvent pointer_events[IN_POINTER_QUEUE];
    const size_t pointer_count = IN_DrainPointerEvents(pointer_events, IN_POINTER_QUEUE);
    if (pointer_count == 0)
        return 0u;
    SDL_Window *window = Sys_Window();
    int ww = 0, wh = 0;
    const bool sized = window && SDL_GetWindowSize(window, &ww, &wh);
    if (!sized || SDL_min(ww, wh) <= 0) {
        (void)fprintf(stderr, "input: %zu pointer events and no window size to map them with\n", pointer_count);
        return 0u;
    }
    Com_ScreenUpright(&ww, &wh);
    uint32_t clicked = 0u;
    for (size_t i = 0; i < pointer_count; ++i) {
        const int status = UI_ScreenPointer(&pointer_events[i], (float)ww, (float)wh);
        if (status != MOTECH_OK)
            (void)fprintf(stderr, "input: the menu refused pointer event %llu: %s\n",
                    (unsigned long long)pointer_events[i].serial, motech_status_name(status));
        clicked |= sys_menu_clicked(pointer_events[i].kind);
    }
    return clicked;
}

/**
 * Sends the menu actions of every seat.
 *
 * @param clicked One bit for each menu action a click of this tick sent. The mouse buttons are bound to menu actions of the
 *        first seat too, so one click sends its action once.
 * @return True when an action confirmed.
 */
static bool menu_poll_actions(uint32_t clicked) {
    bool accepted = false;
    for (int seat = 0; seat < IN_MENU_SEATS; ++seat) {
        const uint32_t edges = IN_ConsumeMenuEdges(seat);
        const uint32_t held = IN_MenuHeld(seat);
        for (int i = 0; i < IN_MENU_COUNT; ++i) {
            const uint32_t bit = 1u << (unsigned)i;
            if (!sys_menu_fire(&menu_fired[seat][i], (held & bit) != 0u, (edges & bit) != 0u))
                continue;
            if (seat == 0 && (clicked & (1u << (unsigned)i)) != 0u)
                continue;
            menu_send(menu_inputs[i], seat);
            accepted = accepted || i == IN_MENU_CONFIRM;
        }
    }
    return accepted;
}

/** What each menu action does in the installer of ROMs, below 0 for nothing. */
static const int add_content_inputs[IN_MENU_COUNT] = {
    [IN_MENU_UP] = MOTECH_INSET_UP,       [IN_MENU_DOWN] = MOTECH_INSET_DOWN,         [IN_MENU_LEFT] = MOTECH_INSET_LEFT,
    [IN_MENU_RIGHT] = MOTECH_INSET_RIGHT, [IN_MENU_CONFIRM] = MOTECH_INSET_ACCEPT,    [IN_MENU_BACK] = MOTECH_INSET_BACK,
    [IN_MENU_OPTIONS] = -1,               [IN_MENU_PREV_PAGE] = MOTECH_INSET_PAGE_UP, [IN_MENU_NEXT_PAGE] = MOTECH_INSET_PAGE_DOWN,
};

/**
 * Hands the pointer events of the tick to the installer of ROMs.
 *
 * @return One bit for each menu action that a click of the tick is bound to as well.
 */
static uint32_t add_content_pointers(void) {
    MoTechPointerEvent events[IN_POINTER_QUEUE];
    const size_t count = IN_DrainPointerEvents(events, IN_POINTER_QUEUE);
    uint32_t target_w = 0, target_h = 0, clicked = 0u;
    int window_w = 0, window_h = 0;
    SDL_Window *window = Sys_Window();
    if (!window || !SDL_GetWindowSize(window, &window_w, &window_h) || !Sys_RenderTargetSize(&target_w, &target_h))
        return 0u;
    Com_ScreenUpright(&window_w, &window_h);
    const MoTechPointerSurface surface = {(float)window_w, (float)window_h, (float)target_w, (float)target_h};
    for (size_t i = 0; i < count; ++i) {
        clicked |= sys_menu_clicked(events[i].kind);
        Sys_AddContentPointer(&events[i], surface);
        if (events[i].kind == MOTECH_POINTER_BACK)
            Sys_AddContentInput(MOTECH_INSET_BACK);
    }
    return clicked;
}

/** Gives every input of the tick to the installer of ROMs, so neither the menus nor the game read it. An open console goes first. */
static void add_content_poll(void) {
    if (console_is_open()) {
        menu_inputs_drop();
        return;
    }
    const uint32_t clicked = add_content_pointers();
    for (int seat = 0; seat < IN_MENU_SEATS; ++seat) {
        const uint32_t edges = IN_ConsumeMenuEdges(seat);
        const uint32_t held = IN_MenuHeld(seat);
        for (int i = 0; i < IN_MENU_COUNT; ++i) {
            const uint32_t bit = 1u << (unsigned)i;
            const bool fired = sys_menu_fire(&menu_fired[seat][i], (held & bit) != 0u, (edges & bit) != 0u);
            const bool sent = seat == 0 && (clicked & bit) != 0u;
            if (fired && !sent && add_content_inputs[i] >= 0)
                Sys_AddContentInput((MoTechInsetInput)add_content_inputs[i]);
        }
    }
    IN_ClearMenuInputs();
    IN_PadClearPending();
    (void)IN_ConsumeSpareStart();
}

/**
 * Drains menu actions, pointer events, and any-button presses recorded by IN_Plugin before MoTech config bindings
 * consume them, routing them to the active UI screen once per tick when the console is closed. Each input keeps the seat it
 * came from.
 */
static void menu_poll_inputs(void) {
    /* The first tick a menu takes input after one that did not: the inputs latched while it was closed are dropped, and
     * every action held or pressed on that tick is latched until it is released. */
    static bool menu_was_taking_input;
    if (Sys_AddContentActive()) {
        add_content_poll();
        return;
    }
    const bool taking_input = UI_SceneActive() && !console_is_open();
    /* The support screen is the one menu that takes a finger. */
    IN_TapMenu(taking_input && UI_ScreenTop(UI_LAYER_MENU) == TITLE_OWNER_SUPPORT);
    const bool opening = taking_input && !menu_was_taking_input;
    menu_was_taking_input = taking_input;
    name_page_poll();
    /* Read every tick: the idle demo and the camera that opens a match have no menu open. An open menu keeps its confirm. */
    const bool any_button = IN_ConsumeAnyButtonPress();
    if (!console_is_open())
        G_SequencePress(any_button, !taking_input && IN_ConfirmPressed());
    /* Taps made in a menu never reach the game, which reads no pad while a menu holds the input. */
    if (taking_input) {
        IN_PadClearPending();
        (void)IN_ConsumeSpareStart();
    }
    if (!taking_input || opening) {
        menu_inputs_drop();
        return;
    }

    uint32_t clicked = menu_poll_pointers();
    const int asked = UI_ScreenTop(UI_LAYER_MENU);
    if (asked == 24)
        clicked &= ~(1u << (unsigned)IN_MENU_CONFIRM); /* a click confirms this prompt by its bind */
    const bool acted = menu_poll_actions(clicked);
    const bool accept_sent = (clicked & (1u << (unsigned)IN_MENU_CONFIRM)) != 0u || acted;

    /* Press Any Button, the match entry screen and the Netherscape intro move on at any keyboard, mouse or gamepad button press. */
    if (screen_accepts_any_button(asked, UI_ScreenTop(UI_LAYER_MENU), any_button, accept_sent))
        menu_send(MWUI_IN_ACCEPT, 0);
}

/**
 * Fills the monitors the options rows name and the modes of the one with the window. A run with no window has none.
 *
 * @param out Receives the outputs, zeroed by the caller.
 */
static void options_outputs(OptOutputs *out) {
    Sys_MonitorInfo monitors[OPT_OUTPUT_MAX];
    Sys_DisplayInfo info;
    size_t count = 0;
    R_SmpDrain();
    if (Sys_GetTopology(monitors, OPT_OUTPUT_MAX, &count, nullptr, 0, nullptr, 0)) {
        out->monitor_count = count < OPT_OUTPUT_MAX ? (int)count : OPT_OUTPUT_MAX;
        for (int i = 0; i < out->monitor_count; ++i)
            Com_Text(out->monitor[i], sizeof out->monitor[i], "%s", monitors[i].name);
    }
    if (Sys_GetDisplayInfo(&info)) {
        out->display_w = info.desktop_width;
        out->display_h = info.desktop_height;
        out->current_mhz = (uint32_t)lroundf(info.refresh_hz * (float)MOTECH_MILLIHERTZ_PER_HERTZ);
        size_t modes = 0;
        if (Sys_GetDisplayModes(out->mode, OPT_MODE_MAX, &modes))
            out->mode_count = (int)modes;
        else
            (void)fprintf(stderr, "options: the display modes could not be listed\n");
    }
}

/**
 * Binds the mounted pack to every consumer that reads assets: the model renderer images, the model registry, the level
 * sections, the options rows and the menu pictures.
 *
 * @return MOTECH_OK, or the status of the first refused step with its name on stderr.
 */
static int bind_assets(void) {
    const R_ModelImageSource images = {
        .load = model_image_load, .release = model_image_release, .user = vfs, .normal = model_normal_load};
    const uint64_t memory = Sys_MemoryLimit(); /* a 32 bit program reaches no more than its addresses */
    R_LevelLightBudget((memory < SIZE_MAX ? (size_t)memory : SIZE_MAX) / LIGHT_BUDGET_SHARE);
    int status = R_ModelBindImages(&images);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the model images were refused: %s\n", motech_status_name(status));
        return status;
    }
    assets_bound = true;
    Geometry_ModelsBind(vfs);
    status = Scene_LevelsBind(vfs);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the level sections were refused: %s\n", motech_status_name(status));
        return status;
    }
    status = Pack_CheatsBind(motech_engine_cvars(engine));
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the unlock switches of the packs were refused: %s\n", motech_status_name(status));
        return status;
    }
    static OptBinding options;
    options = (OptBinding){.cvars = motech_engine_cvars(engine),
                           .config = motech_engine_config(engine),
                           .cheat_is_on = Cheat_IsOn,
                           .cheat_set = Cheat_Set,
                           .cheat_is_locked = Cheat_Locked,
                           .mods = {Pack_CheatsCount, Pack_CheatsTitle, Pack_CheatsState, Pack_CheatsSet},
                           .outputs = options_outputs,
                           .credits_line = Credits_Line,
                           .audio = S_Options,
                           .controls_reset = UI_ControlsReset};
    status = Options_Bind(&options);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the options rows were refused: %s\n", motech_status_name(status));
        return status;
    }
    status = UI_Boot(vfs);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the menu pictures did not load: %s\n", motech_status_name(status));
        return status;
    }
    (void)Mods_Open(user_dir, active_fs_game, nullptr);
    Awards_SetMod(Mods_Id(Mods_Current()), Mods_Name(Mods_Current()));
    const ExpansionsHooks exp_hooks = {
        .entry = expansions_entry,
        .open = expansions_open,
        .open_rage_wars = expansions_open_rage_wars,
        .turn = expansions_turn,
        .add = expansions_add,
        .ctx = nullptr,
    };
    Expansions_Bind(&exp_hooks);
    Content_PakHostSet(&(ContentPakHost){.pick = pak_pick, .read = pak_read});
    IN_TypingSet(name_page_take);
    UI_ScreensRegisterAll(); /* a screen that is refused stops the process, so there is no status to carry */
    return MOTECH_OK;
}

/**
 * Takes down what bind_assets bound, in reverse order.
 */
static void release_assets(void) {
    drop_reads();
    PackArms_Shutdown();
    PackPicture_Shutdown();
    (void)Pack_CheatsBind(nullptr); /* to let go is never refused */
    Pack_ShelfBind(nullptr, nullptr, nullptr);
    Fighter_Shutdown();
    UI_Shutdown();
    Scene_LevelsUnbind();
    Geometry_ModelsRelease();
    (void)R_ModelBindImages(nullptr);
}

/**
 * Names the music tracks of the arenas of a pack.
 *
 * @param pack The pack.
 * @param out The source to complete, whose songs point into the pack.
 * @return The song array to free after the source, or null when memory is gone.
 */
static S_PackSong *pack_songs(const Pack_Additive *pack, S_PackSource *out) {
    S_PackSong *songs = calloc(pack->track_count + 1, sizeof *songs);
    if (!songs)
        return nullptr;
    for (size_t i = 0; i < pack->track_count; ++i) {
        const Pack_Track *track = &pack->tracks[i];
        songs[i] = (S_PackSong){track->arena, track->path, track->gain, track->fade_ms};
    }
    out->songs = songs;
    out->song_count = pack->track_count;
    return songs;
}

/**
 * Gives the sound events the cue owners and the music of every mounted additive pack.
 *
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int register_pack_cues(void) {
    const size_t count = Pack_AdditiveCount();
    S_PackSource *sources = calloc(count + 1, sizeof *sources);
    S_PackOwner **owners = (S_PackOwner **)calloc(count + 1, sizeof *owners);
    S_PackSong **songs = (S_PackSong **)calloc(count + 1, sizeof *songs);
    int status = sources && owners && songs ? MOTECH_OK : MOTECH_ERR_NOMEM;
    for (size_t i = 0; status == MOTECH_OK && i < count; ++i) {
        owners[i] = Pack_CueOwners(Pack_AdditiveAt(i), Pack_PickupsOf(Pack_AdditiveAt(i)->id), &sources[i]);
        songs[i] = pack_songs(Pack_AdditiveAt(i), &sources[i]);
        if (!owners[i] || !songs[i])
            status = MOTECH_ERR_NOMEM;
    }
    if (status == MOTECH_OK)
        S_EventsPacks(sources, count);
    for (size_t i = 0; owners && i < count; ++i)
        free(owners[i]);
    for (size_t i = 0; songs && i < count; ++i)
        free(songs[i]);
    free((void *)songs);
    free((void *)owners);
    free(sources);
    return status;
}

/**
 * Creates the animation and physics plugins of pack characters and gives their tables to the fighter glue.
 *
 * @return MOTECH_OK, or the status of the refused plugin with its name on stderr.
 */
static int bind_fighters(void) {
    int status = motech_ozz_create(&ozz);
    if (status == MOTECH_OK)
        status = motech_animation_api_check(motech_ozz_api(ozz));
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the animation plugin ozz was refused: %s\n", motech_status_name(status));
        return status;
    }
    status = motech_jolt_create(&jolt);
    if (status == MOTECH_OK)
        status = motech_physics_api_check(motech_jolt_api(jolt));
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the physics plugin jolt was refused: %s\n", motech_status_name(status));
        return status;
    }
    Fighter_Bind(motech_ozz_api(ozz), motech_jolt_api(jolt));
    return MOTECH_OK;
}

/**
 * Registers the five plugins on the engine.
 *
 * @param fs_game The active mod folder name, empty for the base game.
 * @return MOTECH_OK, or the status of the first refused step with its name on stderr.
 */
static int register_plugins(const char *fs_game) {
    int status;
    vfs = motech_vfs_create();
    if (!vfs)
        return MOTECH_ERR_NOMEM;
    Com_Text(active_fs_game, sizeof active_fs_game, "%s", fs_game ? fs_game : "");
    Pack_AdditiveSetCheck(Pack_EntriesCheck, nullptr);
    Pack_ShelfBind(motech_engine_cvars(engine), packs_turned, nullptr);
    Com_MatchArenasSet(Pack_ArenaFind, Pack_ArenaName);
    Com_MatchCharactersSet(Pack_CastFind, Pack_CastName);
    Com_MatchWeaponsSet(Pack_ArsenalFind, Pack_ArsenalName);
    status = Pack_MountGame(vfs, user_dir, inst_game.game_id, fs_game[0] ? fs_game : nullptr);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: cannot mount the packs under %s/games/%s: %s\n", user_dir, inst_game.game_id,
                motech_status_name(status));
        return status;
    }
    char why[320] = "";
    status = Pack_PickupsOpen(vfs, why, sizeof why);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the pickups of the additive packs were not taken: %s\n",
                      why[0] ? why : motech_status_name(status));
        return status;
    }
    status = register_pack_cues();
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "plugins: the cues of the additive packs were not taken: %s\n", motech_status_name(status));
        return status;
    }
    status = bind_fighters();
    if (status != MOTECH_OK)
        return status;
    status = bind_assets();
    if (status != MOTECH_OK)
        return status;
    MoTechPluginInfo game = G_Plugin();
    game_inner = game.api;
    /* The copy keeps every callback the game owns whole: init, shutdown, on_input, reseed, state and on_event. */
    game_api = *game_inner;
    game_api.render = game_render;
    game_api.tick = game_tick;
    game.api = &game_api;
    const struct {
        const char *name;
        MoTechPluginInfo info;
    } plugins[] = {
        {"pack", Pack_Plugin(vfs)}, {"renderer", R_Plugin()}, {"input", IN_Plugin()},
        {"audio", S_Plugin()},      {"game", game},
    };
    for (size_t i = 0; i < sizeof plugins / sizeof *plugins; ++i) {
        status = motech_engine_register_plugin(engine, &plugins[i].info);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "plugins: the %s plugin was refused: %s\n", plugins[i].name,
                          motech_status_name(status));
            return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Starts the hang watchdog and tells the crash reporter what the run is doing.
 */
static void crash_watch(void) {
    int seconds = 0;
    if (Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_HANG_SECONDS, &seconds))
        seconds = 0;
    Sys_CrashWatchHangs((unsigned)seconds, Sys_Traced);
    Sys_CrashSetStage(Sys_VideoStage);
    Sys_CrashArmThread();
    Sys_CrashSetActivity("starting up");
    char step[128];
    Com_Text(step, sizeof step, "Started %s", inst_game.product);
    Sys_CrashRecordStep(step);
}

/**
 * Starts the still capture and the badge seed the run line asks for.
 *
 * @param error Receives the reason of a refusal.
 * @param capacity Size of the error buffer.
 * @return True when the settings are valid.
 */
static bool capture_start(char *error, size_t capacity) {
    const MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    int seed = 0;
    if (Sys_CvarInt(cvars, SYS_CVAR_BADGE_SEED, &seed) != MOTECH_OK) {
        Com_Text(error, capacity, "capture: %s is not registered", SYS_CVAR_BADGE_SEED);
        return false;
    }
    const CL_CaptureSetup setup = {.flyover_ticks = Sys_CvarText(cvars, SYS_CVAR_FLYOVER_SHOTS),
                                   .match_ticks = Sys_CvarText(cvars, SYS_CVAR_MATCH_SHOTS),
                                   .directory = Sys_CvarText(cvars, SYS_CVAR_SHOT_DIR),
                                   .badge_seed = (uint32_t)seed,
                                   .save = Sys_CaptureFrame};
    return CL_CaptureOpen(&setup, error, capacity);
}

/**
 * Tells the scenario runner what the renderer made so far.
 *
 * @param out Receives the counts.
 * @return False before the first picture.
 */
static bool runner_work(RunnerRenderWork *out) {
    R_RenderStats stats;
    if (!Sys_GetRenderStats(&stats))
        return false;
    *out = (RunnerRenderWork){.pictures = stats.frames_drawn,
                              .textures = stats.textures_made,
                              .pipelines = stats.pipelines_made,
                              .models = R_ModelsMade(),
                              .texture_bytes = stats.held_texture_bytes};
    return true;
}

/**
 * Tells the scenario runner what the renderer drew for the last picture.
 *
 * @param out Receives the draws and passes of it.
 * @return False before the first picture.
 */
static bool runner_last(RunnerRenderFrame *out) {
    R_RenderStats stats;
    if (!Sys_GetRenderStats(&stats))
        return false;
    *out = (RunnerRenderFrame){.draws = stats.batch_count, .passes = stats.pass_count};
    return true;
}

/**
 * The one place that tells the clock of the engine when the picture just made loaded something: a level, a model, the rig of
 * a pack fighter, or a texture or a pipeline that the GPU got for the first time, as when a bay first shows a fighter. A new
 * kind of 3D load adds its count here.
 */
static void note_loads(void) {
    static uint64_t seen;
    R_RenderStats stats = {0};
    uint64_t loads = Scene_LevelLoads() + R_ModelsMade() + Fighter_LooksMade();
    if (Sys_GetRenderStats(&stats))
        loads += stats.textures_made + stats.pipelines_made;
    if (loads != seen)
        Sys_PlayClockLoaded();
    seen = loads;
}

/**
 * Notes what each picture loaded and gives it to the scenario runner and the still capture.
 *
 * @param interpolated 1 when no simulation tick ran for the picture. Neither reads it.
 */
static void frame_picture(int interpolated) {
    (void)interpolated;
    uint32_t still = 0;
    note_loads();
    if (UI_ScreenTop(UI_LAYER_MENU) >= 0 && !Runner_MatchInPlay())
        Sys_PlayClockMenu();
    RageRunner_Picture();
    if (RageRunner_TakeShot(&still) != 0)
        (void)CL_CaptureMenu(still); /* a refusal is named there, and the scenario goes on */
    CL_CapturePicture();
}

/**
 * Registers the engine commands, then runs the optional config/autoexec.cfg, the run line and the +demo in that order,
 * so a script and +exec reach the match commands before the demo copies the match. The run line comes after autoexec.cfg,
 * so its +set wins.
 *
 * @param options Parsed options.
 * @param hooks What the game lends the commands.
 * @return 0, EXIT_RUNTIME when the commands are refused, or EXIT_USAGE when the run line or the demo is refused.
 */
static int commands_start(const SysOptions *options, const SysCommandHooks *hooks) {
    char error[512];
    if (Sys_CommandsRegister(engine, hooks) != MOTECH_OK) {
        (void)fprintf(stderr, "console: cannot register the engine commands\n");
        return EXIT_RUNTIME;
    }
    const MoTechFs *fs = motech_engine_fs(engine);
    char path[INST_PATH + 32];
    Com_Text(path, sizeof path, "%s/autoexec.cfg", config_dir);
    if (fs->kind(fs->self, path) == MOTECH_FS_FILE)
        (void)motech_console_exec(motech_engine_console(engine), "exec \"autoexec.cfg\"");
    if (!Sys_OptionsApply(engine, options, error, sizeof error)) {
        (void)fprintf(stderr, "%s\n", error);
        return EXIT_USAGE;
    }
    if (options->demo && !Sys_CommandsDemo((int)options->demo_count, options->demo_args, error, sizeof error)) {
        (void)fprintf(stderr, "+demo: %s\n", error);
        return EXIT_USAGE;
    }
    return 0;
}

/**
 * Loads the settings of the user and of the run line into the engine, and starts a capture the run line asks for.
 *
 * @param options Parsed options.
 * @param threading Receives how many threads the game takes.
 * @return 0, or the exit code of a refused setting.
 */
static int engine_settings(const SysOptions *options, Com_ThreadingSettings *threading) {
    char error[512];
    MoTechConfig *settings = motech_engine_config(engine);
    motech_config_set_writer(settings, config_write, config_dir);
    motech_console_set_reader(motech_engine_console(engine), script_read, config_dir);
    motech_console_set_output(motech_engine_console(engine), console_line, nullptr);
    if (!register_all_cvars(motech_engine_cvars(engine)))
        return EXIT_RUNTIME;
    const int config_status = config_load();
    if (config_status != MOTECH_OK) {
        char config_path[INST_PATH + 32];
        Com_Text(config_path, sizeof config_path, "%s/%s", config_dir, SYS_CONFIG_FILE);
        Sys_CrashFatal("corrupt settings", config_path, motech_status_name(config_status));
    }
    /* The one time copy of old gamepad values comes before the run line, so a +set wins over it. */
    if (IN_TuneRegister(motech_engine_cvars(engine)) != MOTECH_OK)
        return EXIT_RUNTIME;
    if (!Sys_OptionsSet(engine, options, error, sizeof error)) {
        (void)fprintf(stderr, "%s\n", error);
        return EXIT_USAGE;
    }
    Sys_CrashRecordCvars(motech_engine_cvars(engine));
    sync_dialog_policy();
    if (!Com_ThreadingSettingsRead(motech_engine_cvars(engine), threading))
        return EXIT_RUNTIME;
    if (!capture_start(error, sizeof error)) {
        (void)fprintf(stderr, "%s\n", error);
        return EXIT_USAGE;
    }
    return 0;
}

/**
 * Registers the plugins and the commands and boots the engine.
 *
 * @param options Parsed options.
 * @return 0, or the exit code of a refused start.
 */
static int engine_boot(const SysOptions *options) {
    const char *fs_game = Sys_CvarText(motech_engine_cvars(engine), SYS_CVAR_FS_GAME);
    if (!fs_game)
        return EXIT_RUNTIME;
    const int plugin_status = register_plugins(fs_game);
    if (plugin_status != MOTECH_OK)
        Sys_CrashFatal("game packs refused", user_dir, motech_status_name(plugin_status));
    int step_hz = 0;
    if (Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_SIM_HZ, &step_hz) != MOTECH_OK)
        return EXIT_RUNTIME;
    const Com_AwardStore awards = {award_present, award_get, award_set};
    const SysCheatOps cheats = {CHEAT_COUNT, Cheat_IsOn, Cheat_Set, Cheat_Need, Cheat_Total, Cheat_Locked,
                                Cheat_UnlockAll};
    static const SysPackOps packs = {Pack_AdditiveCount, Pack_AdditiveAt, console_match_in_play, console_at_menu,
                                     PackScreen_Open};
    const SysCommandHooks hooks = {.start_match = console_start_match, .end_match = console_end_match,
                                   .packs = &packs,
                                   .start_trial = console_start_trial,
                                   .step_view = console_step_view, .show_slot = console_show_slot,
                                   .set_viewports = console_set_viewports,
                                   .awards = &awards, .cheats = &cheats,
                                   .net = Net_GameOpen(motech_engine_console(engine), step_hz)};
    const int started = commands_start(options, &hooks);
    if (started)
        return started;
    crash_watch();
    if (motech_engine_boot(engine) != MOTECH_OK)
        Sys_CrashFatal("engine boot refused", user_dir, motech_engine_contract_error(engine));
    return 0;
}

/**
 * Puts the pak that came with the ROM into the first controller, opens the shelf of the paks and reads the maps of the packs.
 *
 * @return False when the maps were refused.
 */
static bool paks_open(void) {
    if (boot_cpak_path[0]) {
        (void)motech_cvar_set(motech_engine_cvars(engine), "in_pak1", boot_cpak_path);
        (void)motech_config_save(motech_engine_config(engine), SYS_CONFIG_FILE);
        (void)IN_PakReload(0);
        boot_cpak_path[0] = '\0';
    }
    const MoTechFs *players = IN_RunnerStore(motech_engine_fs(engine)); /* a scripted run has no saved player */
    char shelf[INST_PATH];
    int shelved = MOTECH_ERR_INVALID;
    if (snprintf(shelf, sizeof shelf, "%s/saves", user_dir) < (int)sizeof shelf)
        shelved = IN_PakShelfOpen(motech_engine_cvars(engine), players, shelf);
    if (shelved != MOTECH_OK) /* the slots stay as they are and the pages show a pak that cannot be used */
        (void)fprintf(stderr, "input: the Controller Pak shelf is refused: %s\n", motech_status_name(shelved));
    const int climbs = TrialsFlow_Boot(shelf, players);
    if (climbs != MOTECH_OK)
        (void)fprintf(stderr, "trials: the maps of the packs are not read: %s\n", motech_status_name(climbs));
    char profiles[INST_PATH];
    int kept = MOTECH_ERR_INVALID;
    if (snprintf(profiles, sizeof profiles, "%s/achievements", user_dir) < (int)sizeof profiles)
        kept = Awards_Boot(profiles, players);
    if (kept != MOTECH_OK) /* the game plays on, and the pages show the medals alone */
        (void)fprintf(stderr, "awards: the achievements are not read: %s\n", motech_status_name(kept));
    return climbs == MOTECH_OK;
}

/**
 * Opens the audio device and puts the saved audio settings into force. A machine with no audio plays on in silence.
 *
 * @return False when the settings were refused.
 */
static bool audio_start(void) {
    const int audio_rc = S_Open(motech_engine_host(engine));
    audio_open = audio_rc == MOTECH_OK;
    if (!audio_open) {
        (void)fprintf(stderr, "audio: open failed: %s\n", motech_status_name(audio_rc));
        return true;
    }
    /* config.cfg and the run line ran, so the saved audio settings go live here. */
    const int status = S_OptionsOpen(motech_engine_cvars(engine), !Sys_VideoPaused(), audio_refused, nullptr);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "audio: the options did not open: %s\n", motech_status_name(status));
    return status == MOTECH_OK;
}

/* The cartridge that the achievement service has a set for, and its fingerprint there: the MD5 of the image. */
static const char SERVICE_DUMP[] = "us-rev1", SERVICE_HASH[] = "9b2ffe72080b03a5f92eb87ea849cac4";

/**
 * Opens the achievement service for a player who installed from the cartridge it knows. It has no page in the game: the sign in is a
 * file that the plugin keeps in <user>/service. A scripted run opens none. The game plays on without it.
 *
 * @param base The program's own data folder.
 */
static void service_open(const char *base) {
    static InstAssets assets;
    if (RageRunner_Drives() || inst_assets_check(&assets, &inst_game, user_dir, base) != INST_ASSETS_OK)
        return;
    if (!assets.dump || strcmp(assets.dump->id, SERVICE_DUMP) != 0) {
        Com_Note("observer: the achievement service knows no set for the installed cartridge");
        return;
    }
    char folder[INST_PATH + 16], version[64];
    Com_Text(folder, sizeof folder, "%s/service", user_dir);
    /* "<package> <version>+<build> <commit>": the service takes the version alone. */
    const char *second = strchr(inst_game.version, ' ');
    const char *number = second ? second + 1 : inst_game.version;
    Com_Text(version, sizeof version, "%.*s", (int)strcspn(number, " +"), number);
    const MoTechObserverSetup setup = {.table = MOTECH_TABLE_HEADER(MoTechObserverSetup),
                                       .client = inst_game.product,
                                       .version = version,
                                       .content_hash = SERVICE_HASH,
                                       .folder = folder,
                                       .fs = motech_engine_fs(engine)};
    const int status = Observer_Open(motech_retroachievements_open, &setup);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "observer: the achievement service did not open: %s\n", motech_status_name(status));
}

/**
 * Runs the frame loop with the hooks of the scenario runner. Each hook does nothing when no scenario runs.
 *
 * @return The process exit code.
 */
static int engine_play(void) {
    static const SysFrameHooks frame_hooks = {.live_open = RageRunner_LiveOpen,
                                              .live_close = RageRunner_LiveClose,
                                              .interval = RageRunner_Interval,
                                              .picture = frame_picture,
                                              .simulated = RageRunner_UnlockCheck,
                                              .speed = RageRunner_Speed,
                                              .lockstep = CL_CaptureLockstep};
    Sys_FrameHooksSet(&frame_hooks);
    static const RunnerRenderHooks render_hooks = {.last = runner_last, .work = runner_work};
    runner_render_install(&render_hooks);
    const int result = Sys_FrameRun(engine) == MOTECH_OK ? 0 : EXIT_RUNTIME;
    Sys_FrameHooksSet(nullptr);
    return result;
}

/**
 * Takes down everything run_engine started, in reverse order.
 *
 * @param window True when the window opened.
 * @param booted True when the engine booted.
 * @param result The exit code so far.
 * @return The exit code, changed when the capture or the settings could not be saved.
 */
static int engine_teardown(bool window, bool booted, int result) {
    Net_GameClose(); /* tells the other machines while the clock and the game still run */
    Observer_Close(); /* writes its unlocks while the disk and the memory of the game are there */
    Sys_AddContentShutdown();
    TrialsFlow_Shutdown();
    Awards_Shutdown();
    if (!CL_CaptureClose())
        result = EXIT_RUNTIME;
    Sys_FrameReconcileSet(nullptr, nullptr);
    if (audio_open) {
        S_Close();
        audio_open = false;
    }
    if (booted)
        motech_engine_shutdown(engine);
    Sys_CommandsUnregister(engine); /* does nothing when they never registered */
    Com_ThreadsShutdown(); /* the game and its loaders ended: the queued jobs finish and the workers join */
    Sys_CrashWatchHangs(0, nullptr);
    /* Quit saves the archive once: run line values are put back first so the file keeps what the player chose. */
    Sys_OptionsRelease(motech_engine_cvars(engine));
    if (booted && motech_config_save(motech_engine_config(engine), SYS_CONFIG_FILE) != MOTECH_OK) {
        (void)fprintf(stderr, "config: cannot save %s\n", SYS_CONFIG_FILE);
        result = EXIT_RUNTIME;
    }
    R_PluginShutdown(); /* joins the r_smp render thread while the device it draws with is still open */
    if (window)
        Sys_FrameClose();
    if (assets_bound)
        release_assets();
    assets_bound = false;
    Mods_Close();
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    vfs = nullptr;
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    engine = nullptr;
    motech_jolt_destroy(jolt);
    jolt = nullptr;
    motech_ozz_destroy(ozz);
    ozz = nullptr;
    return result;
}

/**
 * Refuses a start whose fs_game names no folder of <user>/mods, or a folder whose name the pack loader rejects. The
 * packs cannot mount with either.
 *
 * @param dialogs True when a message box may open.
 * @param user The user folder.
 * @return 0 to go on, EXIT_USER for a mod that cannot mount or EXIT_RUNTIME for an unregistered cvar.
 */
static int refuse_unusable_mod(bool dialogs, const char *user) {
    const char *mod = Sys_CvarText(motech_engine_cvars(engine), SYS_CVAR_FS_GAME);
    if (!mod)
        return EXIT_RUNTIME;
    if (!mod[0])
        return 0;
    const MoTechFs *fs = motech_fs_host();
    char folder[INST_PATH + 96];
    Com_Text(folder, sizeof folder, "%s/" MOTECH_PACK_MODS_DIR "/%s", user, mod);
    const bool there = fs->kind(fs->self, folder) == MOTECH_FS_DIR;
    if (there && motech_pack_name_valid(mod))
        return 0;
    char title[256], problem[2 * INST_PATH], text[4 * INST_PATH];
    if (there) {
        Com_Text(title, sizeof title, "%s cannot use the mod %s", inst_game.product, mod);
        Com_Text(problem, sizeof problem,
                 "fs_game names the folder %s, and a mod name holds only lowercase letters, digits, - and _. "
                 "Rename the folder and fs_game to match",
                 folder);
    } else {
        Com_Text(title, sizeof title, "%s cannot find the mod %s", inst_game.product, mod);
        Com_Text(problem, sizeof problem, "fs_game names a mod and there is no folder %s. Put the mod there", folder);
    }
    Com_Text(text, sizeof text, "%s, or clear fs_game: take its +set off the start line or its line out of %s/%s.",
             problem, config_dir, SYS_CONFIG_FILE);
    message(dialogs, true, title, text);
    return EXIT_USER;
}

/**
 * Counts this start and arms the support screen on the third one. The game plays on without the screen when the count is
 * refused.
 */
static void support_start(void) {
    const MoTechSupportSplashRun run = {.headless = Sys_CrashDetectHeadless(),
                                        .testbench = RageRunner_Drives() || Sys_SupportTestBench()};
    MoTechSupportSplash splash = {0};
    bool opened = false;
    int status = Sys_SupportBoot(motech_engine_fs(engine), config_dir, run, &splash, &opened);
    if (status == MOTECH_OK && opened)
        status = Support_Arm(&splash, Sys_SupportOpenLink);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "support: %s/" SYS_BOOT_COUNT_FILE " is refused: %s\n", config_dir, motech_status_name(status));
}

/** The settings of the engine that runs the game. */
static MoTechEngineConfig play_config(void) {
    return (MoTechEngineConfig){.table = MOTECH_TABLE_HEADER(MoTechEngineConfig),
                                .tick_rate = SYS_ENGINE_TICK_RATE,
                                .max_steps_per_frame = PICTURE_TICKS_MAX,
                                .clock = Sys_PlaySeconds,
                                .log = Sys_EngineLog,
                                .fs = motech_fs_host()};
}

/**
 * Hands the texture filter, the lighting mode and the shadow tier of the player on before the window opens: the shader
 * prewarm builds the bodies that these settings draw with.
 *
 * @return True when every setting is registered and r_textureFilter names a filter.
 */
static bool prewarm_settings(void) {
    int mode = 0, shadow = 0, dynamic = 0;
    char error[128] = "a graphics setting is not registered";
    const MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    const bool lights = Sys_CvarInt(cvars, "r_shadowQuality", &shadow) == MOTECH_OK &&
                        Sys_CvarInt(cvars, "r_levelDynamicLighting", &dynamic) == MOTECH_OK;
    if (lights && Sys_CvarInt(cvars, "r_textureFilter", &mode) == MOTECH_OK &&
        live_texture_filter(nullptr, mode, error, sizeof error)) {
        Sys_VideoSetPrewarmLights((uint32_t)shadow, dynamic != 0);
        return true;
    }
    (void)fprintf(stderr, "video: %s\n", error);
    return false;
}

/**
 * Creates the engine, boots it, runs the frame loop and tears everything down.
 *
 * @param options Parsed options.
 * @return The process exit code.
 */
static int run_engine(const SysOptions *options, const char *base) {
    int result = EXIT_RUNTIME;
    bool window = false, booted = false;
    const MoTechEngineConfig config = play_config();
    engine = motech_engine_create(&config);
    if (!engine) {
        (void)fprintf(stderr, "engine: cannot create the MoTech engine\n");
        return EXIT_RUNTIME;
    }
    Sys_EngineBind(engine);
    Com_ThreadingSettings threading = {0};
    result = engine_settings(options, &threading);
    if (result)
        goto done;
    result = refuse_unusable_mod(!Sys_CrashDetectHeadless(), user_dir);
    if (result)
        goto done;
    if (!prewarm_settings()) {
        result = EXIT_RUNTIME;
        goto done;
    }
    StartupInboxCtx inbox_ctx = {.options = options, .base = base, .exit_code = EXIT_RUNTIME};
    Sys_VideoSetStartupTask(startup_inbox_task, &inbox_ctx);
    window = Sys_FrameOpen(engine, Sys_VideoDriverOffscreen()) == MOTECH_OK;
    Sys_VideoSetStartupTask(nullptr, nullptr);
    if (!window) {
        result = inbox_ctx.exit_code;
        goto done;
    }
    /* +quit ends the run once the window opened and the startup inbox installed and checked the game data. */
    if (options->quit)
        goto done;
    support_start();
    /* Start the worker pool after the platform window is open so a failed Sys_Init never calls SDL_Quit with live
     * worker threads still attached. */
    if (!Com_ThreadsStart(&threading))
        (void)fprintf(stderr, "threads: the worker pool did not start, jobs run on the thread that asks\n");
    result = engine_boot(options);
    if (result)
        goto done;
    booted = true;
    result = EXIT_RUNTIME;
    if (!paks_open() || !audio_start())
        goto done;
    if (!live_start()) {
        (void)fprintf(stderr, "live: the live apply seam did not start\n");
        goto done;
    }
    packs_mounted(&startup_packs);
    /* A start that extracted a ROM or lacks an optional pack holds its screen until a press. A run with no screen has nobody to
     * press. */
    extract_finish(!Sys_CrashDetectHeadless());
    service_open(base);
    result = engine_play();
done:
    return engine_teardown(window, booted, result);
}

/**
 * Writes the first line of the session log, so a start stalled on slow storage still leaves a trace.
 *
 * @param user User folder.
 */
static void log_start(const char *user) {
    SDL_Time now = 0;
    SDL_DateTime utc = {0};
    if (SDL_GetCurrentTime(&now))
        (void)SDL_TimeToDateTime(now, &utc, false);
    Com_Note("%s: %04d-%02d-%02dT%02d:%02d:%02dZ starting, checking the game packs in %s", inst_game.game, utc.year,
             utc.month, utc.day, utc.hour, utc.minute, utc.second, user);
}

/**
 * Opens the session log in the user folder. A path too long for its buffer keeps the output on the terminal alone.
 */
static void log_open(void) {
    char logs[INST_PATH], log_path[INST_PATH];
    if (snprintf(logs, sizeof logs, "%s/logs", user_dir) < (int)sizeof logs &&
        snprintf(log_path, sizeof log_path, "%s/%s.log", logs, inst_game.game) < (int)sizeof log_path) {
        inst_log_rotate(logs, inst_game.game, 5);
        Sys_TeeStderr(log_path);
        Com_NoteTo(Sys_LogNote);
    }
}

/**
 * Runs the whole program: command line, user folder, game data check, then the engine.
 *
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return The process exit code, zero on a clean shutdown.
 */
int Sys_Main(int argc, char **argv) {
    static SysOptions options;
    char error[512];
    Dbg_Boot();
    /* The scenario runner variant reads its options here and adds its settings to the run line (client/cl_runner.h). */
    const int runner = RageRunner_Boot(&argc, &argv);
    if (runner >= 0)
        return runner;
    if (!Sys_OptionsParse(argc, argv, &options, error, sizeof error)) {
        (void)fprintf(stderr, "%s\n", error);
        return EXIT_USAGE;
    }
    if (options.help) {
        Sys_OptionsUsage(stdout, argv[0]);
        return 0;
    }
    if (options.version) {
        print_version();
        return 0;
    }
    const char *base = SDL_GetBasePath();
    if (!base) {
        (void)fprintf(stderr, "%s: cannot find the program folder\n", inst_game.game);
        return EXIT_PROGRAM_TREE;
    }
    int code = resolve_user(&options, base, user_dir, sizeof user_dir);
    if (code)
        return code;
    log_open();
    log_start(user_dir);
#if !defined(__ANDROID__)
    install_crash_reporter(options.user_dir, Sys_CrashDetectHeadless());
#endif
    if (options.item_count > 0) {
        const MoTechEngineConfig check_cfg = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig),
                                              .tick_rate = SYS_ENGINE_TICK_RATE,
                                              .fs = motech_fs_host()};
        MoTechEngine *check_engine = motech_engine_create(&check_cfg);
        if (!check_engine) {
            Sys_CrashUninstall();
            return EXIT_RUNTIME;
        }
        engine = check_engine;
        motech_console_set_reader(motech_engine_console(check_engine), script_read, config_dir);
        const bool ok = register_all_cvars(motech_engine_cvars(check_engine)) &&
                        Sys_OptionsApply(check_engine, &options, error, sizeof error);
        Sys_OptionsRelease(motech_engine_cvars(check_engine));
        engine = nullptr;
        motech_engine_destroy(check_engine);
        if (!ok) {
            (void)fprintf(stderr, "%s\n", error);
            Sys_CrashUninstall();
            return EXIT_USAGE;
        }
    }
    if (!prepare_assets(&options, user_dir, base, &code)) {
        Sys_CrashUninstall();
        return code;
    }
    /* SIGTERM and SIGINT end the run the way closing the window does. SDL's own handler would only queue a quit event. */
#ifndef _WIN32
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (Sys_WakeInstall())
        (void)fprintf(stderr, "%s: no quit signal handler, SIGTERM ends the run without saving\n", inst_game.game);
#endif
    code = Sys_ProfilerStart(user_dir, inst_game.version) == MOTECH_OK ? run_engine(&options, base) : EXIT_RUNTIME;
    Sys_ProfilerStop();
    Sys_WakeReset();
    Sys_CrashUninstall();
    return RageRunner_Exit(code);
}

#if !defined(__ANDROID__)
/**
 * The desktop entry: Shimmy's uninstaller and crash helper copy first, then the program.
 *
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return The process exit code.
 */
int main(int argc, char **argv) {
    const int uninstall = uninstall_main(argc, argv);
    if (uninstall >= 0)
        return uninstall;
    if (argc > 1 && !strcmp(argv[1], SHIMMY_CRASH_HELPER_FLAG)) {
        EntryCrash crash;
        char err[512];
        if (!crash_config(nullptr, false, &crash, err, sizeof err)) {
            (void)fprintf(stderr, "crash: helper refused: %s\n", err);
            return 1;
        }
        return Sys_CrashHelperMain(argc, argv, &crash.config);
    }
    return Sys_Main(argc, argv);
}
#endif
