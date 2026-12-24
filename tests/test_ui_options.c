/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options row tables over the real cvar table: every page registers and builds, tabbed pages switch sections cleanly,
 * frame interpolation is absent from Video Options, anti-aliasing formats OFF/2X/4X/8X, percentages show %, and r_smp
 * stays an Experimental toggle that defaults to 0 under Enhanced Options. */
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
static bool s_paused;
static const OptRow *s_mirrored;
bool G_MatchPaused(void) { return s_paused; }
int G_OptionRowMirror(const OptRow *row) { s_mirrored = row; return MOTECH_OK; }
static int cheat_is_on(int index) { return s_cheats[index]; }
static void cheat_set(int index, int on) { s_cheats[index] = on; }

static const OptRow *row_named(int owner, const char *caption, int *id) {
    const OptPage *page = Options_PageFind(owner);
    for (int i = 0; page && i < page->count; ++i)
        if (Options_RowCaption(&page->rows[i]) && !strcmp(Options_RowCaption(&page->rows[i]), caption)) {
            *id = i + 1;
            return &page->rows[i];
        }
    return nullptr;
}

int main(void) {
    static const int owners[] = {4, 6, 13, 28, 20001, 20002, 20005, 20007, 20028, 20029, 20030, 20032, 20034};
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    char text[OPT_VALUE_BYTES];
    int id = 0, focus = 0;
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    Test_Check(motech_cvar_register(cvars, MOTECH_CVAR_S_VOLUME, "1", MOTECH_CVAR_ARCHIVE) != nullptr &&
                   motech_cvar_register(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1", MOTECH_CVAR_ARCHIVE) != nullptr,
               "the volume cvars register");
    /* Every real option of every page is backed by a registered cvar, so none is a row without a setting. */
    for (int p = 0; p < Options_PageCount(); ++p) {
        for (int r = 0; r < Options_PageAt(p)->count; ++r) {
            const OptRow *row = &Options_PageAt(p)->rows[r];
            const bool valued = row->kind == OPT_ROW_TOGGLE || row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_FRACTION ||
                                row->kind == OPT_ROW_CHOICE;
            Test_Check(!valued || (row->cvar && motech_cvar_find(cvars, row->cvar)), "every option row has a cvar");
        }
    }
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_FPS_UNLOCK)->string, "1"), "the frame rate unlock defaults on");
    Test_Check(Options_Bind(&(OptBinding){.cvars = cvars}) == MOTECH_ERR_INVALID, "a binding with no config is refused");
    static int config_stand_in;
    OptBinding binding = {.cvars = cvars, .config = (MoTechConfig *)&config_stand_in,
                          .cheat_is_on = cheat_is_on, .cheat_set = cheat_set};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");

    UI_ScreensOptions();
    Test_Check(s_registered == 13, "thirteen options screens register");
    for (int i = 0; i < 13; ++i) {
        const OptPage *page = Options_PageFind(owners[i]);
        Test_Check(page && s_defs[i].owner == owners[i], "each owner has a page and a screen");
        Test_Check(s_defs[i].backdrop == UI_BACKDROP_ROCK && s_defs[i].layer == UI_LAYER_MENU,
                   "each options page is solid rock on the menu layer");
        const MwuiNode *root = s_defs[i].build(s_defs[i].state, &focus);
        Test_Check(root && root->child_count >= 1 && focus >= 1, "each page builds a tree with a focus");
        for (int r = 0; r < page->count; ++r) {
            const OptRow *row = &page->rows[r];
            if (row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_FRACTION || row->kind == OPT_ROW_TOGGLE ||
                row->kind == OPT_ROW_CHOICE || row->kind == OPT_ROW_CHEAT) {
                Test_Check(Options_RowValue(row, text, sizeof text) == MOTECH_OK && text[0],
                           "each value row reads its cvar");
            }
        }
    }
    Test_Check(Options_PageFind(1) == nullptr, "a screen that is not an options page has no table");

    /* Options root has no header and matches the v1.0.40 rows plus EXPANSIONS. */
    const OptPage *opt_root = Options_PageFind(20001);
    const MwuiNode *opt_tree = Options_PageBuild(opt_root, &focus);
    Test_Check(opt_tree->child_count == 7, "options root has no header and seven rows");
    for (int i = 0; i < Options_PageCount(); ++i) {
        const OptPage *any = Options_PageAt(i);
        const MwuiNode *any_tree = any ? Options_PageBuild(any, &focus) : nullptr;
        Test_Check(any_tree && (any->tab_count > 0 || any_tree->child_count == any->count),
                   "an untabbed options page builds its rows and no invented header");
    }

    /* Video Options is tabbed (DISPLAY, GRAPHICS, INTERFACE) with no Frame Interpolation row. */
    const OptPage *video = Options_PageFind(20002);
    Test_Check(video->tab_count == 3 && !strcmp(video->tabs[0], "DISPLAY") &&
                   !strcmp(video->tabs[1], "GRAPHICS") && !strcmp(video->tabs[2], "INTERFACE"),
               "video options uses the three v1.0.40 tabs");
    Test_Check(!row_named(20002, "FRAME INTERPOLATION", &id) && !row_named(20002, "FRAME INTERPOLATION:", &id),
               "frame interpolation is removed from video options");
    const MwuiNode *vid_tree = Options_PageBuild(video, &focus);
    Test_Check(vid_tree->children[0].kind == MWUI_TABS && vid_tree->children[0].id == OPT_TAB_ID &&
                   !strcmp(vid_tree->children[0].text_key, "DISPLAY"),
               "video options opens on the DISPLAY tab");

    /* A toggle turns and wraps. */
    const OptRow *vsync = row_named(20002, "VSYNC:", &id);
    Test_Check(vsync && Options_RowValue(vsync, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON"), "vsync starts on");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0}) == MOTECH_OK, "accept turns vsync");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_VSYNC)->string, "0"), "vsync is off");
    Test_Check(s_refreshed == 1, "a turned row refreshes its page once");

    /* A range clamps at its end and formats percent when marked. */
    const OptRow *scale = row_named(20002, "RENDER SCALE:", &id);
    for (int i = 0; i < 40; ++i)
        Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK, "a range turns");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_RENDER_SCALE)->string, "200"), "render scale clamps at 200");
    Test_Check(Options_RowValue(scale, text, sizeof text) == MOTECH_OK && !strcmp(text, "200%"),
               "render scale displays a percent sign");
    Test_Check(Options_RowLevel(scale) == 1.0f, "the slider level is full");

    /* Switch to GRAPHICS tab and check brightness, anti-aliasing and r_smp. */
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, OPT_TAB_ID, 1, 0}) == MOTECH_OK,
               "video tab switches to GRAPHICS");
    vid_tree = Options_PageBuild(video, &focus);
    Test_Check(!strcmp(vid_tree->children[0].text_key, "GRAPHICS"), "GRAPHICS tab is active");
    const OptRow *bright = row_named(20002, "BRIGHTNESS:", &id);
    Test_Check(bright && Options_RowValue(bright, text, sizeof text) == MOTECH_OK && !strcmp(text, "50%"),
               "brightness displays 50%");
    const OptRow *msaa = row_named(20002, "ANTI-ALIASING:", &id);
    Test_Check(msaa && Options_RowValue(msaa, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF"),
               "anti-aliasing starts OFF");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK &&
                   Options_RowValue(msaa, text, sizeof text) == MOTECH_OK && !strcmp(text, "2X") &&
                   !strcmp(motech_cvar_find(cvars, "r_msaa")->string, "2"),
               "anti-aliasing steps to 2X");

    /* FOG cycles OFF, ON and VOLUMETRIC, starts OFF, and each step writes r_fog. */
    const OptRow *fog = row_named(20002, "FOG:", &id);
    Test_Check(fog && fog->kind == OPT_ROW_CHOICE && !strcmp(fog->cvar, "r_fog") &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"),
               "fog starts OFF with r_fog 0");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "1"),
               "fog steps to ON");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "VOLUMETRIC") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "2"),
               "fog steps to VOLUMETRIC");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, -1, 0}) == MOTECH_OK &&
                   G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, -1, 0}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"),
               "fog steps back to OFF");

    /* WEAPON DETAIL starts HIGH at g_weaponModels 0 and steps to ORIGINAL (1) and LOW (2). Game Options shows the same. */
    static const char *const weapon_labels[] = {"HIGH", "ORIGINAL", "LOW"};
    static const char *const weapon_values[] = {"0", "1", "2"};
    int models_id = 0;
    const OptRow *detail = row_named(20002, "WEAPON DETAIL:", &id);
    const OptRow *models = row_named(20005, "WEAPON MODELS:", &models_id);
    Test_Check(detail && models && !strcmp(detail->cvar, "g_weaponModels") && !strcmp(models->cvar, "g_weaponModels"),
               "both weapon rows turn g_weaponModels");
    for (int i = 0; i < 3; ++i) {
        Test_Check(i == 0 || G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK,
                   "weapon detail steps");
        Test_Check(!strcmp(motech_cvar_find(cvars, "g_weaponModels")->string, weapon_values[i]),
                   "weapon detail counts 0, 1, 2");
        Test_Check(Options_RowValue(detail, text, sizeof text) == MOTECH_OK && !strcmp(text, weapon_labels[i]),
                   "weapon detail reads HIGH, ORIGINAL, LOW");
        Test_Check(Options_RowValue(models, text, sizeof text) == MOTECH_OK && !strcmp(text, weapon_labels[i]),
                   "weapon models reads HIGH, ORIGINAL, LOW");
    }

    /* r_smp is the one Experimental toggle under Enhanced Options on Graphics and defaults to 0. */
    const OptRow *smp = row_named(20002, "THREADED PRESENT (EXPERIMENTAL)", &id);
    Test_Check(smp && smp->experimental && smp->kind == OPT_ROW_TOGGLE && !strcmp(smp->cvar, "r_smp"),
               "r_smp is an Experimental toggle");
    Test_Check(id > 1 && video->rows[id - 2].kind == OPT_ROW_LABEL &&
                   !strcmp(Options_RowCaption(&video->rows[id - 2]), "ENHANCED OPTIONS"),
               "r_smp sits under the Enhanced Options label");
    Test_Check(!strcmp(motech_cvar_find(cvars, "r_smp")->string, "0"), "r_smp defaults to 0");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, "r_smp")->string, "1"),
               "r_smp turns on");
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r)
            if (Options_PageAt(p)->rows[r].cvar && !strcmp(Options_PageAt(p)->rows[r].cvar, "r_smp"))
                Test_Check(Options_PageAt(p)->owner == 20002, "r_smp lives on Video Options Graphics only");

    /* Game Options has a match, a general and a console hardware tab. */
    const OptPage *game = Options_PageFind(20005);
    Test_Check(game->tab_count == 3 && !strcmp(game->tabs[0], "MATCH") &&
                   !strcmp(game->tabs[1], "GENERAL") && !strcmp(game->tabs[2], "N64"),
               "game options uses the three v1.0.40 tabs");

    /* Sound Options links to Audio Output (20034). */
    row_named(20028, "AUDIO OUTPUT >", &id);
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0}) == MOTECH_OK && s_opened == 20034,
               "sound opens audio output");
    const OptRow *spatial = row_named(20034, "SPATIAL AUDIO:", &id);
    Test_Check(spatial && G_MenuOptionsAction(20034, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, SYS_CVAR_AUDIO_SPATIAL)->string, "hrtf"),
               "spatial audio moves to hrtf");
    const OptRow *blood = row_named(4, "BLOOD COLOR:", &id);
    Test_Check(Options_RowValue(blood, text, sizeof text) == MOTECH_OK && !strcmp(text, "UNSET"),
               "an unmade choice reads unset");

    /* Cheats go through the hooks, links open their screen, back closes through a save. */
    row_named(28, "UNLIMITED AMMO:", &id);
    Test_Check(G_MenuOptionsAction(28, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0}) == MOTECH_OK && s_cheats[1] == 1,
               "a cheat turns on");
    row_named(20001, "VIDEO OPTIONS", &id);
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0}) == MOTECH_OK && s_opened == 20002,
               "video opens");
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){MWUI_ACT_ACTIVATE, 99, 0, 0}) == MOTECH_ERR_INVALID,
               "a row that does not exist is refused");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){MWUI_ACT_ACTIVATE, 1, 0, 0}) == MOTECH_ERR_NOT_FOUND,
               "another owner is not an options screen");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){MWUI_ACT_BACK, 0, 0, 0}) == MOTECH_ERR_NOT_FOUND && s_closed == 0,
               "back on another owner closes nothing");

    /* Volume rows play the tick cue and move the music through the audio events. */
    row_named(20028, "MUSIC:", &id);
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.5") == MOTECH_OK, "music volume sets");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK && s_cues == 1 && s_tracks == 1,
               "music turns, ticks and plays the menu track");
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.1") == MOTECH_OK, "music volume lowers");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, -1, 0}) == MOTECH_OK && s_fades == 1,
               "music at zero fades out");

    /* The same page opens over a paused match: the level is stored and ticks, and the menu track never starts there. */
    s_paused = true;
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK && s_tracks == 1 &&
                   s_fades == 1 && s_cues == 3 && strcmp(motech_cvar_find(cvars, MOTECH_CVAR_S_MUSICVOLUME)->string, "0"),
               "music over a paused match changes its level and starts no menu track");
    s_paused = false;
    const OptRow *blood_row = row_named(20005, "BLOOD COLOR:", &id);
    Test_Check(blood_row && G_MenuOptionsAction(20005, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0}) == MOTECH_OK &&
                   s_mirrored == blood_row,
               "a turned row reaches the setting of the running match");

    /* An unregistered cvar fails fast. */
    const OptRow ghost = {.kind = OPT_ROW_TOGGLE, .caption = {.text = "GHOST"}, .cvar = "no_such_cvar", .labels = k_onoff};
    Test_Check(Options_RowAdjust(&ghost, 1) == MOTECH_ERR_NOT_FOUND, "a missing cvar is named, never defaulted");
    motech_cvar_registry_destroy(cvars);
    return 0;
}
