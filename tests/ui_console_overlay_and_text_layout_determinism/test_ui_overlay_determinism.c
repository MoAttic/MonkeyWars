/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One UI frame with every overlay up (a notice with an inline keycap, the session fade, the startup
 * bar and the console) at each odd size and tick rate, digested in fresh processes poisoned 0xA5
 * and 0x5A. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "../test_text.h"
#include "PORT/MENU_SEAM.H"
#include "motech/console.h"
#include "uco_recorder.h"
#include "ui/ui_boot.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include "ui_test_pack.h"

enum { BUILT_HZ = 30 };

/* The game's menu hooks: no screen of this frame opens or acts. */
int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
    return 0;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

static const char *words(void *user, const char *key) {
    (void)user;
    (void)key;
    return "PRESS THE " MWUI_CAP_MARK "cap/kb_enter" MWUI_CAP_MARK " KEY";
}

static const MwuiNode notice_rows[] = {{.kind = MWUI_LABEL, .id = 1, .text_key = "prompt"}};
static const MwuiNode notice_root = {.kind = MWUI_PANEL, .id = 2, MWUI_CHILDREN(notice_rows)};

static void notice_up(void) {
    const UI_Scene scene = {.root = &notice_root,
                            .theme = mwui_theme_shared(), .type = &UI_SCREEN_MENU,
                            .design_w = 320,
                            .design_h = 240,
                            .backdrop = UI_BACKDROP_CLEAR,
                            .text = words};
    Test_Check(UI_SceneSet(UI_LAYER_NOTICE, &scene), "the notice scene sets");
    for (int i = 0; i < STEPS_IN; ++i)
        UI_SceneStep(MENU_STEP, nullptr);
    menu_lag_set(0.0);
}

/* A tenth of a second of renders at one rate: the fade and the bar move at the built frame rate,
 * the veil between. */
static void render_at(const UcoAssets *fx, const MoTechConsole *console, UcoRecorder *rec,
                      UcoSize size, unsigned hz) {
    const MoTechRendererApi api = uco_api(rec);
    const unsigned frames = hz / 10 + 1;
    unsigned built = 0;
    UI_FadeReset();
    UI_FadeBuilt(0);
    for (unsigned k = 0; k < frames; ++k) {
        const double at = (double)k * BUILT_HZ / hz;
        while (built < (unsigned)at)
            UI_FadeBuilt((uint8_t)(++built * 40u));
        UI_FadePhaseSet(at - (double)built);
        UI_ProgressOverlaySet(true, (float)k / (float)frames, "UNPACKING EU...");
        uco_recorder_clear(rec);
        const int status =
            UI_FrameEmit(fx->assets, &api, console, (float)size.width, (float)size.height, 240);
        Test_Check(status == MOTECH_OK, "the frame draws");
        Test_Check(rec->slices >= 1 && rec->glyph_count > 0 && rec->bar_tracks == 1,
                   "the notice, the startup bar and the console are in the frame");
    }
}

static uint64_t scenario(void) {
    ui_test_pack_load();
    UcoAssets fx;
    uco_assets_open(&fx);
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    motech_console_set_open(console, true);
    for (int i = 0; i < 30; ++i) {
        char line[64];
        Test_Text(line, sizeof line, "%d: a line of the log\001", i);
        motech_console_print(console, line);
    }
    motech_console_input_text(console,
                              "set name \"a very long value that no narrow drawer holds\"");
    notice_up();

    static UcoRecorder rec;
    rec.digest = uco_digest_seed;
    rec.font_atlas = UI_AssetsFont(fx.assets)->banks[0];
    for (size_t s = 0; s < UCO_SIZE_COUNT; ++s)
        for (size_t r = 0; r < UCO_RATE_COUNT; ++r)
            render_at(&fx, console, &rec, uco_sizes[s], uco_rates[r]);

    UI_ProgressOverlaySet(false, 0.0f, nullptr);
    UI_FadeReset();
    UI_SceneClearAll();
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    uco_assets_close(&fx);
    return rec.digest;
}

int main(int argc, char **argv) {
    Test_Check(argc == 4, "usage: run <fill> <file>, or check <file> <file>");
    if (strcmp(argv[1], "check") == 0) {
        const uint64_t digest = uco_same_digest(
            argv[2], argv[3], "the overlay draws are bit identical whatever memory held before");
        printf("ui overlay digest %016llx\n", (unsigned long long)digest);
        return 0;
    }
    Test_Check(strcmp(argv[1], "run") == 0, "the mode is run or check");
    uco_poisoned_run((unsigned char)strtoul(argv[2], nullptr, 0), scenario, argv[3]);
    return 0;
}
