/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The start's hold after a ROM extraction:
   1. A start that extracted nothing never holds: no screen, no whoosh, and a press changes nothing.
   2. A start that did holds the completed screen for as long as no press arrives, and drops a press made before its first
      tick.
   3. A press sounds the whoosh once and ends the hold in the same tick, so the boot sequence may run at once. */
#include <assert.h>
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
    const MoTechExtractTheme theme = {.font = 1u, .capitals_only = true};
    const MoTechExtractSummary summary = {.assets = 3u, .bytes = 4096u, .seconds = 1.0};
    sets = whooshes = 0;
    shown = nullptr;
    assert(motech_extract_screen_init(screen, 1u, (MoTechExtractSounds){whoosh, &whooshes}) == MOTECH_OK);
    assert(motech_extract_screen_fonts_ready(screen, &theme) == MOTECH_OK);
    assert(motech_extract_screen_advance(screen, MOTECH_EXTRACT_PAUSE_SECONDS) == MOTECH_OK);
    assert(motech_extract_screen_add_rom(screen, "NUS-NRWE-USA") == MOTECH_OK);
    assert(motech_extract_screen_complete(screen, &summary) == MOTECH_OK);
}

static void no_screen_boots_at_once(void) {
    sets = whooshes = 0;
    UI_UnpackHoldArm(nullptr, font());
    assert(!UI_UnpackHoldActive());
    UI_UnpackHoldTick(true);
    UI_UnpackHoldTick(true);
    assert(sets == 0 && whooshes == 0);
}

static void holds_until_a_press_then_leaves(void) {
    static MoTechExtractScreen screen;
    completed(&screen);
    UI_UnpackHoldArm(&screen, font());
    assert(UI_UnpackHoldActive() && shown == &screen);
    UI_UnpackHoldTick(true); /* pressed while the ROM was extracted */
    for (int i = 0; i < 600; ++i)
        UI_UnpackHoldTick(false);
    assert(UI_UnpackHoldActive() && screen.phase == MOTECH_EXTRACT_COMPLETE && whooshes == 0);

    UI_UnpackHoldTick(true);
    assert(!UI_UnpackHoldActive() && shown == nullptr && sets == 2);
    assert(screen.phase == MOTECH_EXTRACT_DISMISSED && whooshes == 1);
    UI_UnpackHoldTick(true); /* a second press neither holds nor sounds again */
    assert(!UI_UnpackHoldActive() && sets == 2 && whooshes == 1);
}

int main(void) {
    no_screen_boots_at_once();
    holds_until_a_press_then_leaves();
    puts("unpack_hold: ok");
    return 0;
}
