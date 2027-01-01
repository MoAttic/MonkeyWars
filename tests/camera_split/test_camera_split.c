/* Split screen viewport geometry of the real Camera_UpdateViewportLayoutAndBounds, on native pointers. Three players
 * take the top left and top right panels and the third follows the 3 PLAYER LAYOUT option: LEFT (the bottom left
 * quadrant, as on the cartridge), CENTER or RIGHT on the bottom half, whichever slots the players hold. One, two and four
 * players keep the same layout whatever the option. */
#include <assert.h>
#include <math.h>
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
#include "qcommon/com_format.h"
#include "qcommon/com_split.h"
#include "../split_combos.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"

extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);

enum { ARENA_VIEWS = 257 };

static struct {
    struct ScreenMessageOwner state;
    GameplayCamera cams[ARENA_VIEWS];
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

/* The real engine and cvar table: g_threePlayerLayout is a Com_SplitPlacement. */
static MoTechEngine *engine;
static void set_three_player_layout(int placement) {
    static const char *const values[COM_SPLIT_PLACE_COUNT] = {"0", "1", "2"};
    if (motech_cvar_set(motech_engine_cvars(engine), "g_threePlayerLayout", values[placement]) != MOTECH_OK) {
        (void)printf("FAIL: g_threePlayerLayout refused\n");
        failures++;
    }
}
#define EXPECT(cond, ...) do { if (!(cond)) { failures++; (void)printf("FAIL line %d: ", __LINE__); (void)printf(__VA_ARGS__); (void)printf("\n"); } } while (0)

typedef struct Rect { float left, top, width, height; } Rect;

static void read_rects(int count, Rect *out) {
    for (int i = 0; i < count; i++) {
        out[i].left = arena.cams[i].viewLeft;
        out[i].top = arena.cams[i].viewTop;
        out[i].width = arena.cams[i].viewWidth;
        out[i].height = arena.cams[i].viewHeight;
    }
}

static void layout(int count, const int *enabled, int transition, int twoPlayerPref, Rect *out) {
    int i;
    memset(&arena, 0, sizeof arena);
    g_cameraShakeEffectList = 0;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (i = 0; i < 4; i++) g_gameSettings.playerSettings[i].enabled = enabled ? (u8)enabled[i] : 0;
    g_gameSettings.counters.transitionActive = transition;
    /* g_twoPlayerLayout is the one store of the choice: 0 side by side columns, 1 stacked rows. */
    if (motech_cvar_set(motech_engine_cvars(engine), "g_twoPlayerLayout", twoPlayerPref ? "0" : "1") != MOTECH_OK) {
        (void)printf("FAIL: g_twoPlayerLayout refused\n");
        failures++;
    }
    arena.state.active.count = count;
    SET_LINK(arena.state.active.head, &arena.cams[0]);
    for (i = 0; i + 1 < count; i++) SET_LINK(arena.cams[i].next, &arena.cams[i + 1]);
    Camera_UpdateViewportLayoutAndBounds(&arena.state);
    read_rects(count, out);
}

static void expect_rect(const char *what, Rect got, float left, float top, float width, float height) {
    EXPECT(got.left == left && got.top == top && got.width == width && got.height == height,
           "%s is %g,%g %gx%g, want %g,%g %gx%g", what, got.left, got.top, got.width, got.height, left, top, width, height);
}

static int same_rect(Rect a, Rect b) {
    return a.left == b.left && a.top == b.top && a.width == b.width && a.height == b.height;
}

/* Inset area 312 x 228 at 4,6: halves are 156 x 114, the bottom row starts at 120. The third view starts at 4 on the
 * left, 82 in the centre and 160 on the right. */
static const float k_third_left[COM_SPLIT_PLACE_COUNT] = {4.0f, 82.0f, 160.0f};
static const char *const k_place_names[COM_SPLIT_PLACE_COUNT] = {"left", "center", "right"};

static void three_players(int placement, const int *enabled, int transition, const char *name) {
    Rect r[3];
    char label[96];
    layout(3, enabled, transition, 0, r);
    Com_Text(label, sizeof label, "%s %s player 1", k_place_names[placement], name);
    expect_rect(label, r[0], 4, 6, 156, 114);
    Com_Text(label, sizeof label, "%s %s player 2", k_place_names[placement], name);
    expect_rect(label, r[1], 160, 6, 156, 114);
    Com_Text(label, sizeof label, "%s %s player 3", k_place_names[placement], name);
    expect_rect(label, r[2], k_third_left[placement], 120, 156, 114);
}

static const int k_combos[4][4] = { {1, 1, 1, 0}, {1, 1, 0, 1}, {1, 0, 1, 1}, {0, 1, 1, 1} };
static const char *const k_combo_names[4] = { "slots 0 1 2", "slots 0 1 3", "slots 0 2 3", "slots 1 2 3" };

static void test_three_players_for_every_slot_combination(void) {
    for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; placement++) {
        set_three_player_layout(placement);
        for (int i = 0; i < 4; i++) three_players(placement, k_combos[i], 0, k_combo_names[i]);
        three_players(placement, k_combos[3], 1, "framing transition");
    }
}

/* The option changes only a short last row. */
static void test_other_counts_ignore_the_option(void) {
    Rect left[4], other[4];
    for (int count = 1; count <= 4; count++) {
        if (count == 3) continue;
        set_three_player_layout(COM_SPLIT_PLACE_LEFT);
        layout(count, 0, 0, 0, left);
        for (int placement = 1; placement < COM_SPLIT_PLACE_COUNT; placement++) {
            set_three_player_layout(placement);
            layout(count, 0, 0, 0, other);
            for (int i = 0; i < count; i++)
                EXPECT(same_rect(left[i], other[i]), "%d players: view %d moved with the 3 PLAYER LAYOUT option", count, i + 1);
        }
    }
}

/* Five views on a 3 by 2 grid leave one cell of the last row empty, which the placement shares out the same way. */
static void test_five_views_place_their_short_row(void) {
    Rect r[5];
    for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; placement++) {
        const float shift = 52.0f * (float)placement;
        set_three_player_layout(placement);
        layout(5, 0, 0, 1, r);
        expect_rect("five views, top left", r[0], 4, 6, 104, 114);
        expect_rect("five views, top middle", r[1], 108, 6, 104, 114);
        expect_rect("five views, top right", r[2], 212, 6, 104, 114);
        expect_rect("five views, bottom first", r[3], 4 + shift, 120, 104, 114);
        expect_rect("five views, bottom second", r[4], 108 + shift, 120, 104, 114);
    }
}

static int near_to(float a, float b) {
    return fabsf(a - b) <= 0.01f;
}

static void expect_near(const char *what, Rect got, Rect want) {
    EXPECT(near_to(got.left, want.left) && near_to(got.top, want.top) && near_to(got.width, want.width) &&
               near_to(got.height, want.height),
           "%s is %g,%g %gx%g, want %g,%g %gx%g", what, got.left, got.top, got.width, got.height, want.left, want.top,
           want.width, want.height);
}

/* Extreme and uneven reference sizes. A wide one cuts into quadrants, a tall one stacks the views in one column, where
 * every placement is the same. */
static void test_three_players_at_dynamic_sizes(void) {
    Rect r[3];
    for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; f++) {
        const SplitFrame *frame = &split_dynamic_frames[f];
        const int tall = frame->height > frame->width;
        const float wide_w = (frame->width - 8.0f) * 0.5f, wide_h = (frame->height - 12.0f) * 0.5f;
        const float tall_w = frame->width - 8.0f, tall_h = (frame->height - 12.0f) / 3.0f;
        g_hudReferenceViewportWidth = (s32)frame->width;
        g_hudReferenceViewportHeight = (s32)frame->height;
        for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; placement++) {
            set_three_player_layout(placement);
            layout(3, 0, 0, 0, r);
            if (tall) {
                for (int i = 0; i < 3; i++)
                    expect_near(frame->name, r[i], (Rect){4.0f, 6.0f + (float)i * tall_h, tall_w, tall_h});
            } else {
                expect_near(frame->name, r[0], (Rect){4.0f, 6.0f, wide_w, wide_h});
                expect_near(frame->name, r[1], (Rect){4.0f + wide_w, 6.0f, wide_w, wide_h});
                expect_near(frame->name, r[2],
                            (Rect){4.0f + (float)placement * wide_w * 0.5f, 6.0f + wide_h, wide_w, wide_h});
            }
        }
    }
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
}

/* One second of frames at each rate keeps every panel still, and a change of the option moves the third view on the next
 * frame. */
static void test_three_players_at_frame_rates(void) {
    Rect first[3], next[3];
    for (size_t rate = 0; rate < sizeof split_rates / sizeof *split_rates; rate++) {
        for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; placement++) {
            const int changed = (placement + 1) % COM_SPLIT_PLACE_COUNT;
            int moved = 0;
            set_three_player_layout(placement);
            layout(3, 0, 0, 0, first);
            for (int frame = 1; frame < split_rates[rate]; frame++) {
                Camera_UpdateViewportLayoutAndBounds(&arena.state);
                read_rects(3, next);
                for (int i = 0; i < 3; i++) moved += !same_rect(first[i], next[i]);
            }
            EXPECT(moved == 0, "%d Hz %s: %d panels moved between frames", split_rates[rate], k_place_names[placement], moved);
            set_three_player_layout(changed);
            Camera_UpdateViewportLayoutAndBounds(&arena.state);
            read_rects(3, next);
            expect_rect("the changed option", next[2], k_third_left[changed], 120, 156, 114);
        }
    }
}

/* One and two views at the extreme sizes: one keeps the whole frame, two cut the inset area in the direction the option
 * names whatever the shape of the frame. */
static void test_fewer_players_at_dynamic_sizes(void) {
    Rect r[2];
    for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; f++) {
        const SplitFrame *frame = &split_dynamic_frames[f];
        const float wide = frame->width - 8.0f, tall = frame->height - 12.0f;
        g_hudReferenceViewportWidth = (s32)frame->width;
        g_hudReferenceViewportHeight = (s32)frame->height;
        layout(1, 0, 0, 0, r);
        expect_near(frame->name, r[0], (Rect){0.0f, 0.0f, frame->width, frame->height});
        layout(2, 0, 0, 1, r);
        expect_near(frame->name, r[0], (Rect){4.0f, 6.0f, wide * 0.5f, tall});
        expect_near(frame->name, r[1], (Rect){4.0f + wide * 0.5f, 6.0f, wide * 0.5f, tall});
        layout(2, 0, 0, 0, r);
        expect_near(frame->name, r[0], (Rect){4.0f, 6.0f, wide, tall * 0.5f});
        expect_near(frame->name, r[1], (Rect){4.0f, 6.0f + tall * 0.5f, wide, tall * 0.5f});
    }
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
}

/* No player camera, or a damaged count below zero, leaves the rendering camera on the whole reference screen. */
static void test_no_views(void) {
    static const int counts[] = {0, -1};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; i++) {
        memset(&arena, 0, sizeof arena);
        arena.state.active.count = counts[i];
        Camera_UpdateViewportLayoutAndBounds(&arena.state);
        const GameplayCamera *whole = &arena.state.rendering;
        EXPECT(whole->viewLeft == 0 && whole->viewTop == 0 && whole->viewWidth == 320 && whole->viewHeight == 240,
               "%d views: the rendering camera lost the reference screen", counts[i]);
        EXPECT(arena.cams[0].viewWidth == 0, "%d views: a view off the list was written", counts[i]);
    }
}

/* A value the 3 PLAYER LAYOUT option cannot hold still leaves three views on one of its three places. */
static void test_hostile_placement_values(void) {
    static const char *const values[] = {"-1", "3", "2147483647", "-2147483648", "nan", "inf", ""};
    Rect r[3];
    for (size_t i = 0; i < sizeof values / sizeof *values; i++) {
        set_three_player_layout(COM_SPLIT_PLACE_LEFT);
        (void)motech_cvar_set(motech_engine_cvars(engine), "g_threePlayerLayout", values[i]);
        layout(3, 0, 0, 0, r);
        EXPECT(r[2].left == k_third_left[0] || r[2].left == k_third_left[1] || r[2].left == k_third_left[2],
               "\"%s\" put the third view at %g", values[i], r[2].left);
        EXPECT(r[2].top == 120 && r[2].width == 156 && r[2].height == 114, "\"%s\" resized the third view", values[i]);
    }
    set_three_player_layout(COM_SPLIT_PLACE_LEFT);
}

/* Views have no most: each of 65 and of 257 takes a part of the screen of its own. */
static void test_many_views(void) {
    static const int counts[] = {65, 257};
    static Rect r[ARENA_VIEWS];
    g_hudReferenceViewportWidth = 3840;
    g_hudReferenceViewportHeight = 2160;
    for (size_t c = 0; c < sizeof counts / sizeof *counts; c++) {
        const int count = counts[c];
        int outside = 0, covered = 0;
        layout(count, 0, 0, 0, r);
        for (int i = 0; i < count; i++) {
            outside += !(r[i].width > 0 && r[i].height > 0 && r[i].left >= 0 && r[i].top >= 0 &&
                         r[i].left + r[i].width <= 3840.5f && r[i].top + r[i].height <= 2160.5f);
            for (int o = 0; o < i; o++)
                covered += r[i].left + 0.5f < r[o].left + r[o].width && r[o].left + 0.5f < r[i].left + r[i].width &&
                           r[i].top + 0.5f < r[o].top + r[o].height && r[o].top + 0.5f < r[i].top + r[i].height;
        }
        EXPECT(outside == 0 && covered == 0, "%d views: %d leave the screen, %d pairs overlap", count, outside, covered);
    }
    g_hudReferenceViewportWidth = 320;
    g_hudReferenceViewportHeight = 240;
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
    test_other_counts_ignore_the_option();
    test_five_views_place_their_short_row();
    test_three_players_at_dynamic_sizes();
    test_three_players_at_frame_rates();
    test_one_player();
    test_two_players();
    test_two_players_on_the_small_grid();
    test_four_players();
    test_many_views();
    test_fewer_players_at_dynamic_sizes();
    test_no_views();
    test_hostile_placement_values();
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    if (failures) { (void)printf("%d failure(s)\n", failures); return 1; }
    (void)printf("camera split: ok\n");
    return 0;
}
