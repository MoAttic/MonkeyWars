/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The HUD movers, the status gauges and the image table lookup of the real on screen units. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/WORLD.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"

extern void OnScreen_DrawStatusBar(Hud *hud, s32 which);
extern void OnScreen_UpdateMoverScript(COverlay *mover);
extern s32 OnScreen_StartMoverScript(void *widget, s32 *script);
extern void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag);

GameSession g_gameSession;
Shared_Game g_gameSettings;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
s32 g_creditsTextDrawingEnabled;
float g_onscreenDefaultTextScale = 1.0f;
struct FontStyle g_tutorialStatusBars;
s32 g_screenImageResourcesEnabled;
Shared_World g_world;

void *Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra) {
    (void)world;
    (void)id;
    (void)flags;
    (void)extra;
    return NULL;
}
void Cache_UnlockResource(void *context, void *resource) {
    (void)context;
    (void)resource;
}
void Text_DrawTileGridF(void *handle, s32 index, f32 x, f32 y, f32 sx, f32 sy, s32 scaled, u32 rgba, int language,
                        int code) {
    (void)handle;
    (void)index;
    (void)x;
    (void)y;
    (void)sx;
    (void)sy;
    (void)scaled;
    (void)rgba;
    (void)language;
    (void)code;
}

s32 Cinema_IsSequenceInWindow(void) { return 0; }
s32 IsModeThirteen(void) { return 1; }
s32 Frontend_GetScreenMode(void) { return 1; }

static float s_right;
void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    (void)x0;
    (void)y0;
    (void)y1;
    (void)r;
    (void)g;
    (void)b;
    (void)a;
    s_right = x1;
}
void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 sx, f32 sy) {
    (void)text;
    (void)x;
    (void)y;
    (void)alpha;
    (void)centred;
    (void)shadow;
    (void)sx;
    (void)sy;
}

/* A glide of no frames arrives at its target in one step instead of dividing by zero. */
static void check_mover_of_no_frames(void) {
    s32 script[] = {3, 50, 60, 0, 6};
    COverlay mover = {0};
    (void)OnScreen_StartMoverScript(&mover, script);
    assert(mover.state == 4 && isfinite(mover.rate));
    OnScreen_UpdateMoverScript(&mover);
    assert(mover.x == 50.0f && mover.y == 60.0f);
    OnScreen_UpdateMoverScript(&mover);
    assert(mover.state == 0);
}

static void check_status_bar(void) {
    static GameplayCamera view;
    static Hud hud;
    memset(&hud, 0, sizeof hud);
    hud.bars[1].mover.state = 1;
    hud.bars[1].mover.handle = -1;
    hud.bars[1].target = 100;

    /* No active view: the gauge is left alone. */
    OnScreen_DrawStatusBar(&hud, 2);
    assert(hud.bars[1].mover.handle == -1);

    view.viewHeight = 240.0f;
    g_gameSession.players->active.head = &view;
    for (int frame = 0; frame < 20; frame++) {
        OnScreen_DrawStatusBar(&hud, 2);
    }
    assert(hud.bars[1].mover.handle == 100);
    assert(s_right == 80.0f + 128.0f);

    /* The farthest counts step without overflow. */
    hud.bars[1].mover.handle = INT32_MAX - 3;
    hud.bars[1].target = INT32_MAX;
    OnScreen_DrawStatusBar(&hud, 2);
    assert(hud.bars[1].mover.handle == INT32_MAX);
    hud.bars[1].mover.handle = INT32_MIN + 1;
    hud.bars[1].target = INT32_MIN;
    OnScreen_DrawStatusBar(&hud, 2);
    assert(hud.bars[1].mover.handle == INT32_MIN);
}

static void check_image_entry(void) {
    static struct {
        s16 count;
        u8 pad[6];
        ImageTableEntry entries[3];
    } table = {3, {0}, {{100, 1, {0}}, {200, 2, {0}}, {300, 3, {0}}}};
    void *header = &table;
    OnScreenImageTableView **handle = (OnScreenImageTableView **)&header;
    void *image = NULL;
    u8 tag = 0;

    OnScreen_GetImageEntry(handle, 4, &image, &tag);
    assert(image == (u8 *)&table + 200 && tag == 2);
    OnScreen_GetImageEntry(handle, -1, &image, &tag);
    assert(image == (u8 *)&table + 300 && tag == 3);
    table.count = 0;
    OnScreen_GetImageEntry(handle, 0, &image, &tag);
    assert(image == NULL && tag == 0);
}

int main(void) {
    check_mover_of_no_frames();
    check_status_bar();
    check_image_entry();
    (void)puts("onscreen: passed");
    return 0;
}
