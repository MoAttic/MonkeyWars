/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The camera count changed inside one running match: every count from 1 to 16 and back, on the real camera pool and the
 * real viewport solver. The bots gain and lose cameras, the panels tile the screen, and a person keeps their own. */
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "CAMERA/CAMERA.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/NET_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/SHOWCASE.H"
#include "SYSTEM/LIST.H"
#include "motech/console.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

/* The projection and the cinema state need a loaded level, which the layout itself does not. */
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) { (void)camera; }
s32 Cinema_IsSequenceInWindow(void) { return 0; }
s32 Cinema_IsSequenceActive(void) { return 0; }
s32 Cinema_GetPlaybackPauseState(void) { return 0; }

enum { MATCH = 13, MENU = 11, FIGHTERS = 16, WIDTH = 1920, HEIGHT = 1080 };

static SharedPlayer s_players[FIGHTERS];
static GameplayCamera s_cameras[COM_SEAT_MAX];
static CCameraText s_message;
static char s_last[160];

static void keep_line(void *user, const char *text) {
    (void)user;
    Test_Check(snprintf(s_last, sizeof s_last, "%s", text) < (int)sizeof s_last, "the line fits");
}

/** Puts FIGHTERS players in play, the first `people` of them persons with a camera and the others bots without one. */
static void play_match(int people) {
    struct ScreenMessageOwner *owner = g_gameSession.players;
    g_gameSession.mode = MENU;
    G_ShowcaseFrame();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(s_players, 0, sizeof s_players);
    memset(s_cameras, 0, sizeof s_cameras);
    memset(&g_world, 0, sizeof g_world);
    List_InitializeIntrusive(&owner->active, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->available, 0, sizeof(void *));
    List_InitializeIntrusive(&owner->activeMessages, 0, sizeof(void *));
    List_AppendIntrusive(&owner->activeMessages, &s_message);
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        s_cameras[i].index = i;
        List_AppendIntrusive(&owner->available, &s_cameras[i]);
    }
    for (int i = 0; i < FIGHTERS; i++) {
        const int slot = Runner_JoinSlot(i);
        g_gameSettings.playerSettings[slot].enabled = 1;
        g_gameSettings.playerSettings[slot].locked = i >= people;
        s_players[i].record = &g_gameSettings.playerSettings[slot];
        s_players[i].computerControlled = i >= people;
        s_players[i].next = i + 1 < FIGHTERS ? &s_players[i + 1] : nullptr;
    }
    g_gameSession.menu->m_ActiveList.head = s_players;
    for (int i = 0; i < people; i++) {
        s_players[i].view = Pools_RecycleModel(owner);
    }
    g_gameSession.mode = MATCH;
    G_ShowcaseFrame();
}

/** Asks for a count and lets the next tick take it. */
static void set_count(int count) {
    char error[96] = "";
    Test_Check(G_ShowcaseViewports(count, error, sizeof error) && !error[0], "a count in range is taken");
    G_ShowcaseViewportsFollow();
}

static void expect_refused(int count, const char *reason) {
    char error[96] = "";
    const int before = g_gameSession.players->active.count;
    Test_Check(!G_ShowcaseViewports(count, error, sizeof error), "the count is refused");
    Test_Check(strstr(error, reason) != nullptr, reason);
    G_ShowcaseViewportsFollow();
    Test_Check(g_gameSession.players->active.count == before, "a refused count changes no camera");
}

/** Every view has a panel of its own on the screen, and no two panels overlap. */
static void check_panels(int count) {
    const GameplayCamera *views[FIGHTERS];
    int found = 0;
    Camera_UpdateViewportLayoutAndBounds(g_gameSession.players);
    for (const GameplayCamera *view = g_gameSession.players->active.head; view != nullptr; view = view->next) {
        Test_Check(found < count, "the camera list ends at the count");
        views[found++] = view;
    }
    Test_Check(found == count, "the camera list holds the count");
    for (int i = 0; i < count; i++) {
        const GameplayCamera *a = views[i];
        Test_Check(a->viewWidth > 0 && a->viewHeight > 0 && a->viewLeft >= 0 && a->viewTop >= 0 &&
                       a->viewLeft + a->viewWidth <= WIDTH + 0.5f && a->viewTop + a->viewHeight <= HEIGHT + 0.5f,
                   "a panel lies on the screen");
        for (int j = i + 1; j < count; j++) {
            const GameplayCamera *b = views[j];
            Test_Check(a->viewLeft + a->viewWidth <= b->viewLeft + 0.5f || b->viewLeft + b->viewWidth <= a->viewLeft + 0.5f ||
                           a->viewTop + a->viewHeight <= b->viewTop + 0.5f || b->viewTop + b->viewHeight <= a->viewTop + 0.5f,
                       "two panels do not overlap");
        }
    }
}

/** The marks, the pool and the panels agree on a count, and the people keep their cameras. */
static void check_count(int count, int people, void *const *own) {
    int cameras = 0;
    for (int i = 0; i < FIGHTERS; i++) {
        cameras += s_players[i].view != nullptr;
        if (i < people) {
            Test_Check(s_players[i].view == own[i], "a person keeps the same camera");
        } else {
            Test_Check((s_players[i].view != nullptr) == (s_players[i].record->watched != 0),
                       "a watched mark goes with a camera, which picks the weapon view model");
        }
    }
    Test_Check(cameras == count, "one player for each camera");
    Test_Check(g_gameSession.players->active.count == count &&
                   g_gameSession.players->available.count == COM_SEAT_MAX - count,
               "no camera is lost");
    Test_Check(use_hd_weapon_models(g_gameSession.players->active.count) == (count == 1),
               "the weapon view model detail follows the count");
    check_panels(count);
}

/** Moves to a count and checks that the panes already shown stay with their cameras and the change is one cut. */
static void move_to(int count, int people, void *const *own) {
    const int before = g_gameSession.players->active.count;
    const void *kept[FIGHTERS];
    int n = 0;
    for (const GameplayCamera *view = g_gameSession.players->active.head; view != nullptr; view = view->next) {
        kept[n++] = view;
    }
    const uint32_t cut = G_ShowcaseViewCut();
    set_count(count);
    const GameplayCamera *view = g_gameSession.players->active.head;
    for (int i = 0; i < (before < count ? before : count); i++, view = view->next) {
        Test_Check(view == kept[i], "a pane that stays keeps its camera");
    }
    Test_Check(G_ShowcaseViewCut() - cut == (before != count), "a change is a cut");
    check_count(count, people, own);
}

static void every_count(int people) {
    const int low = people > 1 ? people : 1;
    void *own[FIGHTERS] = {0};
    play_match(people);
    for (int i = 0; i < people; i++) {
        own[i] = s_players[i].view;
    }
    for (int count = low; count <= FIGHTERS; count++) {
        move_to(count, people, own);
    }
    for (int count = FIGHTERS; count >= low; count--) {
        move_to(count, people, own);
    }
    static const int jumps[] = {16, 2, 12, 12, 5, 16, 3};
    for (size_t i = 0; i < sizeof jumps / sizeof *jumps; i++) {
        move_to(jumps[i], people, own);
    }
    move_to(low, people, own);
}

/** A dropped camera gives its screen line back. */
static void dropped_camera_frees_its_lines(void) {
    play_match(0);
    set_count(2);
    const GameplayCamera *first = g_gameSession.players->active.head;
    Test_Check(Gsky_PostScaledScreenMessage(g_gameSession.players, first->next, (u8 *)"PICKUP", 1.0f) == &s_message &&
                   g_gameSession.players->activeMessages.count == 0,
               "the second view holds the one line");
    set_count(1);
    Test_Check(g_gameSession.players->activeMessages.count == 1, "and gives it back when it goes");
}

static void refusals(void) {
    static const NetSeam seam = {.shadow = false};
    play_match(2);
    expect_refused(0, "takes 2 to 16");
    expect_refused(1, "takes 2 to 16");
    expect_refused(17, "takes 2 to 16");
    play_match(0);
    expect_refused(0, "takes 1 to 16");
    g_netSeam = &seam;
    expect_refused(4, "a network match keeps its views");
    g_netSeam = nullptr;
    char error[96] = "";
    s_last[0] = '\0';
    Test_Check(G_ShowcaseViewports(4, error, sizeof error), "a count is taken");
    g_gameSession.mode = MENU;
    G_ShowcaseFrame();
    Test_Check(!strcmp(s_last, "viewports: no match is in play"), "the match ended before the next tick");
    expect_refused(4, "no match is in play");
    g_gameSession.mode = MATCH;
    G_ShowcaseFrame();
    G_ShowcaseViewportsFollow();
    Test_Check(g_gameSession.players->active.count == 0, "and the count does not reach the next match");
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    /* The original weapon models: high detail with one view alone, so the detail shows the count. */
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "g_weaponModels", "1") == MOTECH_OK, "the model option");
    motech_console_set_output(motech_engine_console(engine), keep_line, nullptr);
    g_hudReferenceViewportWidth = WIDTH;
    g_hudReferenceViewportHeight = HEIGHT;
    every_count(0);
    every_count(1);
    every_count(2);
    dropped_camera_frees_its_lines();
    refusals();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
