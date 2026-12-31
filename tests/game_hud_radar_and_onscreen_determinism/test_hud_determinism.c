/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match HUD of one to four players, the onscreen tile grids, the kill ticker and the aim target
 * markers, run from the game units. Two fresh runs that differ only in their poison bytes (0xA5 and
 * 0x5A: heap blocks, stack, camera records, text style and the recording itself) must record the
 * same draws bit for bit, and different inputs different draws. */
#include "COMMON/FIXED_STEP.H"
#include "match_roles.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/KILL_LINE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "PORT/TRIAL_FALLS.H"
#include "ONSCRN/HUD_DRAW.H"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hud_record.h"
#include "renderer/r_model.h"
#include "split_combos.h"

extern s32 g_hudReferenceViewportWidth, g_hudReferenceViewportHeight, g_screenImageResourcesEnabled;
extern float g_frameElapsedTime;
extern u32 g_gameLoopFrameCount;

extern void Player_DrawHeadsUpDisplay(SharedPlayer *player, GameplayCamera *view);
extern void Player_DrawMatchCountdown(void *unusedPlayer, const GameplayCamera *view);
extern void Playerai_DrawProjectedAimIcon(GameplayCamera *view, CVector3 *point, s32 icon,
                                          f32 frame, f32 scale, f32 size);
extern void Playerai_DrawAimHud(SharedPlayer *player, void *view);
extern void OnScreen_DrawStatusBars(void *playerHud);
extern void Camera_DrawViewportBorder(GameplayCamera *view);
extern void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled,
                                      s32 rightAlign, s32 minDigits, u32 rgba);
extern void OnScreen_FillRectangle(s32 x0, s32 y0, s32 x1, s32 y1, u8 r, u8 g, u8 b, u8 a);
extern void OnScreen_DrawBevelBox(s32 x0, s32 y0, s32 x1, s32 y1, s32 border, s32 invert, s32 red,
                                  s32 green, s32 blue, s32 alpha);
extern void OnScreen_DrawMaskedTileGrid(u16 *grid, s16 x0, s32 y);
extern void OnScreen_DrawScaledMaskedTileGrid(u16 *grid, f32 x0, f32 y, f32 sx, f32 sy);
extern void Pickup_DrawIntensityTileGrid(u16 *grid, s16 x0, s32 y);
extern void Pickup_DrawScaledIntensityTileGrid(u16 *grid, f32 x0, f32 y, f32 sx, f32 sy);

enum { PLAYERS = 4, FRAMES = 8 };

/** The inputs of one run. */
typedef struct Run {
    uint32_t width, height; /* frame target */
    int gridWidth, gridHeight;
    int views;
    int rate;
    int frames;
} Run;

static SharedPlayer s_players[PLAYERS];
static bool s_watched_bots; /* bots play the seats of the next match, each seen from its own view */
static Shared_PlayerSettingsRecord *const s_records = g_gameSettings.playerSettings;
static GameplayCamera s_cameras[PLAYERS];
static Com_ViewRect s_rects[SPLIT_COMBO_MAX_VIEWS];

static bool near_to(float a, float b) {
    return fabsf(a - b) <= 1e-3f * fmaxf(1.0f, fabsf(b));
}

/** Fills the stack below the caller, so a local the units never set differs between the two
 * poisons. */
__attribute__((noinline)) static void stack_poison(uint8_t poison) {
    volatile uint8_t block[32 * 1024];
    for (size_t i = 0; i < sizeof block; ++i) {
        block[i] = poison;
    }
}

/** Starts a run from nothing: poisons what the units must set themselves and clears the game
 * records. */
static void reset(const Run *run, uint8_t poison) {
    Hud_RecordReset(poison, run->width, run->height);
    g_hudReferenceViewportWidth = run->gridWidth;
    g_hudReferenceViewportHeight = run->gridHeight;
    g_screenImageResourcesEnabled = 1;
    g_frameElapsedTime = 60.0f / (float)run->rate;
    g_gameLoopFrameCount = 0;
    memset(&g_tutorialStatusBars, poison, sizeof g_tutorialStatusBars);
    memset(&g_creditsTextDrawingEnabled, poison, sizeof g_creditsTextDrawingEnabled);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(s_players, 0, sizeof s_players);
    memset(s_cameras, poison, sizeof s_cameras);
    for (int i = 0; i < 256; ++i) {
        g_fontGlyphLookup[i] = (u8)i;
        g_fontAlternateGlyphLookup[i] = (u8)i;
    }

    const SplitGrid grid = {(float)run->gridWidth, (float)run->gridHeight};
    const SplitCombo *combo = run->views == 1   ? &split_combos[0]
                              : run->views == 2 ? &split_combos[1]
                              : run->views == 3 ? &split_combos[4]
                                                : &split_combos[6];
    Split_ComboRects(combo, &grid, s_rects);
    for (int v = 0; v < run->views; ++v) {
        GameplayCamera *camera = &s_cameras[v];
        camera->index = v;
        camera->viewLeft = s_rects[v].left;
        camera->viewTop = s_rects[v].top;
        camera->viewWidth = s_rects[v].width;
        camera->viewHeight = s_rects[v].height;
        camera->bobSuppressed = 1;
        memset(camera->viewProjection, 0, sizeof camera->viewProjection);
        camera->viewProjection[0] = camera->viewProjection[5] = camera->viewProjection[10] =
            camera->viewProjection[15] = 1.0f;
        camera->clipPlanes[5].x = 0.0f;
        camera->clipPlanes[5].y = 0.0f;
        camera->clipPlanes[5].z = 1.0f;
        camera->clipPlanes[5].w = 0.5f;
    }
    g_gameSession.players->active.head = (void *)&s_cameras[0];
    g_gameSession.players->active.count = run->views;
}

static void mover_hold(SharedPlayer *player, int slot, float x, float y, int state) {
    player->hudMovers[slot].x = x;
    player->hudMovers[slot].y = y;
    player->hudMovers[slot].active = 1;
    player->hudMovers[slot].state = state;
    player->hudMovers[slot].wait = 100000;
}

/** Seats the players of a match with every HUD element on: counters, ticker, status icons, gauge,
 * pips and markers. */
static void seat_players(const Run *run) {
    static const char *const names[PLAYERS] = {"MO      ", "TAL  SET", "ADON    ", "JOSHUA  "};
    g_gameSettings.local = 1;
    g_gameSettings.bonusIcon = 1;
    g_gameSettings.hudFade = 200;
    /* The second player draws the flag or Frag Tag icon of the lower right corner. */
    if (run->views == 2) {
        Test_Roles(ROLES_CAPTURE_THE_FLAG);
        Test_Check(G_FlagClaim(&s_records[1]), "the second player takes the flag");
    } else if (run->views == 3) {
        Test_Roles(ROLES_FRAG_TAG);
        G_MonkeyMark(&s_records[1]);
    } else {
        Test_Roles(ROLES_NONE);
    }
    for (int v = 0; v < run->views; ++v) {
        SharedPlayer *player = &s_players[v];
        Shared_PlayerSettingsRecord *record = &s_records[v];
        record->score = (s16)(5 + 11 * v);
        record->resultScore = (s16)(3 + v);
        record->rank = (u8)v;
        memcpy(record->name, names[v], strlen(names[v]) + 1u);
        g_gameSettings.counters.counts[v] = 2 + v;
        player->record = record;
        player->view = &s_cameras[v];
        player->computerControlled = s_watched_bots;
        record->locked = s_watched_bots;
        record->watched = s_watched_bots;
        player->health = (100 - 7 * v) * 256;
        for (int ammo = 0; ammo < 3; ++ammo) {
            player->ammo[ammo] = (s16)(10 + 17 * ammo + v);
            player->hudMovers[ammo].handle = -1;
        }
        player->selectedWeapon = v == 3 ? 12 : 2;
        player->reserve = v == 0 ? 0.8f : v == 1 ? 1.3f : 1.0f;
        mover_hold(player, 3, 20.0f, -30.0f, 1);
        mover_hold(player, 4, 20.0f, 16.0f, 1);
        mover_hold(player, 9, -82.0f, 16.0f, 3);
        player->hudMovers[9].handle = record->score;
        mover_hold(player, 10, -82.0f, 48.0f, 1);
        player->hudMovers[10].handle = record->resultScore;
        mover_hold(player, 11, -82.0f, 48.0f, 1);
        player->hudMovers[11].handle = 2 + v;
        player->hudMovers[12].handle = player->health;
        player->fxFlags = v == 0 ? 0x10000u : v == 1 ? 1u : 0u;
        player->fxTime = 30.0f + (float)v;

        /* Five ticker names from slot 1 back across the wrap to slot 5. */
        player->killHistoryIndex = 1;
        player->killHistoryTail = 5;
        static const int slots[5] = {1, 0, 7, 6, 5};
        static const int timers[5] = {255, 255, 255, 12, 6};
        /* The ticker shows a name once, so every slot holds a fighter of its own. */
        static const char *const victims[5] = {"MO      ", "TAL  SET", "ADON    ", "JOSHUA  ", "SYRA    "};
        static SharedPlayer fallen[5];
        static Shared_PlayerSettingsRecord fallenRecords[5];
        for (int k = 0; k < 5; ++k) {
            memcpy(fallenRecords[k].name, victims[k], strlen(victims[k]) + 1u);
            fallen[k].record = &fallenRecords[k];
            player->killHistory[slots[k]] = &fallen[k];
            player->killHistoryTimers[slots[k]] = timers[k];
        }

        player->icons = 1;
        player->target = 700;
        player->carried = 752;
        player->targetPosition.x = 0.25f * (float)v - 0.3f;
        player->targetPosition.y = 0.2f;
        player->targetPosition.z = 0.0f;
        player->carriedPosition.x = -0.4f;
        player->carriedPosition.y = 0.1f * (float)v;
        player->carriedPosition.z = 0.25f;
    }
    Hud *hud = &g_gameSession.hud;
    for (int b = 0; b < 2; ++b) {
        hud->bars[b].enabled = 1;
        hud->bars[b].label = (void *)(b == 0 ? "HEALTH" : "AIR");
        hud->bars[b].mover.state = 1;
        hud->bars[b].mover.x = 0.0f;
        hud->bars[b].mover.y = 20.0f;
    }
    hud->bars[0].target = 100;
    hud->bars[1].target = 30;
    hud->bars[1].mover.handle = 90;
}

/** Draws whole frames of a match and returns the digest of every draw and of the state the HUD
 * carries over. */
static uint64_t run_match(const Run *run, uint8_t poison) {
    reset(run, poison);
    seat_players(run);
    g_gameSettings.counters.timeLimit = 1500.0f + (float)run->views;
    for (int frame = 0; frame < run->frames; ++frame) {
        g_gameLoopFrameCount = (u32)frame;
        if (frame == 2) {
            for (int v = 0; v < run->views; ++v) {
                s_players[v].health -= 30 * 256;
            }
        }
        stack_poison(poison);
        Hud_FrameOpen();
        OnScreen_DrawStatusBars(&g_gameSession.hud);
        for (int v = 0; v < run->views; ++v) {
            Hud_PanelBegin(run->views, v, s_rects[v].left, s_rects[v].top, s_rects[v].width,
                           s_rects[v].height);
            stack_poison(poison);
            Player_DrawHeadsUpDisplay(&s_players[v], &s_cameras[v]);
            Hud_PanelEnd(run->views);
        }
        Player_DrawMatchCountdown(NULL, &s_cameras[0]);
        Hud_FrameClose();
        Hud_FrameDiscard();
        Test_Check(g_hudRecording.locks == 0, "every resource a frame takes is given back");
    }
    uint64_t digest = g_hudRecording.digest;
    for (int v = 0; v < run->views; ++v) {
        const SharedPlayer *player = &s_players[v];
        digest = Hud_Hash(digest, &player->targetTimer, sizeof player->targetTimer);
        digest = Hud_Hash(digest, &player->scoreFrame, sizeof player->scoreFrame);
        digest = Hud_Hash(digest, &player->killHistoryTail, sizeof player->killHistoryTail);
        digest = Hud_Hash(digest, player->killHistoryTimers, sizeof player->killHistoryTimers);
        digest = Hud_Hash(digest, player->nameWidths, sizeof player->nameWidths);
        digest = Hud_Hash(digest, &player->hudMovers[12].fade, sizeof player->hudMovers[12].fade);
    }
    return digest;
}

/** Draws one frame for two people in a play mode of Frag Tag and tells what the counters of each show. */
static void shown_counts(int mode, int frags[2], int tags[2]) {
    const Run run = {640, 480, 480, 360, 2, 60, 1};
    reset(&run, 0xA5);
    seat_players(&run);
    Test_Roles(ROLES_FRAG_TAG);
    g_gameSettings.controllerMode = (u8)mode;
    Hud_FrameOpen();
    for (int v = 0; v < run.views; ++v) {
        s_records[v].enabled = 1;
    }
    for (int v = 0; v < run.views; ++v) {
        Hud_PanelBegin(run.views, v, s_rects[v].left, s_rects[v].top, s_rects[v].width, s_rects[v].height);
        Player_DrawHeadsUpDisplay(&s_players[v], &s_cameras[v]);
        Hud_PanelEnd(run.views);
        frags[v] = (int)s_players[v].hudMovers[9].handle;
        tags[v] = (int)s_players[v].hudMovers[10].handle;
    }
    Hud_FrameClose();
    Hud_FrameDiscard();
}

/** Two people of a run both see the frags and the tags of the two. In a Trial of the cartridge each sees its own. */
static void check_shared_counts(void) {
    enum { TWO_PLAYER_TRIAL = 2, TRIALS_RUN = 5 };
    int frags[2], tags[2];
    shown_counts(TRIALS_RUN, frags, tags);
    Test_Check(frags[0] == 5 + 16 && frags[1] == 5 + 16, "a run shows both people the frags of the two");
    Test_Check(tags[0] == 3 + 4 && tags[1] == 3 + 4, "and the tags of the two");
    shown_counts(TWO_PLAYER_TRIAL, frags, tags);
    Test_Check(frags[0] == 5 && frags[1] == 16 && tags[0] == 3 && tags[1] == 4, "a Trial shows each player its own");
}

static size_t count_kind(HudRecordKind kind) {
    size_t n = 0;
    for (size_t i = 0; i < g_hudRecording.count; ++i) {
        n += g_hudRecording.records[i].kind == kind;
    }
    return n;
}

/** Gives the record number n of a kind, and fails when there is none. */
static const HudRecord *nth(HudRecordKind kind, size_t n) {
    for (size_t i = 0; i < g_hudRecording.count; ++i) {
        if (g_hudRecording.records[i].kind == kind && n-- == 0) {
            return &g_hudRecording.records[i];
        }
    }
    Test_Check(false, "the draw was recorded");
    return NULL;
}

/** Opens a frame with a clean recording for a direct unit check. The reference grid maps onto a
 * target of its own size. */
static void direct_open(uint32_t width, uint32_t height) {
    const Run run = {width, height, 480, 360, 1, 60, 1};
    reset(&run, 0xA5);
    Hud_FrameOpen();
}

static void direct_close(void) {
    Hud_FrameClose();
    Hud_FrameDiscard();
    Test_Check(g_hudRecording.locks == 0, "every resource is given back");
}

static bool box_is(const HudRecord *record, float x0, float y0, float x1, float y1) {
    return near_to(record->box[0], x0) && near_to(record->box[1], y0) &&
           near_to(record->box[2], x1) && near_to(record->box[3], y1);
}

/** Lays out a grid of 4 by 4 tiles: the header, then per tile its size, pixels and, when masked,
 * its mask. */
static void grid_build(uint32_t *words, int columns, int rows, bool masked) {
    u16 *head = (u16 *)words;
    memset(words, 0, 8);
    head[0] = (u16)columns;
    head[1] = (u16)rows;
    uint8_t *at = (uint8_t *)words + 8;
    for (int n = 0; n < columns * rows; ++n) {
        const uint32_t size[2] = {4, 4};
        const size_t bytes = masked ? 16 * 2 + 8 : 8;
        memcpy(at, size, sizeof size);
        for (size_t i = 0; i < bytes; ++i) {
            at[8 + i] = (uint8_t)(n * 41 + (int)i * 3 + 1);
        }
        at += 8 + bytes;
    }
}

/** Draws the four tile grid walkers on one target and returns the digest. */
static uint64_t run_grids(uint32_t width, uint32_t height, uint8_t poison) {
    static uint32_t intensity[64], masked[96];
    const Run run = {width, height, 480, 360, 1, 60, 1};
    reset(&run, poison);
    memset(intensity, poison, sizeof intensity);
    memset(masked, poison, sizeof masked);
    grid_build(intensity, 3, 2, false);
    grid_build(masked, 3, 2, true);
    stack_poison(poison);
    Hud_FrameOpen();
    Pickup_DrawIntensityTileGrid((u16 *)intensity, 10, 20);
    Pickup_DrawScaledIntensityTileGrid((u16 *)intensity, 40.0f, 60.0f, 2.0f, 3.0f);
    OnScreen_DrawMaskedTileGrid((u16 *)masked, 100, 20);
    OnScreen_DrawScaledMaskedTileGrid((u16 *)masked, 130.0f, 60.0f, 0.5f, 1.5f);
    direct_close();
    return g_hudRecording.digest;
}

static void check_grids(void) {
    (void)run_grids(640, 480, 0xA5);
    Test_Check(count_kind(HUD_RECORD_IMAGE) == 24, "each walker draws its six tiles");
    /* 640 by 480 over 480 by 360 is 4/3 on both axes: square pixels, so the tiles of a grid abut.
     */
    const float k = 4.0f / 3.0f;
    static const struct {
        float x, y, w, h;
    } grids[4] = {{10, 20, 4, 4}, {40, 60, 8, 12}, {100, 20, 4, 4}, {130, 60, 2, 6}};
    for (size_t g = 0; g < 4; ++g) {
        for (size_t n = 0; n < 6; ++n) {
            const size_t column = n % 3, row = n / 3;
            const float x = grids[g].x + (float)column * grids[g].w,
                        y = grids[g].y + (float)row * grids[g].h;
            Test_Check(box_is(nth(HUD_RECORD_IMAGE, g * 6 + n), x * k, y * k, (x + grids[g].w) * k,
                              (y + grids[g].h) * k),
                       "a tile stands at its place in the grid");
        }
    }

    static const uint32_t sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    uint64_t seen[4];
    for (size_t i = 0; i < 4; ++i) {
        seen[i] = run_grids(sizes[i][0], sizes[i][1], 0xA5);
        Test_Check(seen[i] == run_grids(sizes[i][0], sizes[i][1], 0x5A),
                   "the grids do not depend on the poison");
        for (size_t j = 0; j < i; ++j) {
            Test_Check(seen[i] != seen[j], "another target draws other pixels");
        }
    }

    direct_open(480, 360);
    OnScreen_FillRectangle(-5, -7, 20, 30, 1, 2, 3, 255);
    OnScreen_FillRectangle(10, 10, 20, 20, 1, 2, 3, 0); /* clear: not drawn */
    OnScreen_FillRectangle(30, 10, 30, 20, 1, 2, 3, 9); /* no width: not drawn */
    OnScreen_DrawBevelBox(10, 10, 50, 40, 2, 0, 200, 100, 3, 128);
    direct_close();
    Test_Check(count_kind(HUD_RECORD_FILL) == 6, "one fill and the five of the bevel");
    Test_Check(box_is(nth(HUD_RECORD_FILL, 0), 0, 0, 20, 30),
               "a fill is clamped to the top left corner");
    const HudRecord *light = nth(HUD_RECORD_FILL, 2);
    Test_Check(light->rgba[0] == 144 && light->rgba[1] == 200 && light->rgba[2] == 6 &&
                   light->rgba[3] == 128,
               "the light edge doubles its byte and wraps, as the cartridge does");

    direct_open(480, 360);
    OnScreen_DrawSpriteNumber(-105, 100.0f, 50.0f, 1.0f, 1.0f, 1, 0, 0, 0xffffff80u);
    OnScreen_DrawSpriteNumber(7, 200.0f, 50.0f, 2.0f, 2.0f, 1, 1, 3, 0xffffffffu);
    OnScreen_DrawSpriteNumber(10000, 0, 0, 1, 1, 1, 0, 0, 0xffffffffu);
    OnScreen_DrawSpriteNumber(1, 0, 0, 1, 1, 1, 0, 5, 0xffffffffu);
    OnScreen_DrawSpriteNumber(1, 0, 0, 0.0f, 1, 1, 0, 0, 0xffffffffu);
    direct_close();
    Test_Check(count_kind(HUD_RECORD_IMAGE) == 7,
               "sign and digits, padded digits, and nothing out of range");
    static const int left[4] = {10, 1, 0, 5}, right[3] = {7, 0, 0};
    static const float leftX[4] = {100, 113, 122.1f, 135.1f}, rightX[3] = {174, 148, 122};
    for (int i = 0; i < 4; ++i) {
        const HudRecord *digit = nth(HUD_RECORD_IMAGE, (size_t)i);
        Test_Check(digit->entry == left[i] && near_to(digit->box[0], leftX[i]) &&
                       digit->rgba[3] == 0x80,
                   "the number reads left to right with a narrow one and the fade in its alpha");
    }
    for (size_t i = 0; i < 3; ++i) {
        const HudRecord *digit = nth(HUD_RECORD_IMAGE, 4u + i);
        Test_Check(digit->entry == right[i] && near_to(digit->box[0], rightX[i]),
                   "a right aligned number ends at its edge");
    }
}

/** Draws one aim marker and returns the number of images it made. */
static size_t marker_at(float x, float y, float z, s32 icon, u8 local) {
    direct_open(480, 360);
    g_gameSettings.local = local;
    s_cameras[0].viewLeft = 240.0f;
    s_cameras[0].viewTop = 180.0f;
    s_cameras[0].viewWidth = 240.0f;
    s_cameras[0].viewHeight = 180.0f;
    CVector3 point = {x, y, z};
    Playerai_DrawProjectedAimIcon(&s_cameras[0], &point, icon, 3.0f, 16.0f, 1.0f);
    direct_close();
    return count_kind(HUD_RECORD_IMAGE);
}

/** With the third of three views at the left, the centre or the right, each view's reticle and its
 * projected marker stand in the middle of that view. The point at the origin projects to the middle
 * of the screen, so both kinds of marker have the same place. */
static void check_three_player_reticles(void) {
    static const float third_middle[COM_SPLIT_PLACE_COUNT] = {120.0f, 240.0f, 360.0f};
    static const s32 icons[] = {700, 100};
    const SplitGrid grid = {480.0f, 360.0f};
    int placements = 0;
    for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
        const SplitCombo *combo = &split_combos[c];
        if (combo->views != 3) {
            continue;
        }
        Com_ViewRect rects[SPLIT_COMBO_MAX_VIEWS];
        Split_ComboRects(combo, &grid, rects);
        for (int v = 0; v < combo->views; ++v) {
            const float x = rects[v].left + rects[v].width * 0.5f;
            const float y = rects[v].top + rects[v].height * 0.5f;
            Test_Check(near_to(x, v == 2 ? third_middle[combo->placement] : v == 0 ? 120.0f : 360.0f) &&
                           (v == 2) == (y > grid.height * 0.5f),
                       "each of three views stands where its placement says");
            for (size_t i = 0; i < sizeof icons / sizeof *icons; ++i) {
                direct_open(480, 360);
                g_gameSettings.local = 1;
                s_cameras[0].viewLeft = rects[v].left;
                s_cameras[0].viewTop = rects[v].top;
                s_cameras[0].viewWidth = rects[v].width;
                s_cameras[0].viewHeight = rects[v].height;
                CVector3 point = {0.0f, 0.0f, 0.0f};
                Playerai_DrawProjectedAimIcon(&s_cameras[0], &point, icons[i], 3.0f, 16.0f, 1.0f);
                direct_close();
                Test_Check(count_kind(HUD_RECORD_IMAGE) == 1 &&
                               near_to(nth(HUD_RECORD_IMAGE, 0)->box[0], x - 15.0f) &&
                               near_to(nth(HUD_RECORD_IMAGE, 0)->box[1], y - 15.0f),
                           "the reticle and the marker stand in the middle of their view");
            }
        }
        ++placements;
    }
    Test_Check(placements == COM_SPLIT_PLACE_COUNT, "left, centre and right are all checked");
}

static void check_markers(void) {
    check_three_player_reticles();
    /* The identity projection puts x -1..1 across the 480 by 360 grid. The sprite starts 15 pixels
     * up and left. */
    Test_Check(marker_at(0.5f, 0.5f, 0.0f, 100, 0) == 1, "a point in view is marked");
    Test_Check(near_to(nth(HUD_RECORD_IMAGE, 0)->box[0], 345) &&
                   near_to(nth(HUD_RECORD_IMAGE, 0)->box[1], 75) &&
                   nth(HUD_RECORD_IMAGE, 0)->resource == 100 &&
                   nth(HUD_RECORD_IMAGE, 0)->entry == 3,
               "the marker stands at its projected point with the frame asked for");
    Test_Check(marker_at(0.5f, 0.5f, 0.0f, 100, 1) == 1 &&
                   near_to(nth(HUD_RECORD_IMAGE, 0)->box[0], 240 + 180 - 15) &&
                   near_to(nth(HUD_RECORD_IMAGE, 0)->box[1], 180 + 45 - 15),
               "a split view moves the point into its own rectangle");
    Test_Check(marker_at(0.0f, 0.0f, 0.75f, 100, 0) == 0,
               "a point behind the plane of the view is not marked");
    Test_Check(marker_at(0.0f, 0.0f, 0.5f, 100, 0) == 1, "a point on the plane is marked");
    /* There is no edge clamp: a marker is drawn up to 64 pixels past the screen and dropped beyond.
     */
    Test_Check(marker_at(-304.0f / 240.0f + 1e-4f, 0.0f, 0.0f, 100, 0) == 1,
               "64 pixels left of the screen still draws");
    Test_Check(marker_at(-1.3f, 0.0f, 0.0f, 100, 0) == 0, "further left is culled");
    Test_Check(marker_at(1.3f, 0.0f, 0.0f, 100, 0) == 0, "further right is culled");
    Test_Check(marker_at(0.0f, 1.4f, 0.0f, 100, 0) == 0, "further up is culled");
    Test_Check(marker_at(0.0f, -1.4f, 0.0f, 100, 0) == 0, "further down is culled");
    static const s32 centred[] = {700, 730, 740, 751, 752, 753, 754};
    for (size_t i = 0; i < sizeof centred / sizeof *centred; ++i) {
        Test_Check(marker_at(9.0f, 9.0f, 9.0f, centred[i], 1) == 1 &&
                       near_to(nth(HUD_RECORD_IMAGE, 0)->box[0], 345) &&
                       near_to(nth(HUD_RECORD_IMAGE, 0)->box[1], 255),
                   "a reticle icon sits at the centre of its view whatever the point");
    }

    const Run run = {640, 480, 480, 360, 1, 60, 1};
    reset(&run, 0xA5);
    seat_players(&run);
    Hud_FrameOpen();
    Playerai_DrawAimHud(&s_players[0], &s_cameras[0]);
    direct_close();
    Test_Check(count_kind(HUD_RECORD_IMAGE) == 2 && nth(HUD_RECORD_IMAGE, 0)->resource == 700 &&
                   nth(HUD_RECORD_IMAGE, 1)->resource == 752,
               "the target marker is drawn before the carried one");
    Test_Check(near_to(s_players[0].targetTimer, 1.0f),
               "the marker animation runs on the frame time");
}

/** Counts the white or red pass of the ticker, one per name shown, in the draws from a record on.
 */
static size_t ticker_names(size_t from) {
    size_t n = 0;
    for (size_t i = from; i < g_hudRecording.count; ++i) {
        const HudRecord *r = &g_hudRecording.records[i];
        n += r->kind == HUD_RECORD_TEXT && r->rgba[0] == 255 &&
             (r->rgba[1] == 255 || r->rgba[1] == 0) && strcmp(r->text, "HEALTH") != 0;
    }
    return n;
}

static void check_killfeed(void) {
    char line[32];
    Player_ComposeKillLine(line, 25, "you  tagged ", "MO      ");
    Test_Check(strcmp(line, "you tagged MO") == 0,
               "a kill line keeps one space between words and none at its end");
    Player_FormatKillStatus(line, sizeof line, "Smacked  by %s.", "TAL  SET");
    Test_Check(strcmp(line, "Smacked by TAL SET.") == 0,
               "a status line collapses the spaces of the text and the name");

    const Run run = {640, 480, 480, 360, 1, 60, 1};
    reset(&run, 0xA5);
    seat_players(&run);
    /* A timer T is shown for T / 6 + 1 frames, the last one clear, so slot 5 lasts 2 frames and
     * slot 6 lasts 3. */
    static const size_t names[4] = {5, 5, 4, 3};
    static const int tails[4] = {5, 6, 7, 7};
    for (int frame = 0; frame < 4; ++frame) {
        const size_t before = g_hudRecording.count;
        Hud_FrameOpen();
        Player_DrawHeadsUpDisplay(&s_players[0], &s_cameras[0]);
        direct_close();
        Test_Check(ticker_names(before) == names[frame],
                   "the ticker shows the names that have not expired");
        Test_Check(s_players[0].killHistoryTail == tails[frame],
                   "the tail passes the expired slots across the wrap");
    }
    Test_Check(s_players[0].killHistory[5] == NULL && s_players[0].killHistory[6] == NULL &&
                   s_players[0].killHistory[7] != NULL,
               "only the expired slots are cleared");
    bool trimmed = false;
    for (size_t i = 0; i < g_hudRecording.count; ++i) {
        const HudRecord *r = &g_hudRecording.records[i];
        if (r->kind == HUD_RECORD_TEXT) {
            trimmed = trimmed || strcmp(r->text, "MO") == 0;
            Test_Check(strcmp(r->text, "MO      ") != 0, "no padded name reaches the screen");
        }
    }
    Test_Check(trimmed, "the padded name is shown trimmed");
}

/** Plays the turn of one HUD icon and gives the authored frames it takes.
 * @param slot The mover of the icon: 9 for the score, 10 for the count, 11 for the squad.
 * @param builds Frames built for each authored frame.
 */
static int icon_turn(int slot, int builds) {
    const Run run = {480, 360, 480, 360, 1, 60, 1};
    reset(&run, 0xA5);
    seat_players(&run);
    Test_Roles(slot == 10 ? ROLES_FRAG_TAG : slot == 11 ? ROLES_CAPTURE_THE_FLAG : ROLES_NONE);
    SharedPlayer *player = &s_players[0];
    for (int other = 9; other <= 11; ++other) {
        player->hudMovers[other].state = other == slot ? 3 : 1; /* 3 waits, and the icon turns */
    }
    const s32 *shown = slot == 9 ? &player->scoreFrame : slot == 10 ? &player->countFrame : &player->squadFrame;
    for (int frame = 1; frame <= 4 * HUD_RESOURCE_ENTRIES; ++frame) {
        for (int build = 0; build < builds; ++build) {
            const s32 before = *shown;
            Game_AuthoredFrameNote(build == 0);
            Hud_FrameOpen();
            Player_DrawHeadsUpDisplay(player, &s_cameras[0]);
            direct_close();
            Test_Check(build == 0 || *shown == before, "an icon turns only on an authored frame");
        }
        if (player->hudMovers[slot].state == 1) {
            Game_AuthoredFrameNote(true);
            return frame;
        }
    }
    Test_Check(false, "the icon comes to rest");
    return 0;
}

/** An icon of the score: its mover, the match type that shows it and its image set. */
typedef struct Icon {
    int slot, roles, resource;
} Icon;

/** Checks every picture of the turn of one icon with the fade on: it runs through the set at one picture an authored frame,
 * four times, and comes to rest on the first.
 * @param turning The icon.
 * @param builds Frames built for each authored frame.
 */
static void icon_fade(const Icon *turning, int builds) {
    const Run run = {480, 360, 480, 360, 1, 60, 1};
    const int end = 4 * HUD_RESOURCE_ENTRIES;
    reset(&run, 0xA5);
    seat_players(&run);
    Test_Roles(turning->roles);
    g_gameSettings.counters.teams = turning->roles == ROLES_TEAM;
    SharedPlayer *player = &s_players[0];
    for (int other = 9; other <= 11; ++other) {
        player->hudMovers[other].state = 1;
    }
    Hud_FrameOpen();
    Player_DrawHeadsUpDisplay(player, &s_cameras[0]); /* the counts settle on those of the match */
    direct_close();
    mover_hold(player, turning->slot, -82.0f, 16.0f, 3); /* 3 waits, and the icon turns */
    player->scoreFrame = player->countFrame = player->squadFrame = 0;
    Game_AuthoredClockReset();
    for (int k = 0; k < end * builds; ++k) {
        Game_AuthoredClockAdvance(GAME_AUTHORED_SECONDS / builds);
        Game_AuthoredFrameNote(Game_AuthoredClockTake());
        Hud_RecordClear();
        Hud_FrameOpen();
        Player_DrawHeadsUpDisplay(player, &s_cameras[0]);
        direct_close();
        const HudRecord *icon = NULL;
        for (size_t i = 0; i < g_hudRecording.count; ++i) {
            if (g_hudRecording.records[i].kind == HUD_RECORD_IMAGE && g_hudRecording.records[i].resource == turning->resource) {
                icon = &g_hudRecording.records[i];
            }
        }
        Test_Check(icon != NULL && icon->play.rate == 1.0f, "a turning icon plays its set");
        R_Material material = {0};
        R_MaterialPlay(&material, &icon->play);
        for (int part = 0; part <= 2; ++part) {
            const double alpha = part / 2.0;
            const R_MaterialImages shown = R_MaterialShown(&material, (float)Game_AuthoredPassed(alpha));
            const double place = (k + alpha) / builds;
            const double turned = (double)shown.texture + (double)shown.share;
            const double off = fmod(turned - place + end, HUD_RESOURCE_ENTRIES);
            Test_Check(off < 2e-3 || off > HUD_RESOURCE_ENTRIES - 2e-3, "each picture turns an icon as far as the last");
            Test_Check(shown.share < 1e-3f || shown.next_texture == (shown.texture + 1u) % HUD_RESOURCE_ENTRIES,
                       "an icon fades into the picture that follows");
        }
    }
    Test_Check(player->hudMovers[turning->slot].state == 1, "the icon comes to rest");
    Game_AuthoredClockReset();
}

static void check_counters(void) {
    check_shared_counts();
    R_ModelTextureInterpSet(true);
    static const Icon icons[] = {
        {9, ROLES_NONE, 506}, {9, ROLES_TEAM, 516}, {10, ROLES_FRAG_TAG, 509}, {11, ROLES_CAPTURE_THE_FLAG, 513}};
    for (int builds = 1; builds <= 4; builds *= 2) {
        for (size_t i = 0; i < sizeof icons / sizeof icons[0]; ++i) {
            icon_fade(&icons[i], builds);
        }
    }
    R_ModelTextureInterpSet(false);
    for (int slot = 9; slot <= 11; ++slot) {
        const int turn = icon_turn(slot, 1);
        Test_Check(turn == 4 * HUD_RESOURCE_ENTRIES, "an icon shows each of its pictures for four frames");
        for (int builds = 2; builds <= 8; builds *= 2) {
            Test_Check(icon_turn(slot, builds) == turn, "an icon turns for the same time at every build rate");
        }
    }

    const Run run = {480, 360, 480, 360, 1, 60, 1};
    reset(&run, 0xA5);
    seat_players(&run);
    for (int frame = 0; frame < 3; ++frame) {
        Hud_FrameOpen();
        OnScreen_DrawStatusBars(&g_gameSession.hud);
        direct_close();
    }
    Test_Check(g_gameSession.hud.bars[0].mover.handle == 24 &&
                   g_gameSession.hud.bars[1].mover.handle == 78,
               "a gauge walks up by eight and down by four each frame");
    for (int frame = 0; frame < 20; ++frame) {
        Hud_FrameOpen();
        OnScreen_DrawStatusBars(&g_gameSession.hud);
        direct_close();
    }
    Test_Check(g_gameSession.hud.bars[0].mover.handle == 100 &&
                   g_gameSession.hud.bars[1].mover.handle == 30,
               "a gauge stops at its target");

    /* The clock: one view carries it at the top, a split screen across the middle. */
    for (int views = 1; views <= 4; ++views) {
        const Run split = {480, 360, 480, 360, views, 60, 1};
        reset(&split, 0xA5);
        seat_players(&split);
        g_gameSettings.counters.timeLimit = 1500.0f;
        Hud_FrameOpen();
        Player_DrawMatchCountdown(NULL, &s_cameras[0]);
        direct_close();
        Test_Check(count_kind(HUD_RECORD_IMAGE) == 3 && count_kind(HUD_RECORD_TEXT) == 1,
                   "one minute digit, two second digits and the colon");
        Test_Check(near_to(nth(HUD_RECORD_IMAGE, 0)->box[1], views == 1 ? 20.0f : 175.0f),
                   "the clock stands on its row");
    }

    /* The hurt flash fades by 12 a frame from 5 for each point lost, and never draws once clear. */
    reset(&run, 0xA5);
    seat_players(&run);
    Hud_FrameOpen();
    Player_DrawHeadsUpDisplay(&s_players[0], &s_cameras[0]);
    direct_close();
    s_players[0].health -= 30 * 256;
    float expected = 150.0f;
    for (int frame = 0; frame < 16; ++frame) {
        Hud_FrameOpen();
        Player_DrawHeadsUpDisplay(&s_players[0], &s_cameras[0]);
        direct_close();
        expected = expected > 12.0f ? expected - 12.0f : 0.0f;
        Test_Check(near_to(s_players[0].hudMovers[12].fade, expected),
                   "the flash fades by twelve a frame");
    }
    Test_Check(s_players[0].hudMovers[12].state == 0, "a clear flash stops");
}

static void check_split(void) {
    static const uint32_t targets[][2] = {{20000, 10984}, {1337, 777}, {640, 480}};
    static const int grids[][2] = {{480, 360}, {284, 222}};
    for (size_t t = 0; t < 3; ++t) {
        for (size_t g = 0; g < 2; ++g) {
            for (int views = 1; views <= 4; ++views) {
                const Run run = {targets[t][0], targets[t][1], grids[g][0], grids[g][1], views, 60,
                                 FRAMES};
                (void)run_match(&run, 0xA5);
                Test_Check(g_hudRecording.total == g_hudRecording.count,
                           "the whole frame is recorded");
                const float sx = (float)run.width / (float)run.gridWidth,
                            sy = (float)run.height / (float)run.gridHeight;
                bool seen[PLAYERS] = {false};
                size_t inside = 0, outside = 0;
                float width = 0.0f, height = 0.0f;
                for (size_t i = 0; i < g_hudRecording.count; ++i) {
                    const HudRecord *r = &g_hudRecording.records[i];
                    Test_Check(isfinite(r->box[0]) && isfinite(r->box[1]) && isfinite(r->box[2]) &&
                                   isfinite(r->box[3]),
                               "every draw is finite");
                    if (r->kind == HUD_RECORD_PASS) {
                        width = r->box[2];
                        height = r->box[3];
                        if (views > 1 && near_to(r->box[0], s_rects[r->player].left * sx) &&
                            near_to(r->box[1], s_rects[r->player].top * sy) &&
                            near_to(width, s_rects[r->player].width * sx) &&
                            near_to(height, s_rects[r->player].height * sy)) {
                            seen[r->player] = true;
                        }
                    } else if (r->kind == HUD_RECORD_IMAGE) {
                        const float cx = (r->box[0] + r->box[2]) * 0.5f,
                                    cy = (r->box[1] + r->box[3]) * 0.5f;
                        if (cx >= 0.0f && cx <= width && cy >= 0.0f && cy <= height) {
                            ++inside;
                        } else if (r->resource != 4 && (r->resource < 3050 || r->resource > 3052)) {
                            /* The ammo counters and their digits slide in from outside the view. */
                            (void)fprintf(stderr, "%ux%u %d views: resource %d at %f %f of %f %f\n",
                                          run.width, run.height, views, r->resource, (double)cx,
                                          (double)cy, (double)width, (double)height);
                            ++outside;
                        }
                    }
                }
                for (int v = 0; views > 1 && v < views; ++v) {
                    Test_Check(seen[v], "each player draws in a pass over its own rectangle");
                }
                Test_Check(inside > (size_t)views * 8u && outside == 0,
                           "the HUD stays in its view");
            }
        }
    }
}

/** The part of the spare rows of a tall pane that lies above a draw: none, half or all of them. */
static float spare_above(const HudRecord *flat, float rows) {
    static const int centred[] = {507, 521, 700, 751, 752, 756};
    for (size_t i = 0; i < sizeof centred / sizeof *centred; ++i) {
        if (flat->resource == centred[i]) {
            return 0.5f;
        }
    }
    const bool sized = flat->kind == HUD_RECORD_IMAGE || flat->kind == HUD_RECORD_FILL;
    const float middle = (sized ? (flat->box[1] + flat->box[3]) * 0.5f : flat->box[1]) / rows;
    /* The tiles of a flash corner have no resource. In the centred layout they stay about the middle. */
    if (flat->kind == HUD_RECORD_IMAGE && flat->resource == -1 && g_hudOption == 0) {
        return 0.5f;
    }
    return middle < 0.45f ? 0.0f : middle > 0.55f ? 1.0f : 0.5f;
}

/** A tall portrait frame draws the match HUD of a 4:3 frame of its width, pixel for pixel, with the counters of the top
 * and of the bottom at the edges of the pane and not of a 4:3 band across its middle. */
static void check_portrait(void) {
    static HudRecording flat;
    static const uint32_t targets[][2] = {{895, 1732}, {419, 1999}, {1080, 2340}};
    static const int seats[] = {1, 2, 4};
    for (size_t t = 0; t < 3; ++t) {
        for (size_t s = 0; s < 3; ++s) {
            for (g_hudOption = 0; g_hudOption < 2; ++g_hudOption) {
                const uint32_t width = targets[t][0] / 4u * 4u;
                const Run wide = {width, width / 4u * 3u, 480, 360, seats[s], 60, 4};
                const Run tall = {width, targets[t][1], 480, 360, seats[s], 60, 4};
                (void)run_match(&wide, 0xA5);
                flat = g_hudRecording;
                (void)run_match(&tall, 0xA5);
                Test_Check(flat.total == flat.count && g_hudRecording.count == flat.count,
                           "both frames draw the same elements");
                float flat_rows = 0.0f, tall_rows = 0.0f;
                size_t at_top = 0, at_bottom = 0;
                for (size_t i = 0; i < flat.count; ++i) {
                    const HudRecord *a = &flat.records[i], *b = &g_hudRecording.records[i];
                    Test_Check(a->kind == b->kind && a->resource == b->resource, "the elements keep their order");
                    if (a->kind == HUD_RECORD_PASS) {
                        flat_rows = a->box[3];
                        tall_rows = b->box[3];
                        Test_Check(near_to(tall_rows / (float)tall.height, flat_rows / (float)wide.height),
                                   "a HUD pass covers its whole pane");
                        continue;
                    }
                    if (a->kind == HUD_RECORD_DEPTH) {
                        continue;
                    }
                    const float above = spare_above(a, flat_rows) * (tall_rows - flat_rows);
                    const bool sized = a->kind != HUD_RECORD_TEXT;
                    if (fabsf(a->box[1] + above - b->box[1]) > 0.05f) {
                        (void)fprintf(stderr, "%ux%u %d views: kind %d resource %d row %f of %f is on %f of %f\n",
                                      tall.width, tall.height, tall.views, (int)a->kind, a->resource,
                                      (double)a->box[1], (double)flat_rows, (double)b->box[1], (double)tall_rows);
                    }
                    Test_Check(fabsf(a->box[0] - b->box[0]) <= 0.05f && fabsf(a->box[2] - b->box[2]) <= 0.05f &&
                                   fabsf(a->box[1] + above - b->box[1]) <= 0.05f &&
                                   fabsf(a->box[3] + (sized ? above : 0.0f) - b->box[3]) <= 0.05f,
                               "an element keeps its size and its distance from its own edge");
                    at_top += a->resource == 506;
                    at_bottom += a->resource >= 3050 && a->resource <= 3052 && above > 0.0f;
                }
                Test_Check(at_top >= (size_t)tall.views && at_bottom > 0,
                           "the kills stand at the top and the ammo at the bottom");
            }
        }
    }
    g_hudOption = 0;

    /* A marker over the world stands on the row of the picture its point projects to, in one tall view and in a pane. */
    for (int views = 1; views <= 4; views += 3) {
        const Run run = {480, 1440, 480, 360, views, 60, 1};
        reset(&run, 0xA5);
        g_gameSettings.local = 1;
        CVector3 point = {0.0f, 0.5f, 0.0f};
        Hud_FrameOpen();
        Hud_PanelBegin(views, 0, s_rects[0].left, s_rects[0].top, s_rects[0].width, s_rects[0].height);
        Playerai_DrawProjectedAimIcon(&s_cameras[0], &point, 100, 3.0f, 16.0f, 1.0f);
        Hud_PanelEnd(views);
        direct_close();
        Test_Check(count_kind(HUD_RECORD_IMAGE) == 1 &&
                       near_to(nth(HUD_RECORD_IMAGE, 0)->box[1] + 15.0f, s_rects[0].height * 4.0f * 0.25f),
                   "a marker in a tall view stands on its point");
    }
}

/** Draws the borders of every view of a split screen and counts the lines, each checked to lie on the edge two views
 * share and along the whole of it. */
static void border_lines(const Run *run, const SplitCombo *combo, size_t *level, size_t *upright) {
    const SplitGrid grid = {(float)run->gridWidth, (float)run->gridHeight};
    const float sx = (float)run->width / grid.width, sy = (float)run->height / grid.height;
    *level = *upright = 0;
    reset(run, 0xA5);
    Split_ComboRects(combo, &grid, s_rects);
    Hud_FrameOpen();
    for (int v = 0; v < run->views; ++v) {
        const Com_ViewRect *pane = &s_rects[v];
        s_cameras[v].viewLeft = pane->left;
        s_cameras[v].viewTop = pane->top;
        s_cameras[v].viewWidth = pane->width;
        s_cameras[v].viewHeight = pane->height;
        const size_t before = g_hudRecording.count;
        Hud_PanelBegin(run->views, v, pane->left, pane->top, pane->width, pane->height);
        Camera_DrawViewportBorder(&s_cameras[v]);
        Hud_PanelEnd(run->views);
        const float w = pane->width * sx, h = pane->height * sy;
        for (size_t i = before; i < g_hudRecording.count; ++i) {
            const HudRecord *line = &g_hudRecording.records[i];
            if (line->kind != HUD_RECORD_FILL) {
                continue;
            }
            const float x0 = line->box[0], y0 = line->box[1], x1 = line->box[2], y1 = line->box[3];
            const bool whole_width = near_to(x0 + 1.0f, 1.0f) && near_to(x1, w);
            const bool whole_height = near_to(y0 + 1.0f, 1.0f) && near_to(y1, h);
            if (whole_width && near_to(y1 - y0, sy)) {
                Test_Check(near_to(y0 + 1.0f, 1.0f) || near_to(y1, h), "a level divider lies on an edge of its pane");
                ++*level;
            } else {
                Test_Check(whole_height, "an upright divider runs the whole height of its pane");
                Test_Check(near_to(x0 + 1.0f, 1.0f) || near_to(x0, w - sx), "it lies on an edge of its pane");
                ++*upright;
            }
        }
    }
    direct_close();
}

/** Only an edge two views share has a divider: none for one view, no level line for two side by side. */
static void check_dividers(void) {
    static const uint32_t targets[][2] = {{895, 1732}, {419, 1999}, {1080, 2340}, {1920, 1080}, {640, 480}};
    static const struct {
        int combo;
        size_t level, upright;
    } rows[] = {{0, 0, 0}, {1, 0, 2}, {2, 2, 0}, {6, 4, 4}};
    for (size_t t = 0; t < 5; ++t) {
        for (int g = 0; g < 3; ++g) {
            static const int grids[][2] = {{480, 360}, {284, 222}, {640, 456}};
            for (size_t c = 0; c < sizeof rows / sizeof *rows; ++c) {
                const SplitCombo *combo = &split_combos[rows[c].combo];
                const Run run = {targets[t][0], targets[t][1], grids[g][0], grids[g][1], combo->views, 60, 1};
                size_t level = 0, upright = 0;
                border_lines(&run, combo, &level, &upright);
                if (level != rows[c].level || upright != rows[c].upright) {
                    (void)fprintf(stderr, "%ux%u %s: %zu level and %zu upright lines\n", run.width, run.height,
                                  combo->name, level, upright);
                }
                Test_Check(level == rows[c].level && upright == rows[c].upright, "only a shared edge is drawn");
            }
        }
    }
}

static void check_matrix(void) {
    static const uint32_t targets[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const int rates[] = {37, 60, 144, 984};
    static uint64_t seen[4 * 4 * 4];
    size_t n = 0;
    for (size_t t = 0; t < 4; ++t) {
        for (size_t r = 0; r < 4; ++r) {
            for (int views = 1; views <= 4; ++views) {
                const Run run = {targets[t][0], targets[t][1], 480, 360, views, rates[r], FRAMES};
                const uint64_t first = run_match(&run, 0xA5);
                Test_Check(g_hudRecording.total > (size_t)views * FRAMES * 10u,
                           "the match draws its HUD");
                const uint64_t second = run_match(&run, 0x5A);
                if (first != second) {
                    (void)fprintf(stderr, "%ux%u %d Hz %d views: %016llx %016llx\n", run.width,
                                  run.height, run.rate, views, (unsigned long long)first,
                                  (unsigned long long)second);
                }
                Test_Check(first == second, "a match does not depend on the poison");
                for (size_t i = 0; i < n; ++i) {
                    Test_Check(seen[i] != first, "other inputs record other draws");
                }
                seen[n++] = first;
            }
        }
    }
}

/** Draws the HUD of one player of a room of a run. Gives the digit of its falls counter, which is drawn right before the skull, or
 * nullptr when the view has no counter. */
static const HudRecord *falls_drawn(int seat) {
    enum { SKULL = 502, VIEWS = 2 };
    Hud_RecordClear();
    Hud_FrameOpen();
    Hud_PanelBegin(VIEWS, seat, s_rects[seat].left, s_rects[seat].top, s_rects[seat].width, s_rects[seat].height);
    Player_DrawHeadsUpDisplay(&s_players[seat], &s_cameras[seat]);
    Hud_PanelEnd(VIEWS);
    direct_close();
    for (size_t i = 1; i < g_hudRecording.count; ++i) {
        if (g_hudRecording.records[i].kind == HUD_RECORD_IMAGE && g_hudRecording.records[i].resource == SKULL) {
            return &g_hudRecording.records[i - 1];
        }
    }
    return nullptr;
}

/** Whether two draws show the same digit. */
static bool same_digit(const HudRecord *a, const HudRecord *b) {
    return a->resource == b->resource && a->entry == b->entry && a->uv[0] == b->uv[0] && a->uv[1] == b->uv[1] &&
           a->uv[2] == b->uv[2] && a->uv[3] == b->uv[3];
}

/** A boss room of a run counts the falls of the people. The view of their partner shows that count, and a bot of no side none. */
static void check_watched_falls(void) {
    enum { PERSON, PARTNER };
    enum { FALLS_LEFT = 4 };
    const Run run = {640, 480, 480, 360, 2, 60, 1};
    CPlayerPool *const pool = &g_gameSession.menu[0];
    reset(&run, 0xA5);
    seat_players(&run);
    Test_Roles(ROLES_NONE);
    g_gameSettings.controllerMode = FALLS_MODE_RUN;
    pool->m_Players = s_players;
    pool->count = 2;
    s_records[PERSON].enabled = s_records[PARTNER].enabled = 1;
    s_records[PARTNER].locked = s_records[PARTNER].watched = 1;
    s_records[PARTNER].partner = PARTNER_CHOSEN;
    s_players[PARTNER].computerControlled = 1;
    s_players[PERSON].laps = FALLS_LEFT;
    /* The counter is as clear as the score, which a match starts in full. */
    s_players[PERSON].hudMovers[9].fade = s_players[PARTNER].hudMovers[9].fade = 255.0f;

    const HudRecord *shown = falls_drawn(PERSON);
    Test_Check(shown != nullptr, "the view of a person shows the falls");
    const HudRecord person = *shown;
    shown = falls_drawn(PARTNER);
    Test_Check(shown != nullptr && same_digit(shown, &person), "the view of its partner shows the same falls");
    Trial_TakeFall(pool, &s_players[PERSON]);
    shown = falls_drawn(PARTNER);
    Test_Check(shown != nullptr && !same_digit(shown, &person), "a fall of the person moves the counter of the partner");

    s_records[PARTNER].partner = PARTNER_NONE;
    Test_Check(falls_drawn(PARTNER) == nullptr, "a watched bot of the other side has no falls to count");
    g_gameSettings.controllerMode = FALLS_MODE_TRIAL;
    Test_Check(falls_drawn(PERSON) != nullptr && falls_drawn(PARTNER) == nullptr, "nor has a bot in a Trial of one player");
    g_gameSettings.controllerMode = 0;
    Test_Check(falls_drawn(PERSON) == nullptr, "a plain match counts no falls");
}

/** Counts the names in the view of one of two players. */
static size_t names_in_view(int seat) {
    Hud_RecordClear();
    Hud_FrameOpen();
    Hud_PanelBegin(2, seat, s_rects[seat].left, s_rects[seat].top, s_rects[seat].width, s_rects[seat].height);
    Player_DrawHeadsUpDisplay(&s_players[seat], &s_cameras[seat]);
    Hud_PanelEnd(2);
    direct_close();
    return ticker_names(0);
}

/** The bot partner of a two player Trial kills a bot. Its view names the fallen at once, as the view of a person who kills does. */
static void check_partner_kill(int mode, int killer) {
    enum { PERSON, PARTNER, FOE };
    const Run run = {640, 480, 480, 360, 2, 60, 1};
    reset(&run, 0xA5);
    seat_players(&run);
    Test_Roles(ROLES_NONE);
    g_gameSettings.controllerMode = (u8)mode;
    s_records[PERSON].enabled = s_records[PARTNER].enabled = s_records[FOE].enabled = 1;
    s_records[PARTNER].locked = s_records[PARTNER].watched = s_records[FOE].locked = 1;
    s_records[PARTNER].partner = PARTNER_CHOSEN;
    s_players[PARTNER].computerControlled = 1;
    memcpy(s_records[FOE].name, "FOE", sizeof "FOE");
    s_players[FOE].record = &s_records[FOE];
    for (int seat = PERSON; seat <= PARTNER; ++seat) {
        /* The score rests on its number, which forgets the names before. */
        s_players[seat].hudMovers[9].state = 1;
        s_players[seat].hudMovers[9].handle = Seat_SideFrags(&s_records[seat]);
        Test_Check(names_in_view(seat) == 0, "a view at rest names nobody");
    }
    s_players[killer].killHistoryIndex = 1;
    s_players[killer].killHistory[1] = &s_players[FOE];
    s_players[killer].killHistoryTimers[1] = 0xFF;
    G_MatchFall(&s_records[FOE], &s_records[killer]);
    Test_Check(names_in_view(killer) == 1, "the view of the killer names the fallen");
    Test_Check(names_in_view(1 - killer) == 0, "and the other view does not");
}

/** Bots that are seen from their own views get every draw that people get, bit for bit, in a match of one to four views: the
 * score, the ticker of names, the second counter, the icons, the gauges and the hurt flash. */
static void check_watched(void) {
    for (int views = 1; views <= 4; ++views) {
        const Run run = {640, 480, 480, 360, views, 60, FRAMES};
        s_watched_bots = false;
        const uint64_t people = run_match(&run, 0xA5);
        const size_t draws = g_hudRecording.count;
        Test_Check(ticker_names(0) > 0, "the people see the names of the fallen");
        s_watched_bots = true;
        const uint64_t bots = run_match(&run, 0xA5);
        Test_Check(ticker_names(0) > 0, "the watched bots see the names of the fallen");
        Test_Check(g_hudRecording.count == draws && bots == people, "a watched bot has the HUD of a person");
        s_watched_bots = false;
    }
    check_watched_falls();
    for (int killer = 0; killer < 2; ++killer) {
        check_partner_kill(PARTNER_MODE_TWO_PLAYER, killer);
        check_partner_kill(PARTNER_MODE_RUN, killer);
    }
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } sections[] = {{"grids", check_grids},       {"markers", check_markers},
                    {"killfeed", check_killfeed}, {"counters", check_counters},
                    {"split", check_split},       {"portrait", check_portrait},
                    {"dividers", check_dividers}, {"matrix", check_matrix},
                    {"watched", check_watched}};
    for (size_t i = 0; argc == 2 && i < sizeof sections / sizeof *sections; ++i) {
        if (strcmp(argv[1], sections[i].name) == 0) {
            sections[i].run();
            return 0;
        }
    }
    (void)fprintf(stderr, "usage: %s grids|markers|killfeed|counters|split|portrait|dividers|matrix|watched\n",
                  argc > 0 ? argv[0] : "test");
    return 1;
}
