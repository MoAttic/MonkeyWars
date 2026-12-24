/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Split screen viewport geometry of the real Camera_UpdateViewportLayoutAndBounds, on native pointers. Three players follow the 3 PLAYER LAYOUT option: CENTRE keeps the first two enabled slots in the top
 * left and top right panels and centres the third on the bottom half; CLASSIC is the cartridge's layout, every enabled
 * slot in its own quadrant (the bottom right one empty for slots 0 1 2), or the views in order during a framing
 * transition. One, two and four players keep the cartridge's layout whatever the option. */
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "CINEMA/CINEMA.H"
#include "CAMERA/CAMERA.H"
#include "motech/engine.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"

extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);

static struct {
    struct ScreenMessageOwner state;
    GameplayCamera cams[4];
} arena;

#define SET_LINK(field, target) ((field) = (target))

/* The reference screen and the insets the layout works from (whole numbers keep every value exact). */
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
float g_cameraViewportTopInset = 6.0f;
float g_cameraViewportBottomInset = 6.0f;
float g_cameraViewportLeftInset = 4.0f;
float g_cameraViewportRightInset = 4.0f;
Shared_Game g_gameSettings;
int g_cameraShakeEffectList;
Box g_cameraClipBounds;
Box g_cameraVolumeBounds;
ViewFlags g_cameraRenderFlagState;
s32 g_defaultCameraSurfaceType;

u32 Weapon_UpdateShakeAxis(CShakeAxis *axis) { (void)axis; return 1; }
void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera) { (void)camera; }
void List_RemoveIntrusive(void *list, void *node) { (void)list; (void)node; }
void List_PrependIntrusive(void *list, void *node) { (void)list; (void)node; }
s32 Cinema_IsSequenceInWindow(void) { return 0; }
s32 Cinema_IsSequenceActive(void) { return 0; }
s32 Cinema_GetPlaybackPauseState(void) { return 0; }
static int failures;

/* The real engine and cvar table: g_threePlayerLayout is 0 for QUARTERS (the cartridge layout) and 1 for THIRDS (the
 * third view centred). The test sets the cvar before each layout. */
static MoTechEngine *engine;
static void set_three_player_layout(int thirds) {
    if (motech_cvar_set(motech_engine_cvars(engine), "g_threePlayerLayout", thirds ? "1" : "0") != MOTECH_OK) {
        printf("FAIL: g_threePlayerLayout refused\n");
        failures++;
    }
}
#define EXPECT(cond, ...) do { if (!(cond)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct Rect { float left, top, width, height; } Rect;

static void layout(int count, const int *enabled, int transition, int twoPlayerPref, Rect *out) {
    int i;
    memset(&arena, 0, sizeof arena);
    g_cameraShakeEffectList = 0;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (i = 0; i < 4; i++) g_gameSettings.playerSettings[i].enabled = enabled ? (u8)enabled[i] : 0;
    g_gameSettings.counters.transitionActive = transition;
    /* g_twoPlayerLayout is the one store of the choice: 0 side by side columns, 1 stacked rows. */
    if (motech_cvar_set(motech_engine_cvars(engine), "g_twoPlayerLayout", twoPlayerPref ? "0" : "1") != MOTECH_OK) {
        printf("FAIL: g_twoPlayerLayout refused\n");
        failures++;
    }
    arena.state.active.count = count;
    SET_LINK(arena.state.active.head, &arena.cams[0]);
    for (i = 0; i + 1 < count; i++) SET_LINK(arena.cams[i].next, &arena.cams[i + 1]);
    Camera_UpdateViewportLayoutAndBounds(&arena.state);
    for (i = 0; i < count; i++) {
        out[i].left = arena.cams[i].viewLeft;
        out[i].top = arena.cams[i].viewTop;
        out[i].width = arena.cams[i].viewWidth;
        out[i].height = arena.cams[i].viewHeight;
    }
}

static void expect_rect(const char *what, Rect got, float left, float top, float width, float height) {
    EXPECT(got.left == left && got.top == top && got.width == width && got.height == height,
           "%s is %g,%g %gx%g, want %g,%g %gx%g", what, got.left, got.top, got.width, got.height, left, top, width, height);
}

/* Inset area 312 x 228 at 4,6: halves are 156 x 114, the bottom row starts at 120, the centre starts at 82. */
static void three_players(const int *enabled, int transition, const char *name) {
    Rect r[3];
    char label[64];
    layout(3, enabled, transition, 0, r);
    snprintf(label, sizeof label, "%s player 1", name); expect_rect(label, r[0], 4, 6, 156, 114);
    snprintf(label, sizeof label, "%s player 2", name); expect_rect(label, r[1], 160, 6, 156, 114);
    snprintf(label, sizeof label, "%s player 3", name); expect_rect(label, r[2], 82, 120, 156, 114);
    /* The centred panel keeps equal gutters inside the inset area. */
    EXPECT(r[2].left - 4 == 316 - (r[2].left + r[2].width), "%s third panel gutters differ", name);
}

static const int k_combos[4][4] = { {1, 1, 1, 0}, {1, 1, 0, 1}, {1, 0, 1, 1}, {0, 1, 1, 1} };
static const char *const k_combo_names[4] = { "slots 0 1 2", "slots 0 1 3", "slots 0 2 3", "slots 1 2 3" };

static void test_three_players_for_every_slot_combination(void) {
    int i;
    set_three_player_layout(1);
    for (i = 0; i < 4; i++) three_players(k_combos[i], 0, k_combo_names[i]);
    three_players(k_combos[0], 1, "framing transition");
}

/* CLASSIC: each enabled slot keeps its own quadrant (top left 4,6; top right 160,6; bottom left 4,120; bottom right
 * 160,120), so one quadrant is left empty, whichever it is. */
static void test_three_players_classic(void) {
    static const float quadrant[4][2] = { {4, 6}, {160, 6}, {4, 120}, {160, 120} };
    Rect r[3];
    char label[80];
    int i, slot, view;
    set_three_player_layout(0);
    for (i = 0; i < 4; i++) {
        layout(3, k_combos[i], 0, 0, r);
        for (slot = 0, view = 0; slot < 4; slot++) {
            if (!k_combos[i][slot]) continue;
            snprintf(label, sizeof label, "classic %s view %d (slot %d)", k_combo_names[i], view + 1, slot);
            expect_rect(label, r[view], quadrant[slot][0], quadrant[slot][1], 156, 114);
            view++;
        }
    }
    /* The cartridge's own case: players 1 to 3 on slots 0 1 2 leave the bottom right quadrant empty. */
    layout(3, k_combos[0], 0, 0, r);
    EXPECT(r[2].left == 4 && r[2].top == 120, "classic third player sits bottom left, not centred");
    /* During a framing transition the views take the quadrants in order. */
    layout(3, k_combos[3], 1, 0, r);
    expect_rect("classic transition view 1", r[0], 4, 6, 156, 114);
    expect_rect("classic transition view 2", r[1], 160, 6, 156, 114);
    expect_rect("classic transition view 3", r[2], 4, 120, 156, 114);
    set_three_player_layout(1);
}

/* The option changes only the three player layout. */
static void test_other_counts_ignore_the_option(void) {
    Rect centre[4], classic[4];
    int count, i;
    for (count = 1; count <= 4; count++) {
        if (count == 3) continue;
        set_three_player_layout(1);
        layout(count, 0, 0, 0, centre);
        set_three_player_layout(0);
        layout(count, 0, 0, 0, classic);
        for (i = 0; i < count; i++)
            EXPECT(memcmp(&centre[i], &classic[i], sizeof centre[i]) == 0,
                   "%d players: view %d moved with the 3 PLAYER LAYOUT option", count, i + 1);
    }
    set_three_player_layout(1);
}

static void test_one_player(void) {
    Rect r[1];
    layout(1, 0, 0, 0, r);
    expect_rect("one player", r[0], 0, 0, 320, 240);
}

static void test_two_players(void) {
    Rect r[2];
    layout(2, 0, 0, 0, r);
    expect_rect("two players stacked, top", r[0], 4, 6, 312, 114);
    expect_rect("two players stacked, bottom", r[1], 4, 120, 312, 114);
    layout(2, 0, 0, 1, r);
    expect_rect("two players side by side, left", r[0], 4, 6, 156, 228);
    expect_rect("two players side by side, right", r[1], 160, 6, 156, 228);
}

/* The option decides on the game's own small grid too, 284 by 222 with no insets. It is not 4:3, so the shape of the
 * surface alone would always stack two views there. */
static void test_two_players_on_the_small_grid(void) {
    const float insets[4] = {g_cameraViewportLeftInset, g_cameraViewportTopInset, g_cameraViewportRightInset,
                             g_cameraViewportBottomInset};
    Rect r[2];
    g_hudReferenceViewportWidth = 284;
    g_hudReferenceViewportHeight = 222;
    g_cameraViewportLeftInset = g_cameraViewportTopInset = g_cameraViewportRightInset = g_cameraViewportBottomInset = 0.0f;
    layout(2, 0, 0, 1, r);
    expect_rect("small grid side by side, left", r[0], 0, 0, 142, 222);
    expect_rect("small grid side by side, right", r[1], 142, 0, 142, 222);
    layout(2, 0, 0, 0, r);
    expect_rect("small grid stacked, top", r[0], 0, 0, 284, 111);
    expect_rect("small grid stacked, bottom", r[1], 0, 111, 284, 111);
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
    g_cameraViewportLeftInset = insets[0];
    g_cameraViewportTopInset = insets[1];
    g_cameraViewportRightInset = insets[2];
    g_cameraViewportBottomInset = insets[3];
}

static void test_four_players(void) {
    Rect r[4];
    layout(4, 0, 0, 0, r);
    expect_rect("four players, top left", r[0], 4, 6, 156, 114);
    expect_rect("four players, top right", r[1], 160, 6, 156, 114);
    expect_rect("four players, bottom left", r[2], 4, 120, 156, 114);
    expect_rect("four players, bottom right", r[3], 160, 120, 156, 114);
}

int main(void) {
    engine = motech_engine_create(nullptr);
    assert(engine != nullptr);
    assert(Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK);
    Sys_EngineBind(engine);
    test_three_players_for_every_slot_combination();
    test_three_players_classic();
    test_other_counts_ignore_the_option();
    test_one_player();
    test_two_players();
    test_two_players_on_the_small_grid();
    test_four_players();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("camera split: ok\n");
    return 0;
}
