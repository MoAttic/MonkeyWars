/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The start's hold after a ROM extraction:
   1. A start that extracted nothing never holds: no screen, no whoosh, and a press changes nothing.
   2. A start that did holds the completed screen for as long as no press arrives, and drops a press made before its first
      tick.
   3. A press sounds the whoosh once and the screen leaves in its dismiss time, then the boot sequence may run.
   4. A refused tick is reported and keeps the hold. */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "motech/status.h"
#include "ui_boot.h"
#include "ui_unpack_hold.h"

static const MoTechExtractScreen *shown;
static int sets, whooshes;
static int font_token;

void UI_BootExtractSet(const MoTechExtractScreen *screen, const struct SysBootFont *font) {
    assert((screen == nullptr) == (font == nullptr));
    shown = screen;
    ++sets;
}

static void whoosh(void *user) {
    ++*(int *)user;
}

static const struct SysBootFont *font(void) {
    return (const struct SysBootFont *)(const void *)&font_token;
}

/* A screen that has extracted one ROM and asks for the press. */
static void completed(MoTechExtractScreen *screen) {
    const MoTechExtractTheme theme = {.font = 1u, .accent = {1.0f, 0.7f, 0.25f, 1.0f}, .capitals_only = true};
    const MoTechExtractSummary summary = {.assets = 3u, .bytes = 4096u, .seconds = 1.0};
    sets = whooshes = 0;
    shown = nullptr;
    assert(motech_extract_screen_init(screen, (MoTechExtractSounds){whoosh, &whooshes}) == MOTECH_OK);
    assert(motech_extract_screen_fonts_ready(screen, &theme) == MOTECH_OK);
    assert(motech_extract_screen_advance(screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK);
    assert(motech_extract_screen_add_rom(screen, "NUS-NRWE-USA") == MOTECH_OK);
    assert(motech_extract_screen_complete(screen, &summary) == MOTECH_OK);
}

static int tick(bool pressed) {
    return UI_UnpackHoldTick(pressed, 1.0 / 60.0);
}

static void no_screen_boots_at_once(void) {
    sets = whooshes = 0;
    UI_UnpackHoldArm(nullptr, font());
    assert(!UI_UnpackHoldActive());
    assert(tick(true) == MOTECH_OK && tick(true) == MOTECH_OK);
    assert(sets == 0 && whooshes == 0);
}

static void holds_until_a_press_then_leaves(void) {
    static MoTechExtractScreen screen;
    completed(&screen);
    UI_UnpackHoldArm(&screen, font());
    assert(UI_UnpackHoldActive() && shown == &screen);
    assert(tick(true) == MOTECH_OK && whooshes == 0); /* pressed while the ROM was extracted */
    for (int i = 0; i < 600; ++i)
        assert(tick(false) == MOTECH_OK);
    assert(UI_UnpackHoldActive() && screen.phase == MOTECH_EXTRACT_COMPLETE && whooshes == 0);

    assert(tick(true) == MOTECH_OK && whooshes == 1 && screen.phase == MOTECH_EXTRACT_DISMISSING);
    assert(tick(true) == MOTECH_OK && whooshes == 1); /* a second press neither restarts nor sounds it */
    int ticks = 2;
    while (UI_UnpackHoldActive()) {
        assert(tick(false) == MOTECH_OK && ticks < 1000);
        ++ticks;
    }
    assert(ticks == (int)ceil(MOTECH_EXTRACT_DISMISS_SECONDS * 60.0));
    assert(shown == nullptr && screen.phase == MOTECH_EXTRACT_DISMISSED && whooshes == 1);
    assert(tick(true) == MOTECH_OK && whooshes == 1);
}

static void refusals_are_reported(void) {
    static MoTechExtractScreen screen;
    completed(&screen);
    UI_UnpackHoldArm(&screen, font());
    assert(tick(false) == MOTECH_OK);
    assert(UI_UnpackHoldTick(false, -1.0) == MOTECH_ERR_INVALID && UI_UnpackHoldActive());
    assert(tick(true) == MOTECH_OK);
    while (UI_UnpackHoldActive())
        assert(tick(false) == MOTECH_OK);
}

int main(void) {
    no_screen_boots_at_once();
    holds_until_a_press_then_leaves();
    refusals_are_reported();
    puts("unpack_hold: ok");
    return 0;
}
