/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The overlay over the view of a fallen player, from the real unit: when it opens, takes a button and goes at every tick rate,
 * what it says, whom it brings back, and where it stands in a match of 1 to 16 views. The picture it asks for is recorded in
 * place of the menus. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/NET_SEAM.H"
#include "PORT/PLAYER_OVERLAY.H"
#include "qcommon/com_format.h"
#include "qcommon/com_split.h"
#include "test_check.h"
#include "tick_clock.h"
#include "ui/screens/match_overlay.h"

enum { MOST_VIEWS = 16, OPEN_FRAMES = 4, IDLE_FRAMES = 76, REFERENCE_W = 480, REFERENCE_H = 360, TARGET_W = 1920, TARGET_H = 1080 };

/* The state the unit reads. */
struct Shared_Game g_gameSettings;
GameSession g_gameSession;
int g_sessionOptionResetMode;
const NetSeam *g_netSeam;
float g_frameElapsedTime = 1.0f;
double g_tickSeconds = 1.0 / 30.0;

static struct {
    int placed, resets, shown;
    bool confirm, up, down, idle;
    MatchOverlay picture;
    MatchOverlayView view;
    char line[MATCH_OVERLAY_LINE];
} s_seen;

static SharedPlayer s_players[MOST_VIEWS];
static Shared_PlayerSettingsRecord s_records[MOST_VIEWS];
static struct ControllerProfile s_pads[MOST_VIEWS];
static GameplayCamera s_cameras[MOST_VIEWS];

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}
unsigned int Control_IsAButtonPressed(struct ControllerProfile *pad) { (void)pad; return s_seen.confirm ? 1u : 0u; }
int Control_IsNavUp(void *pad) { (void)pad; return s_seen.up; }
int Control_IsNavDown(void *pad) { (void)pad; return s_seen.down; }
s32 Playerai_IsPlayerInactive(void *player) { (void)player; return s_seen.idle; }
const char *Fighter_Label(const Shared_PlayerSettingsRecord *record) { return (const char *)record->name; }
void Player_PlacePlayerForRound(SharedPlayer *player) {
    ++s_seen.placed;
    player->health = 1;
}
void Match_ResetMatchControllerState(void *match) { (void)match; ++s_seen.resets; }
void Hud_TargetSize(uint32_t *width, uint32_t *height) {
    *width = TARGET_W;
    *height = TARGET_H;
}
float Hud_TargetX(float x) { return x * (float)TARGET_W / (float)REFERENCE_W; }
float Hud_TargetY(float y) { return y * (float)TARGET_H / (float)REFERENCE_H; }

bool MatchOverlay_Show(const MatchOverlay *overlay, const MatchOverlayView *view) {
    ++s_seen.shown;
    s_seen.picture = *overlay;
    s_seen.view = *view;
    Test_Check(Com_Format(s_seen.line, sizeof s_seen.line, "%s", overlay->line), "the line fits");
    return true;
}

/** Lets a player fall in its view and opens an overlay there. */
static GameplayCamera *open_over(int seat, PlayerOverlayKind kind, bool bot) {
    memset(&s_seen, 0, sizeof s_seen);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_players[seat], 0, sizeof s_players[seat]);
    memset(&s_cameras[seat], 0, sizeof s_cameras[seat]);
    s_players[seat].controller = &s_pads[seat];
    s_players[seat].record = &s_records[seat];
    s_players[seat].computerControlled = bot;
    s_cameras[seat].index = seat;
    s_pads[seat].buttons = -1;
    s_pads[seat].pressedButtons = 0xFFFFFFFFu;
    s_pads[seat].history[1] = -1;
    PlayerOverlay_Open(&s_cameras[seat], kind, &s_players[seat]);
    Test_Check(s_pads[seat].buttons == 0 && s_pads[seat].pressedButtons == 0 && s_pads[seat].history[1] == 0,
               "the press that ended a life is not read again");
    return &s_cameras[seat];
}

/** Steps an overlay until it stands. */
static void let_stand(GameplayCamera *camera) {
    g_tickSeconds = GAME_AUTHORED_SECONDS;
    f32 before = 0.0f;
    for (int frame = 0; frame < OPEN_FRAMES; ++frame) {
        Test_Check(camera->overlay.phase < PLAYER_OVERLAY_STANDS, "an overlay takes four authored frames to come in");
        PlayerOverlay_Update(camera);
        Test_Check(camera->overlay.share >= before && camera->overlay.share <= 1.0f, "it only ever grows more solid");
        before = camera->overlay.share;
    }
    Test_Check(camera->overlay.phase == PLAYER_OVERLAY_STANDS && camera->overlay.share == 1.0f, "then it stands");
}

/** Steps an overlay until it is gone. */
static void let_go(GameplayCamera *camera) {
    for (int frame = 0; frame < 2 * OPEN_FRAMES && PlayerOverlay_Up(&camera->overlay); ++frame)
        PlayerOverlay_Update(camera);
    Test_Check(!PlayerOverlay_Up(&camera->overlay) && !PlayerOverlay_Covers(&camera->overlay), "an answered overlay goes");
}

/** A person comes back at any button once the overlay stands, and by itself after 76 authored frames, at every tick rate. */
static void check_respawn(void) {
    for (int r = 0; r < TICK_RATES; ++r) {
        const int hz = k_tickRates[r];
        GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_KILLED, false);
        Test_Check(s_players[0].roundResetWordA == 1, "the player is marked as fallen");
        Tick_Start();
        int ticks = 0;
        for (; s_seen.placed == 0 && ticks < 10 * hz; ++ticks) {
            s_pads[0].pressedButtons = 0x4000u;
            Tick_Next(hz);
            PlayerOverlay_Update(camera);
        }
        Test_Check(s_seen.placed == 1 && ticks * GAME_AUTHORED_HZ / hz <= OPEN_FRAMES + 1 && ticks * GAME_AUTHORED_HZ / hz >= OPEN_FRAMES - 1,
                   "a button held from the fall on works once the overlay stands");
        Test_Check(PlayerOverlay_Up(&camera->overlay) && !PlayerOverlay_Covers(&camera->overlay), "the view is free at once");

        camera = open_over(0, PLAYER_OVERLAY_KILLED, false);
        s_seen.idle = true;
        Tick_Start();
        for (ticks = 0; s_seen.placed == 0 && ticks < 10 * hz; ++ticks) {
            Tick_Next(hz);
            PlayerOverlay_Update(camera);
        }
        Test_Check(Tick_Lasts(ticks, hz, IDLE_FRAMES), "a person who touches nothing comes back after 76 authored frames");
    }
    GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_KILLED, false);
    let_stand(camera);
    for (int frame = 0; frame < 2 * IDLE_FRAMES; ++frame)
        PlayerOverlay_Update(camera);
    Test_Check(s_seen.placed == 0 && PlayerOverlay_Covers(&camera->overlay), "a person who moves the stick decides alone");
    g_gameSettings.counters.round = 1;
    PlayerOverlay_Update(camera);
    Test_Check(s_seen.placed == 0 && !PlayerOverlay_Covers(&camera->overlay), "the end of the round ends the overlay");
    let_go(camera);
}

/** The view of a watched bot says how it died. No pad brings the bot back, and the overlay goes when it is back. */
static void check_bot(void) {
    GameplayCamera *camera = open_over(3, PLAYER_OVERLAY_KILLED, true);
    let_stand(camera);
    s_seen.idle = true;
    for (int frame = 0; frame < 2 * IDLE_FRAMES; ++frame) {
        s_pads[3].pressedButtons = 0xFFFFFFFFu;
        PlayerOverlay_Update(camera);
    }
    Test_Check(s_seen.placed == 0 && PlayerOverlay_Covers(&camera->overlay), "no pad and no wait brings a bot back");
    PlayerOverlay_Show(camera);
    Test_Check(s_seen.shown == 1 && !s_seen.picture.prompt, "the view of a bot asks for no button");
    s_players[3].health = 1;
    let_go(camera);
    Test_Check(s_seen.placed == 0, "a bot that is back is not placed again");
}

/** A joined machine brings nobody back. The host does, and the overlay follows its word. */
static void check_shadow(void) {
    static const NetSeam shadow = {.shadow = true};
    GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_KILLED, false);
    g_netSeam = &shadow;
    s_seen.idle = true;
    let_stand(camera);
    for (int frame = 0; frame < 2 * IDLE_FRAMES; ++frame) {
        s_pads[0].pressedButtons = 0xFFFFFFFFu;
        PlayerOverlay_Update(camera);
    }
    Test_Check(s_seen.placed == 0 && PlayerOverlay_Covers(&camera->overlay), "the overlay of a joined machine waits");
    s_players[0].health = 1;
    let_go(camera);
    Test_Check(s_seen.placed == 0, "the host alone places a fighter");
    g_netSeam = NULL;
}

/** Every line names the killer, or how a player died with none, and never shows an unfilled field. */
static void check_lines(void) {
    static const char *const by_killer[] = {"Mangled by MO.",    "Fragged by MO.",   "Smacked by MO.", "MO obliterated you.",
                                            "MO butchered you.", "MO crushed you.", "Pounded by MO."};
    static const char *const by_arena[] = {"your other left.", "Oops...", "Bad move...", "Um... Watch your step?",
                                           "Munch.",           "Oops...", "You were bested."};
    SharedPlayer killer = {.record = &s_records[1]};
    Test_Check(Com_Format((char *)s_records[1].name, sizeof s_records[1].name, "MO   "), "the name fits");
    for (int variant = 0; variant < 7; ++variant) {
        SharedPlayer *const killers[] = {&killer, NULL, &s_players[0]};
        const char *const want[] = {by_killer[variant], by_arena[variant], "You fragged yourself."};
        for (int k = 0; k < 3; ++k) {
            GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_KILLED, false);
            s_players[0].lastKiller = killers[k];
            s_players[0].deathReactionVariant = variant;
            PlayerOverlay_Show(camera);
            Test_Check(s_seen.picture.kind == MATCH_OVERLAY_KILLED && s_seen.picture.prompt && strcmp(s_seen.line, want[k]) == 0, want[k]);
        }
    }
}

/** YES brings the player back, NO gives it up, and the cursor goes to the other answer either way. */
static void check_continue(void) {
    for (int answer = 0; answer < 3; ++answer) {
        GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_CONTINUE, false);
        g_sessionOptionResetMode = answer == 2;
        s_players[0].controlKind = 1;
        s_seen.confirm = true;
        PlayerOverlay_Update(camera);
        Test_Check(s_seen.placed == 0, "no answer counts before the question stands");
        s_seen.confirm = false;
        for (int frame = 1; frame < OPEN_FRAMES; ++frame)
            PlayerOverlay_Update(camera);
        for (int step = 0; step < 2 + (answer != 0); ++step) {
            s_seen.up = step % 2 == 0;
            s_seen.down = step % 2 != 0;
            PlayerOverlay_Update(camera);
            PlayerOverlay_Show(camera);
            Test_Check(s_seen.picture.kind == MATCH_OVERLAY_CONTINUE && s_seen.picture.no == (step % 2 == 0), "up and down turn the answer");
        }
        s_seen.up = s_seen.down = false;
        s_seen.confirm = true;
        PlayerOverlay_Update(camera);
        Test_Check(s_seen.placed == (answer == 0) && s_seen.resets == (answer == 2) && s_players[0].controlKind == (answer != 1),
                   "each answer does its own thing once");
        let_go(camera);
        Test_Check(s_seen.placed + s_seen.resets <= 1, "an answer is taken once");
    }
    g_sessionOptionResetMode = 0;
}

/** A lost game ends after the same time at any rate, never while time stands, and once. */
static void check_game_over(void) {
    static const float rates[] = {1.0f, 30.0f, 37.0f, 60.0f, 984.0f};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_GAME_OVER, false);
        g_gameSettings.counters.m_GameOverTimer = 5.0f;
        g_frameElapsedTime = 0.0f;
        for (int tick = 0; tick < 50; ++tick)
            PlayerOverlay_Update(camera);
        Test_Check(g_gameSettings.counters.m_GameOverTimer == 5.0f && s_seen.resets == 0, "a paused match keeps its timer");
        g_frameElapsedTime = 1.0f / rates[r];
        int ticks = 0;
        for (; s_seen.resets == 0 && ticks < 20000; ++ticks)
            PlayerOverlay_Update(camera);
        Test_Check(fabsf((float)ticks - 1.0f - ceilf(5.0f * rates[r])) <= 1.0f, "the wait lasts the same time at every rate");
        let_go(camera);
        Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f && s_seen.resets == 1, "the match is reset once");
    }
    static const struct { f32 timer, step; } jumps[] = {{3.0f, INFINITY}, {-1.0f, 0.0f}, {0.0f, 1.0f}};
    for (size_t i = 0; i < sizeof jumps / sizeof jumps[0]; ++i) {
        GameplayCamera *camera = open_over(0, PLAYER_OVERLAY_GAME_OVER, false);
        g_gameSettings.counters.m_GameOverTimer = jumps[i].timer;
        g_frameElapsedTime = jumps[i].step;
        PlayerOverlay_Update(camera);
        g_frameElapsedTime = 1.0f;
        PlayerOverlay_Update(camera);
        Test_Check(g_gameSettings.counters.m_GameOverTimer == 0.0f && s_seen.resets == 1, "an overshoot ends the wait at zero");
    }
    g_frameElapsedTime = 1.0f;
}

/** Every view of 1 to 16 shows the overlay of its own player over the whole of its own part of the target. */
static void check_views(void) {
    for (int views = 1; views <= MOST_VIEWS; ++views) {
        Com_SurfaceDivision spec = {.width = REFERENCE_W, .height = REFERENCE_H, .safe = {0.0f, 0.0f, 0.0f, 3.0f},
                                    .ideal_cell_aspect = 4.0f / 3.0f, .count = views};
        Com_ViewRect rects[MOST_VIEWS];
        Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK, "the screen divides");
        float covered = 0.0f;
        for (int v = 0; v < views; ++v) {
            GameplayCamera *camera = open_over(v, PLAYER_OVERLAY_KILLED, v % 2 != 0);
            camera->viewLeft = rects[v].left;
            camera->viewTop = rects[v].top;
            camera->viewWidth = rects[v].width;
            camera->viewHeight = rects[v].height;
            let_stand(camera);
            PlayerOverlay_Show(camera);
            const MwuiRect box = s_seen.view.box;
            Test_Check(s_seen.shown == 1 && s_seen.view.view == v && s_seen.picture.share == 1.0f, "a view shows its own overlay");
            Test_Check(s_seen.picture.prompt == (v % 2 == 0), "a person is asked for a button and a bot is not");
            Test_Check(box.x0 == Hud_TargetX(rects[v].left) && box.y0 == Hud_TargetY(rects[v].top) &&
                           fabsf(box.x1 - Hud_TargetX(rects[v].left + rects[v].width)) < 0.01f &&
                           fabsf(box.y1 - Hud_TargetY(rects[v].top + rects[v].height)) < 0.01f,
                       "it stands on the whole of its view and nowhere else");
            covered += (box.x1 - box.x0) * (box.y1 - box.y0);
        }
        Test_Check(covered <= (float)TARGET_W * (float)TARGET_H * 1.001f, "no two views share a pixel");
    }
    GameplayCamera *camera = open_over(2, PLAYER_OVERLAY_KILLED, false);
    PlayerOverlay_Clear(camera);
    PlayerOverlay_Show(camera);
    Test_Check(s_seen.shown == 0 && !PlayerOverlay_Up(&camera->overlay), "a view that goes to another player shows nothing");
}

int main(void) {
    check_respawn();
    check_bot();
    check_shadow();
    check_lines();
    check_continue();
    check_game_over();
    check_views();
    (void)puts("player_overlay: a fallen player reads, waits and returns in every view of 1 to 16");
    return 0;
}
