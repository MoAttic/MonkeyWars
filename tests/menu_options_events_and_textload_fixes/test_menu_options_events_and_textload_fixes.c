/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge inputs of the options actions, the match start notice, the radial damage senders, the
 * texture loaders, the preview data and the weapon wheel constants. The real units run and their
 * callees are recorded. */
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/BOX_CONTACT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RESIDENTSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/TARGET.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "ui/menu_cues.h"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/title_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "weapon_select.h"

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

extern int G_MenuOptionsSetLevel(int owner, int id, float level);
extern void Menu_SetQuickmatchOptionsTransition(int active);
extern int Menu_IsQuickmatchMatch(void);
extern int Menu_ResolveMatchExitScreen(int screen);
extern int G_PauseNoticeKind(void);
extern bool G_PauseStartBlack(void);
extern void G_PauseStartTick(double seconds);
extern int G_PauseStartAction(const MwuiAction *action);

extern void Events_ApplyFlag100RadialDamage(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_ApplyFlag100RadialKnockback(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_ApplyFlag200RadialDamage(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_ApplyFlag200RadialKnockback(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_ApplyFlag400RadialDamage(void *, void *, s32, CVector3, ContactEffectStyle);

extern void Textload_LocateTextureResource(s32 *resourcePair, s32 sectionIndex);
extern void Textload_ReadTextureAnimationInfo(void *textureResource, Shared_AnimInfo *animInfo);
extern void TextLoad_ResetTextureCache(void);
extern void Textload_SetTextureEffect(unsigned int value);
extern void Textload_SetResourceLocation(int *value, int first, int second);

extern const float k_eventsFloatConstantWordsBlock1[3], k_eventsFloatConstantWordsBlock4[2];
extern const float k_AchieveEncodedWordsBlock1[1];
extern const unsigned char k_AchieveEncodedBytes[3];

/* The options actions: one page of a link, a range, a back row and a label. */

enum { PAGE = 700, LINK_TARGET = 701, ROWS = 4 };

static const OptRow s_rows[ROWS] = {
    {.kind = OPT_ROW_LINK, .target = LINK_TARGET},
    {.kind = OPT_ROW_RANGE},
    {.kind = OPT_ROW_BACK},
    {.kind = OPT_ROW_LABEL},
};
static const char *const s_tabs[] = {"A", "B", "C"};
static OptPage s_page = {.owner = PAGE, .rows = s_rows, .count = ROWS};
static const OptPage s_root = {.owner = PAUSE_PAGE_OPTIONS, .rows = s_rows, .count = ROWS};
static bool s_paused;

static struct {
    int adjusted, levelled, tab, tab_sets, opened, closed, saved, refreshed;
    const OptRow *row;
} seen;

const OptPage *Options_PageFind(int owner) {
    if (owner == PAUSE_PAGE_OPTIONS)
        return &s_root;
    return owner == PAGE ? &s_page : nullptr;
}
const OptRow *Options_RowFind(const char *cvar) {
    (void)cvar;
    return nullptr;
}
int Options_RowAdjust(const OptRow *row, int delta) {
    (void)delta;
    seen.row = row;
    ++seen.adjusted;
    return MOTECH_OK;
}
int Options_RowSetLevel(const OptRow *row, float level) {
    (void)level;
    seen.row = row;
    ++seen.levelled;
    return MOTECH_OK;
}
float Options_RowLevel(const OptRow *row) {
    (void)row;
    return 0.0f;
}
int Options_TabSet(const OptPage *page, int index) {
    Test_Check(index >= 0 && index < page->tab_count, "the tab index is inside the page");
    seen.tab = index;
    ++seen.tab_sets;
    return MOTECH_OK;
}
int Options_TabAdjust(const OptPage *page, int delta) {
    (void)page;
    seen.tab += delta;
    return MOTECH_OK;
}
void Options_TabReset(const OptPage *page) {
    (void)page;
}
int Options_Save(void) {
    ++seen.saved;
    return MOTECH_OK;
}
int G_OptionRowMirror(const OptRow *row) {
    (void)row;
    return MOTECH_OK;
}
bool G_MatchPaused(void) {
    return s_paused;
}
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)track, (void)gain, (void)loop;
    return MOTECH_OK;
}
int S_MusicFade(float gain, uint32_t milliseconds) {
    (void)gain, (void)milliseconds;
    return MOTECH_OK;
}

/* The match start notice. */

enum { WIPE_STEPS = 13 };

static struct {
    int active, step, started, released, cue_status, veil, whooshes;
} wipe;

struct Shared_Game g_gameSettings;
GameSession g_gameSession;
static MatchState s_match;

MatchState *Match_StateGet(void) {
    return &s_match;
}
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source, (void)voice;
    if (cue != menu_cue(MENU_ACT_WHOOSH))
        return MOTECH_OK;
    ++wipe.whooshes;
    return wipe.cue_status;
}
void MatchWipe_Start(MenuSweep sweep) {
    (void)sweep;
    wipe.active = 1;
    wipe.step = 0;
}
int MatchWipe_Active(void) {
    return wipe.active;
}
int MatchWipe_Step(double seconds) {
    (void)seconds;
    if (++wipe.step < WIPE_STEPS)
        return 0;
    wipe.active = 0;
    return 1;
}
int UI_ScreenOpen(int owner) {
    seen.opened = owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    seen.closed = owner;
    return MOTECH_OK;
}
int UI_ScreenRefresh(int owner) {
    (void)owner;
    ++seen.refreshed;
    return MOTECH_OK;
}
int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)owner, (void)how;
    return MOTECH_OK;
}
void UI_FadeBuilt(uint8_t alpha) {
    wipe.veil = alpha;
}
void CL_QuickMatch_ClearIntroOverlay(void) {}
void Menu_CloseArenaView(void) {}
void Setup_Release(void) {
    ++wipe.released;
}
void Stage_StartConfiguredMatch(void) {
    ++wipe.started;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}

/* The radial damage senders. */

static struct {
    int calls;
    void *source, *target;
    s32 kind, one, knockback, flag;
    CVector3 position;
    unsigned char params[sizeof(Shared_DamageParameters)];
} sent;

void Events_ApplyDamageEvent(void *source, void *target, s32 kind, CVector3 position,
                             Shared_DamageParameters params, s32 one, s32 knockback, s32 flag) {
    sent.source = source;
    sent.target = target;
    sent.kind = kind;
    sent.position = position;
    memcpy(sent.params, &params, sizeof params);
    sent.one = one;
    sent.knockback = knockback;
    sent.flag = flag;
    ++sent.calls;
}

/* The texture loaders. */

Shared_World g_world;
int g_textureCacheResource;
unsigned int g_texturePaletteOverrideEnabled;
static s32 s_sections[3];
static s32 s_located;

void *GetPackSection(void *table, s32 index) {
    (void)table;
    Test_Check(index >= 0 && index < 3, "an animation pack has three sections");
    return &s_sections[index];
}
void Scene_LocateTextureResource(void *world, s32 sectionIndex, s32 *address, s32 *size) {
    Test_Check(world == &g_world, "textures are located in the one world");
    s_located = sectionIndex;
    *address = 11;
    *size = 22;
}

/** A page of this test stands open at once. */
bool UI_SceneChanging(int layer) {
    (void)layer;
    return false;
}

void UI_SceneClear(int layer) {
    (void)layer;
}

static int act(int owner, MwuiActionKind kind, int id, int delta) {
    const MwuiAction action = {.kind = kind, .id = id, .delta = delta};
    return G_MenuOptionsAction(owner, &action);
}

static void check_options(void) {
    Test_Check(G_MenuOptionsAction(PAGE, nullptr) == MOTECH_ERR_INVALID, "no action is refused");
    Test_Check(G_MenuOptionsAction(PAGE + 9, nullptr) == MOTECH_ERR_NOT_FOUND,
               "an unknown page is refused");
    Test_Check(G_MenuOptionsSetLevel(PAGE + 9, 1, 0.5f) == MOTECH_ERR_NOT_FOUND,
               "an unknown page takes no level");
    static const int bad[] = {INT_MIN, -1, 0, ROWS + 1, OPT_TAB_ID, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Test_Check(act(PAGE, MWUI_ACT_ACTIVATE, bad[i], 0) == MOTECH_ERR_INVALID,
                   "a row outside the page is refused");
        Test_Check(G_MenuOptionsSetLevel(PAGE, bad[i], 0.5f) == MOTECH_ERR_INVALID,
                   "a level outside the page is refused");
    }
    Test_Check(act(PAGE, (MwuiActionKind)99, 1, 0) == MOTECH_ERR_INVALID,
               "an unknown action is refused");
    Test_Check(seen.adjusted == 0 && seen.levelled == 0 && seen.saved == 0,
               "a refused action touches no row");

    Test_Check(act(PAGE, MWUI_ACT_ADJUST, ROWS, 1) == MOTECH_OK && seen.adjusted == 0,
               "a label does not turn");
    Test_Check(act(PAGE, MWUI_ACT_ADJUST, 2, 1) == MOTECH_OK && seen.row == &s_rows[1],
               "the second id is the second row");
    Test_Check(G_MenuOptionsSetLevel(PAGE, ROWS, 1.0f) == MOTECH_OK &&
                   seen.row == &s_rows[ROWS - 1],
               "the last id is the last row");
    Test_Check(act(PAGE, MWUI_ACT_ACTIVATE, 1, 0) == MOTECH_OK && seen.opened == LINK_TARGET,
               "a link opens its target");
    Test_Check(act(PAGE, MWUI_ACT_ACTIVATE, 3, 0) == MOTECH_OK && seen.saved == 1 &&
                   seen.closed == PAGE,
               "save closes");

    s_page.tabs = s_tabs;
    s_page.tab_count = 3;
    static const float outside[] = {NAN, INFINITY, -INFINITY, -0.001f, 1.001f};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i)
        Test_Check(G_MenuOptionsSetLevel(PAGE, OPT_TAB_ID, outside[i]) == MOTECH_ERR_INVALID,
                   "a tab level outside 0 to 1");
    Test_Check(seen.tab_sets == 0, "a refused level sets no tab");
    Test_Check(G_MenuOptionsSetLevel(PAGE, OPT_TAB_ID, 0.0f) == MOTECH_OK && seen.tab == 0,
               "level 0 is the first tab");
    Test_Check(G_MenuOptionsSetLevel(PAGE, OPT_TAB_ID, 1.0f) == MOTECH_OK && seen.tab == 2,
               "level 1 is the last tab");
}

/** Leaving a page, by Back or by its back row: only the Options page over a paused match sweeps. */
static void check_return_cue(void) {
    static const struct {
        int owner;
        bool paused, sweeps;
    } leaves[] = {{PAUSE_PAGE_OPTIONS, true, true},
                  {PAUSE_PAGE_OPTIONS, false, false},
                  {PAGE, true, false},
                  {PAGE, false, false}};
    static const MwuiAction presses[] = {{.kind = MWUI_ACT_BACK}, {.kind = MWUI_ACT_ACTIVATE, .id = 3}};
    for (size_t i = 0; i < sizeof leaves / sizeof leaves[0]; ++i) {
        for (size_t j = 0; j < sizeof presses / sizeof presses[0]; ++j) {
            s_paused = leaves[i].paused;
            wipe.whooshes = 0;
            seen.saved = seen.closed = 0;
            Test_Check(G_MenuOptionsAction(leaves[i].owner, &presses[j]) == MOTECH_OK && seen.saved == 1,
                       "leaving a page saves");
            if (!leaves[i].sweeps) {
                Test_Check(wipe.whooshes == 0 && !wipe.active && seen.closed == leaves[i].owner,
                           "the page closes at once in silence");
                continue;
            }
            Test_Check(wipe.whooshes == 1 && wipe.active && seen.closed == 0, "the whoosh sounds over the standing page");
            for (int step = 1; step < WIPE_STEPS; ++step)
                G_PauseStartTick(SWEEP_FRAME);
            Test_Check(seen.closed == 0, "the page stands until the screen is black");
            G_PauseStartTick(SWEEP_FRAME);
            Test_Check(seen.closed == leaves[i].owner && !G_PauseStartBlack(), "the page closes behind the black");
            G_PauseStartTick(SWEEP_FRAME);
            Test_Check(seen.closed == TITLE_OWNER_MATCH_WIPE && wipe.whooshes == 1, "then the black lifts");
        }
    }
    s_paused = true;
    wipe.cue_status = MOTECH_ERR_INVALID;
    seen.closed = 0;
    Test_Check(G_MenuOptionsAction(PAUSE_PAGE_OPTIONS, &presses[0]) == MOTECH_ERR_INVALID && !wipe.active && seen.closed == 0,
               "a refused cue leaves the page open");
    wipe.cue_status = MOTECH_OK;
    s_paused = false;
}

/* The wipe counts built frames and the unit takes no frame time, so no tick rate changes what it
 * does. */
static void check_notice(void) {
    Test_Check(Menu_ResolveMatchExitScreen(INT_MIN) == INT_MIN, "any other exit screen is kept");
    g_gameSettings.controllerMode = 0;
    s_match.selection = 0;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_GAUNTLET,
               "the first selection alone is the gauntlet");
    s_match.selection = INT_MAX;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_ARENA, "any other selection is an arena");
    g_gameSettings.controllerMode = 1;
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_TRIAL, "a one player match is a trial, which has its own notice");
    g_gameSettings.controllerMode = 0;

    Menu_SetQuickmatchOptionsTransition(INT_MIN);
    Test_Check(G_PauseNoticeKind() == PAUSE_NOTICE_BOX, "any nonzero mark is Quickmatch");
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    wipe.cue_status = MOTECH_ERR_INVALID;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_ERR_INVALID && !wipe.active,
               "a refused cue starts nothing");
    wipe.cue_status = MOTECH_ERR_CONTRACT;
    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && wipe.active, "a silent run still wipes");
    seen.closed = 0;
    const MwuiAction back = {.kind = MWUI_ACT_BACK};
    Test_Check(G_PauseStartAction(&back) == MOTECH_OK && seen.closed == 0,
               "the wipe ignores every action");

    g_gameSession.mode = 0;
    for (int i = 1; i < WIPE_STEPS; ++i)
        G_PauseStartTick(SWEEP_FRAME);
    Test_Check(wipe.started == 0 && !G_PauseStartBlack(), "no match before the last frame");
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(wipe.started == 1 && wipe.released == 0 && wipe.veil == 255 && G_PauseStartBlack(),
               "the match starts black");
    G_PauseStartTick(SWEEP_FRAME);
    Test_Check(wipe.started == 1, "the match starts once");
    g_gameSession.mode = 1;
    G_PauseStartTick(SWEEP_FRAME);
    g_gameSession.mode = 0;
    Test_Check(!G_PauseStartBlack(), "the black ends with the mode and stays ended");
    Test_Check(Menu_IsQuickmatchMatch(), "Quickmatch is remembered");
    Test_Check(Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP) == PAUSE_EXIT_MAIN_MENU,
               "it exits to the menu");
    Test_Check(Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP) ==
                   PAUSE_EXIT_MULTIPLAYER_SETUP,
               "once");
}

static void check_damage(void) {
    static void (*const senders[])(void *, void *, s32, CVector3, ContactEffectStyle) = {
        Events_ApplyFlag100RadialDamage, Events_ApplyFlag100RadialKnockback,
        Events_ApplyFlag200RadialDamage, Events_ApplyFlag200RadialKnockback,
        Events_ApplyFlag400RadialDamage};
    static const int flags[] = {0x100, 0x100, 0x200, 0x200, 0x400};
    static const int knockback[] = {0, 1, 0, 1, 0};
    static const float components[3] = {NAN, INFINITY, -INFINITY};
    CVector3 position;
    ContactEffectStyle style;
    _Static_assert(sizeof position == sizeof components, "a position is three floats");
    memcpy(&position, components, sizeof position);
    memset(&style, 0xff, sizeof style);
    for (int i = 0; i < (int)(sizeof flags / sizeof flags[0]); ++i) {
        sent.calls = 0;
        senders[i](nullptr, nullptr, INT_MIN, position, style);
        Test_Check(sent.calls == 1 && !sent.source && !sent.target && sent.kind == INT_MIN,
                   "the arguments pass through");
        unsigned char bits[sizeof position], wanted[sizeof position];
        memcpy(bits, &sent.position, sizeof bits);
        memcpy(wanted, &position, sizeof wanted);
        Test_Check(!memcmp(bits, wanted, sizeof bits), "the position passes bit for bit");
        Test_Check(!memcmp(sent.params, &style, sizeof style), "the payload passes bit for bit");
        Test_Check(sent.one == 1 && sent.knockback == knockback[i] && sent.flag == flags[i],
                   "each sender has its flags");
    }
}

static void check_textures(void) {
    s32 header = 1;
    void *pack = &header;
    Shared_AnimInfo info;
    s_sections[1] = 0;
    s_sections[2] = INT_MIN;
    Textload_ReadTextureAnimationInfo((void *)&pack, &info);
    Test_Check(info.frame == &s_sections[0] && info.count == 0 && info.variationCount == INT_MIN,
               "counts read as stored");
    header = 0;
    Textload_ReadTextureAnimationInfo((void *)&pack, &info);
    Test_Check(!info.frame && info.count == 0 && info.variationCount == 0,
               "an empty pack clears the last one read");

    s32 pair[2] = {0, 0};
    Textload_LocateTextureResource(pair, 7);
    Test_Check(s_located == 7 && pair[0] == 11 && pair[1] == 22, "the pair takes address and size");
    Textload_SetResourceLocation(pair, INT_MIN, INT_MAX);
    Test_Check(pair[0] == INT_MIN && pair[1] == INT_MAX, "the pair takes both words");

    g_textureCacheResource = INT_MAX;
    Textload_SetTextureEffect(UINT_MAX);
    TextLoad_ResetTextureCache();
    Test_Check(g_textureCacheResource == 0 && g_texturePaletteOverrideEnabled == UINT_MAX,
               "a reset clears the cache alone");
}

static void check_tables(void) {
    Test_Check(!memcmp(k_AchieveEncodedBytes, "%d", sizeof "%d"),
               "the preview number format is terminated");
    Test_Check(k_AchieveEncodedWordsBlock1[0] == 1.0f / 15.0f, "the preview step");
    Test_Check(k_eventsFloatConstantWordsBlock1[0] == 12.0f &&
                   k_eventsFloatConstantWordsBlock4[1] == 1.0f / 255.0f,
               "the event constants");
    static_assert(WEAPON_NUMBER_KEYS <= WEAPON_TYPES, "every number key can name a weapon");
    static_assert(WHEEL_MOUSE_DEAD > 0.0f && WHEEL_MOUSE_DEAD < WHEEL_MOUSE_RADIUS,
                  "a mouse pick is reachable");
    static_assert(WHEEL_STICK_DEAD > 0.0f && WHEEL_STICK_DEAD < 1.0f, "a stick pick is reachable");
}

int main(void) {
    check_options();
    check_return_cue();
    check_notice();
    check_damage();
    check_textures();
    check_tables();
    return EXIT_SUCCESS;
}
