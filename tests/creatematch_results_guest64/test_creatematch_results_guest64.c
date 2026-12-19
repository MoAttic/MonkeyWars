/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression tests for 64 bit Create Match immediate end (Player_CheckScoreLimit) and owner 17 results
   confirmation / CONTINUE transition (Frontend_HandleResultsConfirmation, Frontend_ActivateResultsAction,
   Frontend_UpdateMatchResultsTransition). */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "PORT/NATIVE_OPTIONS.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern s32 Player_CheckScoreLimit(Round *round);
extern s32 Frontend_HandleResultsConfirmation(void *context);
extern s32 Frontend_ActivateResultsAction(void);
extern void Frontend_ContinueCupOrOpenResults(void);
extern s32 Frontend_UpdateMatchResultsTransition(void *window, void *unused1, s32 event);
extern void Frontend_InitMenuImage(s32 *record, s32 first, s32 second, s32 third, s32 fourth);
extern s32 Frontend_GetMenuImageState(s32 *record);
extern s32 Frontend_DestroyMatchResults(void);

#define GUEST_BASE 0x80100000u

static struct {
    Round round;
    ActorNode player;
    struct SubActor subActor;
    MatchScoreScreen scoreScreen;
} g_arena __attribute__((aligned(16)));

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    if (word >= GUEST_BASE && word - GUEST_BASE < sizeof g_arena) {
        return (char *)&g_arena + (word - GUEST_BASE);
    }
    return 0;
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&g_arena &&
        (const char *)host < (const char *)&g_arena + sizeof g_arena) {
        return GUEST_BASE + (unsigned int)((const char *)host - (const char *)&g_arena);
    }
    return 0;
}

/* Single backing Shared_MenuData so relative pointer math between g_simpleObjectPauseState,
   g_frontendScreenStatus and g_gameSettings stays inside one ASan-tracked object. */
Shared_MenuData g_menuArena __attribute__((aligned(16)));
__asm__(
    ".globl g_playerViewRenderContext\n.set g_playerViewRenderContext, g_menuArena\n"
    ".globl g_frontendScreenStatus\n.set g_frontendScreenStatus, g_menuArena + 0x48\n"
    ".globl g_gameSettings\n.set g_gameSettings, g_menuArena + 0x1288\n"
    ".globl g_simpleObjectPauseState\n.set g_simpleObjectPauseState, g_menuArena + 0x1854\n"
);

N64cGuestPtr g_matchResultBadgeScreen;
s32 g_selectionMessageStage;
s32 g_selectionMessageReply[2];
s32 g_resultReplayPending;
s32 g_resultExitPending;
Shared_World g_world;

static void *last_find_root;
static s32 last_find_id;
static s32 focused_id = -1;
static s32 controller_activated;
static s32 switched_screen = -1;
static s32 draw_image_calls;
static s32 flag08_calls;
static s32 flat_sound_calls;
static int confirm_widget_sentinel;

/* Stubs for Player_CheckScoreLimit */
s32 Cinema_IsSequenceActive(void) { return 0; }
s32 Cinema_IsSequenceInWindow(void) { return 0; }
int NativeOptions_FragTagBug(void) { return 0; }
int NativeHarness_TakeRoundEnd(int kind) { (void)kind; return 0; }

/* Stubs for owner 17 results screen */
void *Node_FindWidgetByResourceId(void *root, s32 id) {
    last_find_root = root;
    last_find_id = id;
    if (root != 0 && id == 568) {
        return &confirm_widget_sentinel;
    }
    return 0;
}

s32 Widget_ListHasFlag100(void *node) {
    /* SAVE (568) is disabled when no profile slot is active. */
    return node == &confirm_widget_sentinel ? 1 : 0;
}

void Menu_SetFocusedElement(s32 id) { focused_id = id; }
s16 Menu_GetFocusedElementId(void) { return (s16)focused_id; }
void Tsmos_ActivateControllerState(void) { controller_activated++; }
void MarkMenuEventHandled(void) {}
void Widget_SetWidgetFlag08(void *w, s32 v) { (void)w; (void)v; flag08_calls++; }
void SmXlate_SwitchScreen(s32 screen) { switched_screen = screen; }
/* The Quickmatch origin and its exit case, which the real one keeps in OPTIONTRANSITION.c. */
static int mock_quickmatch_origin;
int Menu_ResolveMatchExitScreen(int screen) {
    if (screen == 20 && mock_quickmatch_origin) {
        mock_quickmatch_origin = 0;
        return 3;
    }
    return screen;
}
int Menu_IsQuickmatchMatch(void) { return mock_quickmatch_origin; }
static int next_quickmatches;
void Frontend_StartNextQuickmatch(void) { ++next_quickmatches; }
/* The NEXT GAME countdown, which the real one keeps in quick_match.c: the step it reports, and what the screen took. */
static int mock_countdown_step, mock_countdown_seconds, countdown_stops, countdown_releases;
static char shown_label[24];
int NativeQuickMatch_NextGameStep(char *label, int capacity) {
    if (mock_countdown_step != NATIVE_QUICK_COUNTDOWN_IDLE) {
        snprintf(label, (size_t)capacity, "NEXT GAME (%d)", mock_countdown_seconds);
    }
    return mock_countdown_step;
}
void NativeQuickMatch_StopNextGameCountdown(void) { ++countdown_stops; }
void NativeOptions_SetQuickmatchResultsLabel(const char *text) { snprintf(shown_label, sizeof shown_label, "%s", text); }
void NativeOptions_ReleaseQuickmatchResults(void) { ++countdown_releases; }
void Cache_FreeMemory(void *block) { (void)block; }
void SoundElement_PlayFlatSound(s32 id) { (void)id; flat_sound_calls++; }
void Frontend_DrawMenuImage(void *img) { (void)img; draw_image_calls++; }
void Frontend_RequestScreenMode(s32 mode) { (void)mode; }
void Pools_ResetActorPools(void *o, s32 v) { (void)o; (void)v; }
void Player_InitializePlayerPool(void *o, s32 a, s32 b) { (void)o; (void)a; (void)b; }
void Scene_LoadLevelResources(void *w, s32 a, s32 b) { (void)w; (void)a; (void)b; }
f32 g_menuModelFillColor[4];
s32 g_menuModelFillEnabled;
f32 g_resultBadgeDrawParameters[2];
f32 g_resultBadgeDefaultAlpha;
void Preview_DrawMenuModelItem(void *p) { (void)p; }
s32 ScenarioSetup_IsCupSelected(void) { return 0; }
s32 ScenarioSetup_StartRandomCupStage(void) { return 0; }
void Stage_StartConfiguredMatch(void) {}
void PAKInterface_SetScreenPhase(s32 p) { (void)p; }
void Random_SetMenuChoiceResult(s32 r) { (void)r; }

static void test_score_limit_guest64(void) {
    memset(&g_arena, 0, sizeof g_arena);
    memset(&g_menuArena, 0, sizeof g_menuArena);

    g_menuArena.game.controllerMode = 0;
    g_menuArena.game.counters.teams = 0;
    g_menuArena.game.counters.mode = 10; /* 10-frag limit */

    g_arena.player.kind = 0; /* human player 0 */
    g_arena.player.scores.gword = n64c_guest_word(&g_arena.subActor);
    g_arena.player.next.gword = 0;
    g_arena.round.players.gword = n64c_guest_word(&g_arena.player);

    /* With 0 frags, score limit must NOT trigger. */
    g_arena.subActor.score = 0;
    assert(Player_CheckScoreLimit(&g_arena.round) == 0);

    /* Below limit must NOT trigger. */
    g_arena.subActor.score = 9;
    assert(Player_CheckScoreLimit(&g_arena.round) == 0);

    /* Reaching the 10-frag limit MUST trigger. */
    g_arena.subActor.score = 10;
    assert(Player_CheckScoreLimit(&g_arena.round) == 1);
}

static void test_results_confirm_and_continue_guest64(void) {
    int i;
    /* A 64-bit host pointer outside the 32-bit guest RDRAM range. */
    void *high_host_window = (void *)(uintptr_t)0x0000555512345678ULL;

    memset(&g_arena, 0, sizeof g_arena);
    memset(&g_menuArena, 0, sizeof g_menuArena);
    g_matchResultBadgeScreen.gword = n64c_guest_word(&g_arena.scoreScreen);
    g_selectionMessageStage = 0;
    g_selectionMessageReply[0] = 0;
    g_selectionMessageReply[1] = 0;
    focused_id = -1;
    controller_activated = 0;
    switched_screen = -1;
    draw_image_calls = 0;

    Frontend_InitMenuImage(g_arena.scoreScreen.transition, 103, 0, 0, 0);
    g_arena.scoreScreen.transition[6] = 2; /* entry transition complete */
    g_arena.scoreScreen.active = 1;
    g_arena.scoreScreen.phase = 0;

    /* Frontend_HandleResultsConfirmation must receive the full 64-bit host pointer and
       focus FALLBACK_MESSAGE (567 = CONTINUE) when CONFIRM_MESSAGE (568 = SAVE) is disabled. */
    Frontend_HandleResultsConfirmation(high_host_window);
    assert(last_find_root == high_host_window);
    assert(last_find_id == 568);
    assert(focused_id == 567);
    assert(controller_activated == 1);

    /* Activating CONTINUE (567) starts the exit menu image transition and clears active. */
    g_menuArena.game.controllerMode = 0;
    Frontend_ActivateResultsAction();
    assert(Frontend_GetMenuImageState(g_arena.scoreScreen.transition) == 1);
    assert(g_arena.scoreScreen.active == 0);

    /* Advancing 13 frames completes the exit transition and switches to screen 20. */
    for (i = 0; i < 13; i++) {
        Frontend_UpdateMatchResultsTransition(high_host_window, 0, 1);
    }
    assert(Frontend_GetMenuImageState(g_arena.scoreScreen.transition) == 2);
    assert(switched_screen == 20);
}

/* Runs the CONTINUE exit of a finished match and returns the screen it opens. */
static s32 continue_after_match(void) {
    int i;
    void *window = (void *)(uintptr_t)0x0000555512345678ULL;

    memset(&g_arena, 0, sizeof g_arena);
    memset(&g_menuArena, 0, sizeof g_menuArena);
    g_matchResultBadgeScreen.gword = n64c_guest_word(&g_arena.scoreScreen);
    g_selectionMessageStage = 0;
    focused_id = 567;
    switched_screen = -1;
    Frontend_InitMenuImage(g_arena.scoreScreen.transition, 103, 0, 0, 0);
    g_arena.scoreScreen.transition[6] = 2;
    g_arena.scoreScreen.active = 1;
    g_menuArena.game.controllerMode = 0;
    Frontend_ActivateResultsAction();
    for (i = 0; i < 13; i++) {
        Frontend_UpdateMatchResultsTransition(window, 0, 1);
    }
    return switched_screen;
}

/* Quickmatch leaves a finished match for the main menu (screen 3) and a normal multiplayer match for the screen select
   (screen 20). Both exits that open the screen select are covered: the CONTINUE transition and the direct action. */
static void test_quickmatch_exit_guest64(void) {
    /* Next Match (the CONTINUE row) starts the next Quickmatch match and leaves no screen switch behind. */
    mock_quickmatch_origin = 1;
    next_quickmatches = 0;
    assert(continue_after_match() != 3 && continue_after_match() != 20);
    assert(next_quickmatches == 2);
    mock_quickmatch_origin = 0;
    assert(continue_after_match() == 20);
    assert(next_quickmatches == 2);

    mock_quickmatch_origin = 1;
    memset(&g_menuArena, 0, sizeof g_menuArena);
    focused_id = 572; /* the results action that opens the screen select, 569 + 3 */
    switched_screen = -1;
    Frontend_ActivateResultsAction();
    assert(switched_screen == 3);
    assert(mock_quickmatch_origin == 0);
    switched_screen = -1;
    Frontend_ActivateResultsAction();
    assert(switched_screen == 20);

    mock_quickmatch_origin = 1;
    switched_screen = -1;
    next_quickmatches = 0;
    Frontend_ContinueCupOrOpenResults();
    assert(switched_screen == -1 && next_quickmatches == 1);
    mock_quickmatch_origin = 0;
    Frontend_ContinueCupOrOpenResults();
    assert(switched_screen == 20 && next_quickmatches == 1);
}

/* The Quickmatch results screen shows the countdown's seconds on the Next row and starts the next match once at 0. Any
   other match shows nothing and starts nothing. */
static void test_quickmatch_next_game_countdown_guest64(void) {
    void *window = (void *)(uintptr_t)0x0000555512345678ULL;

    memset(&g_arena, 0, sizeof g_arena);
    memset(&g_menuArena, 0, sizeof g_menuArena);
    g_matchResultBadgeScreen.gword = n64c_guest_word(&g_arena.scoreScreen);
    mock_quickmatch_origin = 1;
    next_quickmatches = 0;
    shown_label[0] = 0;

    mock_countdown_step = NATIVE_QUICK_COUNTDOWN_RUNNING;
    mock_countdown_seconds = 15;
    Frontend_UpdateMatchResultsTransition(window, 0, 1);
    assert(!strcmp(shown_label, "NEXT GAME (15)") && next_quickmatches == 0);
    mock_countdown_seconds = 1;
    Frontend_UpdateMatchResultsTransition(window, 0, 1);
    assert(!strcmp(shown_label, "NEXT GAME (1)") && next_quickmatches == 0);

    mock_countdown_step = NATIVE_QUICK_COUNTDOWN_LAUNCH;
    mock_countdown_seconds = 0;
    Frontend_UpdateMatchResultsTransition(window, 0, 1);
    assert(!strcmp(shown_label, "NEXT GAME (0)") && next_quickmatches == 1);

    mock_countdown_step = NATIVE_QUICK_COUNTDOWN_IDLE;
    Frontend_UpdateMatchResultsTransition(window, 0, 1);
    assert(next_quickmatches == 1);

    mock_quickmatch_origin = 0;
    mock_countdown_step = NATIVE_QUICK_COUNTDOWN_LAUNCH;
    shown_label[0] = 0;
    Frontend_UpdateMatchResultsTransition(window, 0, 1);
    assert(shown_label[0] == 0 && next_quickmatches == 1);

    countdown_stops = countdown_releases = 0;
    Frontend_DestroyMatchResults();
    assert(countdown_stops == 1 && countdown_releases == 1);
    mock_countdown_step = NATIVE_QUICK_COUNTDOWN_IDLE;
}

int main(void) {
    assert(sizeof(void *) == 8);
    assert((char *)&g_menuArena.game - (char *)&g_menuArena == 0x1288);
    assert((char *)&g_menuArena.pause - (char *)&g_menuArena == 0x1854);
    test_score_limit_guest64();
    test_results_confirm_and_continue_guest64();
    test_quickmatch_exit_guest64();
    test_quickmatch_next_game_countdown_guest64();
    puts("creatematch_results_guest64: ok");
    return 0;
}
