/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The start's hold after a ROM extraction:
   1. A start that extracted nothing never holds: no screen, no whoosh, and a press changes nothing.
   2. A start that did holds the completed screen for as long as no press arrives, and drops a press made before its first
      tick.
   3. A press sounds the whoosh once and sweeps the screen to black, and the boot sequence waits for the end of the sweep.
   4. A cover that cannot be shown ends the hold at the press, so the start never stays behind it.
   5. A press on a screen that names a lost essential pack ends the game, and one that names an optional pack goes on.
   6. An automatic run has nobody to press, so its start never holds. The runner rules are the real ones. */
#include <assert.h>
#include <stdio.h>

#include "input/in_runner.h"
#include "motech/extract_packs.h"
#include "motech/status.h"
#include "ui/menu_transition.h"
#include "ui/screens/cover_screens.h"
#include "ui_boot.h"
#include "ui_screen.h"
#include "ui_unpack_hold.h"

static const MoTechExtractScreen *shown;
static int sets, whooshes, cuts, closes;
static int cut_status = MOTECH_OK;
static int font_token;
static const double tick = 1.0 / 60.0;

void UI_BootExtractSet(const MoTechExtractScreen *screen, const struct SysBootFont *font) {
    assert((screen == nullptr) == (font == nullptr));
    shown = screen;
    ++sets;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    assert(owner == COVER_OWNER_MATCH && how == UI_CUT_SETTLED);
    ++cuts;
    return cut_status;
}

int UI_ScreenClose(int owner) {
    assert(owner == COVER_OWNER_MATCH);
    ++closes;
    return MOTECH_OK;
}

static void whoosh(void *user) {
    ++*(int *)user;
}

static const struct SysBootFont *font(void) {
    return (const struct SysBootFont *)(const void *)&font_token;
}

/* A screen that has extracted one ROM and asks for the press. */
static void completed(MoTechExtractScreen *screen) {
    const MoTechExtractTheme theme = {.font = 1u, .capitals_only = true};
    const MoTechExtractSummary summary = {.assets = 3u, .bytes = 4096u, .seconds = 1.0};
    sets = whooshes = cuts = closes = 0;
    shown = nullptr;
    assert(motech_extract_screen_init(screen, 1u, (MoTechExtractSounds){whoosh, &whooshes}, "1.1.0") == MOTECH_OK);
    assert(motech_extract_screen_fonts_ready(screen, &theme) == MOTECH_OK);
    assert(motech_extract_screen_advance(screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK);
    assert(motech_extract_screen_add_rom(screen, "NUS-NRWE-USA") == MOTECH_OK);
    assert(motech_extract_screen_complete(screen, &summary) == MOTECH_OK);
}

static void no_screen_boots_at_once(void) {
    sets = whooshes = cuts = 0;
    UI_UnpackHoldArm(nullptr, font());
    assert(!UI_UnpackHoldActive());
    UI_UnpackHoldTick(true, tick);
    UI_UnpackHoldTick(true, tick);
    assert(sets == 0 && whooshes == 0 && cuts == 0);
}

static void holds_until_a_press_then_sweeps(void) {
    static MoTechExtractScreen screen;
    completed(&screen);
    UI_UnpackHoldArm(&screen, font());
    assert(UI_UnpackHoldActive() && shown == &screen);
    UI_UnpackHoldTick(true, tick); /* pressed while the ROM was extracted */
    for (int i = 0; i < 600; ++i)
        UI_UnpackHoldTick(false, tick);
    assert(UI_UnpackHoldActive() && screen.phase == MOTECH_EXTRACT_COMPLETE && whooshes == 0 && cuts == 0);

    UI_UnpackHoldTick(true, tick);
    assert(screen.phase == MOTECH_EXTRACT_DISMISSED && whooshes == 1 && cuts == 1);
    assert(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS);
    /* The picture under the sweep is the screen of the press, not the black of the dismissed one. */
    assert(shown && shown != &screen && shown->phase == MOTECH_EXTRACT_COMPLETE);
    int ticks = 0;
    for (; UI_UnpackHoldActive() && ticks < 600; ++ticks)
        UI_UnpackHoldTick(true, tick); /* a press during the sweep does nothing */
    const double swept = ticks * tick - menu_sweep_seconds(MENU_SWEEP_MATCH);
    assert(swept > -tick && swept < tick);
    assert(!UI_UnpackHoldActive() && shown == nullptr && closes == 1);
    assert(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE);
    UI_UnpackHoldTick(true, tick); /* a later press neither holds nor sounds again */
    assert(!UI_UnpackHoldActive() && whooshes == 1 && cuts == 1 && closes == 1);
}

static void a_refused_cover_ends_the_hold(void) {
    static MoTechExtractScreen screen;
    completed(&screen);
    cut_status = MOTECH_ERR_NOT_FOUND;
    UI_UnpackHoldArm(&screen, font());
    UI_UnpackHoldTick(false, tick);
    UI_UnpackHoldTick(true, tick);
    assert(!UI_UnpackHoldActive() && shown == nullptr && whooshes == 1 && closes == 0);
    assert(menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE);
    cut_status = MOTECH_OK;
}

/* A screen that names a pack that did not load. */
static void stopped(MoTechExtractScreen *screen, bool essential) {
    static const char *const items[] = {"us-rev1.pk3/levels/0007/level.json"};
    const MoTechExtractFailure lost = {.pack = essential ? "Rage Wars" : "Turok 2", .missing = 1, .items = items, .item_count = 1,
                                       .essential = essential};
    sets = whooshes = cuts = closes = 0;
    assert(motech_extract_screen_init(screen, 3u, (MoTechExtractSounds){whoosh, &whooshes}, "1.1.0") == MOTECH_OK);
    assert(motech_extract_screen_add_failure(screen, &lost) == MOTECH_OK);
    assert(motech_extract_screen_stop(screen) == MOTECH_OK);
}

static void a_lost_essential_pack_ends_the_game(void) {
    static MoTechExtractScreen screen;
    stopped(&screen, true);
    UI_UnpackHoldArm(&screen, font());
    assert(!UI_UnpackHoldTick(true, tick) && !UI_UnpackHoldTick(false, tick)); /* the stale press does not end it */
    assert(UI_UnpackHoldTick(true, tick) && whooshes == 0 && cuts == 0);
    assert(UI_UnpackHoldActive() && shown == &screen && UI_UnpackHoldTick(false, tick)); /* black until the game has ended */
}

static void a_lost_optional_pack_goes_on(void) {
    static MoTechExtractScreen screen;
    stopped(&screen, false);
    UI_UnpackHoldArm(&screen, font());
    assert(!UI_UnpackHoldTick(false, tick) && !UI_UnpackHoldTick(true, tick));
    assert(whooshes == 1 && cuts == 1 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS);
    for (int i = 0; UI_UnpackHoldActive() && i < 600; ++i)
        assert(!UI_UnpackHoldTick(false, tick));
    assert(!UI_UnpackHoldActive() && closes == 1);
}

static void an_automatic_run_never_holds(void) {
    static MoTechExtractScreen screen;
    completed(&screen);
    assert(IN_RunnerBegin(nullptr) == MOTECH_OK);
    UI_UnpackHoldArm(&screen, font());
    assert(!UI_UnpackHoldActive() && shown == nullptr && sets == 0);
}

int main(int argc, char **argv) {
    (void)argv;
    if (argc > 1) { /* a process of its own, since a run that began stays automatic */
        an_automatic_run_never_holds();
        puts("unpack_hold: ok");
        return 0;
    }
    no_screen_boots_at_once();
    holds_until_a_press_then_sweeps();
    a_refused_cover_ends_the_hold();
    a_lost_optional_pack_goes_on();
    a_lost_essential_pack_ends_the_game();
    puts("unpack_hold: ok");
    return 0;
}
