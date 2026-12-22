/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The thirteen options row tables over the real cvar table: every page registers and builds, rows read and turn their
 * cvars, links and the cvar defaults hold, and r_smp stays an Experimental toggle that defaults to 0 under Enhanced
 * Options. The screen registry, the screen calls and the audio events are mocked. */
#include "motech/audio.h"
#include "motech/cvar.h"
#include "sys/sys_cvars.h"
#include "test_check.h"

#include <string.h>

#include "audio/s_events.h"
#include "ui/ui_screen.h"

#include "sys/sys_cvars.c"
#include "ui/screens/options_rows.c"
#include "ui/screens/options_screens.c"
#include "game/src/MENU/OPTIONS/OPTIONS.c"

static int s_registered, s_opened, s_closed, s_refreshed, s_cues, s_fades, s_tracks;
static UI_ScreenDef s_defs[16];
static int s_cheats[4];

int UI_ScreenRegister(const UI_ScreenDef *def) {
    s_defs[s_registered++] = *def;
    return MOTECH_OK;
}
int UI_ScreenOpen(int owner) { s_opened = owner; return MOTECH_OK; }
int UI_ScreenClose(int owner) { s_closed = owner; return MOTECH_OK; }
int UI_ScreenRefresh(int owner) { (void)owner; ++s_refreshed; return MOTECH_OK; }
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source; (void)voice;
    s_cues += cue == OPT_CUE_TICK;
    return MOTECH_OK;
}
int S_MusicFade(float gain, uint32_t milliseconds) { (void)gain; (void)milliseconds; ++s_fades; return MOTECH_OK; }
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)gain; (void)loop;
    s_tracks += track == OPT_TRACK_MENU;
    return MOTECH_OK;
}
static int cheat_is_on(int index) { return s_cheats[index]; }
static void cheat_set(int index, int on) { s_cheats[index] = on; }

/**
 * Finds a row of a page by its caption.
 *
 * @param owner Screen owner id.
 * @param caption Row caption.
 * @param id Receives the node id of the row.
 * @return The row, or nullptr.
 */
static const OptRow *row_named(int owner, const char *caption, int *id) {
    const OptPage *page = Options_PageFind(owner);
    for (int i = 0; page && i < page->count; ++i)
        if (!strcmp(page->rows[i].caption, caption)) {
            *id = i + 1;
            return &page->rows[i];
        }
    return nullptr;
}

/**
 * Runs the options row table checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    static const int owners[] = {4, 6, 13, 28, 20001, 20002, 20005, 20007, 20028, 20029, 20030, 20032, 20033};
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    char text[OPT_VALUE_BYTES];
    int id = 0, focus = 0;
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    /* The mixer registers the two volume cvars, so the test stands in for it. */
    Test_Check(motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE) != nullptr &&
                   motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1", MOTECH_CVAR_ARCHIVE) != nullptr,
               "the volume cvars register");
    Test_Check(Options_Bind(&(OptBinding){.cvars = cvars}) == MOTECH_ERR_INVALID, "a binding with no config is refused");
    static int config_stand_in;
    OptBinding binding = {.cvars = cvars, .config = (MoTechConfig *)&config_stand_in,
                          .cheat_is_on = cheat_is_on, .cheat_set = cheat_set};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");

    UI_ScreensOptions();
    Test_Check(s_registered == 13, "thirteen screens register");
    for (int i = 0; i < 13; ++i) {
        const OptPage *page = Options_PageFind(owners[i]);
        Test_Check(page && s_defs[i].owner == owners[i], "each owner has a page and a screen");
        Test_Check(s_defs[i].backdrop == UI_BACKDROP_ROCK && s_defs[i].layer == UI_LAYER_MENU,
                   "each options page is solid rock on the menu layer");
        const MwuiNode *root = s_defs[i].build(s_defs[i].state, &focus);
        Test_Check(root && root->child_count == page->count + 1 && focus >= 1, "each page builds a tree with a focus");
        for (int r = 0; r < page->count; ++r) {
            const MwuiNode *node = &root->children[r + 1];
            if (node->value_key) {
                const char *words = s_defs[i].text(s_defs[i].state, node->value_key);
                Test_Check(words && words[0], "each value row reads its cvar");
            }
        }
    }
    Test_Check(Options_PageFind(1) == nullptr, "a screen that is not an options page has no table");

    /* A toggle turns and wraps. */
    const OptRow *vsync = row_named(20002, "VSYNC", &id);
    Test_Check(vsync && Options_RowValue(vsync, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON"), "vsync starts on");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0}) == MOTECH_OK, "accept turns vsync");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_VSYNC)->string, "0"), "vsync is off");
    Test_Check(s_refreshed == 1, "a turned row refreshes its page once");

    /* A range clamps at its end. */
    const OptRow *scale = row_named(20002, "RENDER SCALE", &id);
    for (int i = 0; i < 40; ++i)
        Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1}) == MOTECH_OK, "a range turns");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_RENDER_SCALE)->string, "200"), "render scale clamps at 200");
    Test_Check(Options_RowLevel(scale) == 1.0f, "the slider level is full");

    /* A text choice and an unset choice. */
    const OptRow *spatial = row_named(20028, "SPATIAL", &id);
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, 1}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, SYS_CVAR_AUDIO_SPATIAL)->string, "hrtf"), "spatial moves to hrtf");
    (void)spatial;
    const OptRow *blood = row_named(4, "BLOOD COLOR", &id);
    Test_Check(Options_RowValue(blood, text, sizeof text) == MOTECH_OK && !strcmp(text, "UNSET"), "an unmade choice reads unset");

    /* Cheats go through the hooks, links open their screen, back closes through a save. */
    row_named(28, "CHEAT TWO", &id);
    Test_Check(G_MenuOptionsAction(28, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0}) == MOTECH_OK && s_cheats[1] == 1, "a cheat turns on");
    row_named(20001, "VIDEO", &id);
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0}) == MOTECH_OK && s_opened == 20002, "video opens");
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){MWUI_ACT_ACTIVATE, 99, 0}) == MOTECH_ERR_INVALID, "a row that does not exist is refused");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){MWUI_ACT_ACTIVATE, 1, 0}) == MOTECH_ERR_NOT_FOUND, "another owner is not an options screen");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){MWUI_ACT_BACK, 0, 0}) == MOTECH_ERR_NOT_FOUND && s_closed == 0,
               "back on another owner closes nothing");

    /* Volume rows play the tick cue and move the music through the audio events. */
    row_named(20028, "MUSIC", &id);
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.5") == MOTECH_OK, "music volume sets");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, 1}) == MOTECH_OK && s_cues == 1 && s_tracks == 1,
               "music turns, ticks and plays the menu track");
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.1") == MOTECH_OK, "music volume lowers");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, -1}) == MOTECH_OK && s_fades == 1,
               "music at zero fades out");

    /* r_smp is the one Experimental toggle under Enhanced Options and defaults to 0. */
    const OptPage *advanced = Options_PageFind(20007);
    const OptRow *smp = row_named(20007, "THREADED PRESENT (EXPERIMENTAL)", &id);
    Test_Check(smp && smp->experimental && smp->kind == OPT_ROW_TOGGLE && !strcmp(smp->cvar, "r_smp"), "r_smp is an Experimental toggle");
    Test_Check(id > 1 && advanced->rows[id - 2].kind == OPT_ROW_LABEL && !strcmp(advanced->rows[id - 2].caption, "ENHANCED OPTIONS"),
               "r_smp sits under the Enhanced Options label");
    Test_Check(!strcmp(motech_cvar_find(cvars, "r_smp")->string, "0"), "r_smp defaults to 0");
    Test_Check(G_MenuOptionsAction(20007, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, "r_smp")->string, "1"), "r_smp turns on");
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r)
            if (Options_PageAt(p)->rows[r].cvar && !strcmp(Options_PageAt(p)->rows[r].cvar, "r_smp"))
                Test_Check(Options_PageAt(p)->owner == 20007, "r_smp lives on the advanced video page only");

    /* An unregistered cvar fails fast. */
    const OptRow ghost = {.kind = OPT_ROW_TOGGLE, .caption = "GHOST", .cvar = "no_such_cvar", .labels = k_onoff};
    Test_Check(Options_RowAdjust(&ghost, 1) == MOTECH_ERR_NOT_FOUND, "a missing cvar is named, never defaulted");
    motech_cvar_registry_destroy(cvars);
    return 0;
}
