/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real weapon wheel draws in one player's view, in all six split screen combos on a 16:9 and a 4:3 frame. The draws are
 * recorded in place of the renderer. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/HUD_FIT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/TEAMMENU.H"
#include "qcommon/com_format.h"
#include "split_combos.h"

extern void TeamSelect_DrawWeaponIcons(CBarrel *menu, Item *items, s32 count, SharedPlayer *player);

enum { IMAGE_W = 64, IMAGE_H = 32, RECORDS = 16 };
/* The state the units read. */
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
struct Shared_Game g_gameSettings;
GameSession g_gameSession;
typedef struct Sprite {
    s32 id;
    f32 x, y, scaleX, scaleY;
} Sprite;

static Sprite s_sprites[RECORDS];
static int s_sprite_count;
static float s_square;

float Hud_TextAspectScale(void) { return s_square; }
int IsModeThirteen(void) { return 0; }
s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon) { (void)player; (void)weapon; return 1; }

void OnScreen_GetImageDimensions(s32 id, s32 frame, s32 *width, s32 *height) {
    (void)id;
    (void)frame;
    *width = IMAGE_W;
    *height = IMAGE_H;
}

void OnScreen_DrawSpriteResource(s32 id, s32 frame, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba) {
    (void)frame; (void)scaled; (void)rgba;
    Test_Check(s_sprite_count < RECORDS, "the recorder holds every sprite");
    s_sprites[s_sprite_count++] = (Sprite){id, x, y, scaleX, scaleY};
}

static void expect(bool holds, const char *what, const SplitCombo *combo, const SplitFrame *frame, int view) {
    char text[200];
    Com_Text(text, sizeof text, "%s: %s, %s, view %d", what, combo->name, frame->name, view + 1);
    Test_Check(holds, text);
}

static bool near_to(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

/** Draws four wheel icons in a view and checks their shape and their centre. */
static void check_wheel(const SplitCombo *combo, const SplitFrame *frame, int index, GameplayCamera *camera, float px, float py) {
    static SharedPlayer player;
    static CBarrel barrel;
    Item icons[4] = {{.slot = 0, .position = {0.0f, -0.6f, 0.0f}}, {.slot = 2, .position = {0.6f, 0.0f, 0.0f}},
                     {.slot = 4, .position = {0.0f, 0.6f, 0.0f}},  {.slot = 6, .position = {-0.6f, 0.0f, 0.0f}}};
    float sumX = 0.0f, sumY = 0.0f;
    for (int i = 0; i < 4; ++i) {
        icons[i].icon = 700 + i;
        icons[i].width = icons[i].height = 1.0f;
    }
    player.view = (void *)camera;
    barrel.m_Alpha = 1.0f;
    s_sprite_count = 0;
    TeamSelect_DrawWeaponIcons(&barrel, icons, 4, &player);
    expect(s_sprite_count == 4, "the wheel draws every icon", combo, frame, index);
    for (int i = 0; i < 4; ++i) {
        const float width = (float)IMAGE_W * s_sprites[i].scaleX * s_square, height = (float)IMAGE_H * s_sprites[i].scaleY;
        expect(near_to(width * px / (height * py), (float)IMAGE_W / (float)IMAGE_H, 0.1f), "a wheel icon keeps its shape", combo,
               frame, index);
        sumX += s_sprites[i].x + width * 0.5f;
        sumY += s_sprites[i].y + height * 0.5f;
    }
    expect(near_to(sumX * 0.25f, camera->viewLeft + camera->viewWidth * 0.5f, 0.05f) &&
               near_to(sumY * 0.25f, camera->viewTop + camera->viewHeight * 0.5f, 0.05f),
           "the wheel stands in the middle of its view", combo, frame, index);
}

/** Checks the wheel in every view of every combo on one frame and grid, and returns the views checked. */
static int check_frame(const SplitGrid *grid, const SplitFrame *frame) {
    static GameplayCamera camera;
    int views = 0;
    const float px = frame->width / grid->width, py = frame->height / grid->height;
    g_hudReferenceViewportWidth = (s32)grid->width;
    g_hudReferenceViewportHeight = (s32)grid->height;
    s_square = Hud_FitSquareWidth(px, py);
    for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
        Com_ViewRect rects[SPLIT_COMBO_MAX_VIEWS];
        Split_ComboRects(&split_combos[c], grid, rects);
        for (int i = 0; i < split_combos[c].views; ++i, ++views) {
            camera.viewLeft = rects[i].left;
            camera.viewTop = rects[i].top;
            camera.viewWidth = rects[i].width;
            camera.viewHeight = rects[i].height;
            check_wheel(&split_combos[c], frame, i, &camera, px, py);
        }
    }
    return views;
}

int main(void) {
    int views = 0;
    for (size_t g = 0; g < SPLIT_GRID_COUNT; ++g) {
        for (size_t f = 0; f < SPLIT_FRAME_COUNT; ++f)
            views += check_frame(&split_grids[g], &split_frames[f]);
        /* The HUD is authored for a frame at least as wide as its grid, so a narrower one is not asked to hold a line. */
        for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; ++f)
            if (split_dynamic_frames[f].width * split_grids[g].height >= split_dynamic_frames[f].height * split_grids[g].width)
                views += check_frame(&split_grids[g], &split_dynamic_frames[f]);
    }
    printf("split_wheel: the wheel stands in the middle of %d views\n", views);
    return 0;
}
