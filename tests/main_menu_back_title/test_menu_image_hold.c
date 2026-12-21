/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regression test for Quit Game / whoosh solid black hold (Frontend_DrawMenuImage).
 * Sprite 103 has 12 frames (0..11). Frame 12 (the 13th whoosh frame and the Quit/Back hold frame)
 * would wrap via 12 % 12 back to the nearly transparent frame 0 and flash the menu back in.
 * Frontend_DrawMenuImage must draw a full-screen solid
 * opaque rectangle wrapped in R_MarkFullWideRange instead of calling OnScreen_DrawSpriteResource. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/GFX.H"
#include "FRONTEND/MENUIMAGE.H"
#include "TYPES.H"

extern void Frontend_DrawMenuImage(void *menu);

#define GUEST_BASE 0x80100000u

static struct {
    _Alignas(8) Frame frame;
    _Alignas(8) Gfx commands[64];
} arena;

void *guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena)
        return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0)
        return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

void (*n64c_callback_resolve(unsigned int token))(void) {
    assert(token == 0);
    return 0;
}

/* Stub globals referenced by MENU_IMAGE.c */
N64cGuestPtr g_displayListCursor;
N64cGuestPtr g_currentTaskFrame;
N64cGuestPtr g_equipmentAndResultsScreen;
Shared_World g_world;
u8 g_playerSettings[4 * 150];
struct StateFlags g_equipmentPrimaryWidgetIds[4 * 19];
struct StateFlags g_equipmentSecondaryWidgetIds[4][6];
ResidentEventHandlerEntry g_equipmentEventTable[1];
s32 g_frontendCurrentVideoModeIndex;
s32 g_frontendViewportWidth = 320;
s32 g_frontendViewportHeight = 240;
s32 g_frontendRenderStateInitialized;
int g_widgetTextBatchMode;
float g_fallbackScreenMessageEmitter[180];

static int sprite_calls, last_sprite_id, last_sprite_frame;
static int rect_calls;
static f32 last_rect_x, last_rect_y, last_rect_w, last_rect_h;
static u32 last_rect_c0, last_rect_c1, last_rect_c2, last_rect_c3;
static int wide_calls;
static const void *last_wide_root, *last_wide_begin, *last_wide_end;
static int bind_calls;
static void *last_bound_tex;
static int clip_l = 10, clip_t = 20, clip_r = 100, clip_b = 110;
static int rect_clip_l, rect_clip_t, rect_clip_r, rect_clip_b;

int Geometry_SetModePreset(int preset) {
    (void)preset;
    return 0;
}
void OnScreen_SetupTextRendering(void) {}
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) { (void)flags; }
void Combine_BindImageTexture(void *texture) {
    bind_calls++;
    last_bound_tex = texture;
}
void N64Eng_GetClipBounds(s32 *l, s32 *t, s32 *r, s32 *b) {
    *l = clip_l;
    *t = clip_t;
    *r = clip_r;
    *b = clip_b;
}
void N64Eng_SetClipBounds(unsigned int l, unsigned int t, unsigned int r, unsigned int b) {
    clip_l = (int)l;
    clip_t = (int)t;
    clip_r = (int)r;
    clip_b = (int)b;
}
s32 OnScreen_DrawSpriteResource(s32 resourceId, s32 index, f32 x, f32 y, f32 sx, f32 sy, s32 scaled, u32 rgba) {
    (void)rgba;
    (void)x;
    (void)y;
    (void)sx;
    (void)sy;
    (void)scaled;
    sprite_calls++;
    last_sprite_id = resourceId;
    last_sprite_frame = index;
    (void)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx));
    return 1;
}
void Rect_DrawGradientRectangle(f32 x, f32 y, s32 unused, f32 w, f32 h, s32 c0, s32 c1, s32 c2, s32 c3) {
    (void)unused;
    rect_calls++;
    last_rect_x = x;
    last_rect_y = y;
    last_rect_w = w;
    last_rect_h = h;
    last_rect_c0 = (u32)c0;
    last_rect_c1 = (u32)c1;
    last_rect_c2 = (u32)c2;
    last_rect_c3 = (u32)c3;
    rect_clip_l = clip_l;
    rect_clip_t = clip_t;
    rect_clip_r = clip_r;
    rect_clip_b = clip_b;
    (void)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx));
}
void R_MarkFullWideRange(const void *root, const void *begin, const void *end) {
    wide_calls++;
    last_wide_root = root;
    last_wide_begin = begin;
    last_wide_end = end;
}

static int whoosh_notes;
void UI_Options_NoteWhoosh(void) { whoosh_notes++; }

/* Unused sibling symbols in MENU_IMAGE.c */
struct Model *Scene_FindActorDefinition(Shared_World *w, s32 a, s32 b) {
    (void)w;
    (void)a;
    (void)b;
    return 0;
}
void Equip_LoadEquipmentSelections(s32 p) { (void)p; }
struct ResourceSmpFlickerCreateFlickerWidget *Node_FindWidgetByResourceId(void *w, s32 id) {
    (void)w;
    (void)id;
    return 0;
}
void Widget_SetWidgetFlag08(struct ResourceSmpFlickerCreateFlickerWidget *w, s32 v) {
    (void)w;
    (void)v;
}
void Widget_SetWidgetFlag40(struct ResourceSmpFlickerCreateFlickerWidget *w, s32 v) {
    (void)w;
    (void)v;
}
void Equip_ShowEquipChoice(s32 p, s32 c, s32 v) {
    (void)p;
    (void)c;
    (void)v;
}
void Cache_FreeMemory(void *p) { (void)p; }
void Tsmos_ActivateControllerState(void) {}
void Tsmos_SetModeOneFlag(s32 v) { (void)v; }
void MarkMenuEventHandled(void) {}
s32 SoundElement_PlayFlatSound(s32 s) {
    (void)s;
    return 0;
}
void Equip_MoveEquipmentColumn(s32 p, s32 d) {
    (void)p;
    (void)d;
}
void Equip_CycleEquipmentChoice(s32 p, s32 d) {
    (void)p;
    (void)d;
}
void SmpOverlay_SetSlotValue(void *a, int b, int c) {
    (void)a;
    (void)b;
    (void)c;
}
void Preview_SetPreviewTransformUpdate(void *a, int b) {
    (void)a;
    (void)b;
}
void Equip_ActivateEquipmentPanel(s32 p) { (void)p; }

static void reset_state(void) {
    memset(&arena, 0, sizeof arena);
    arena.frame.commands = n64c_guest_word(arena.commands);
    GUEST_SET(g_currentTaskFrame, &arena.frame);
    GUEST_SET(g_displayListCursor, arena.commands);
    sprite_calls = rect_calls = wide_calls = bind_calls = 0;
    last_sprite_id = last_sprite_frame = -1;
    last_rect_c0 = last_rect_c1 = last_rect_c2 = last_rect_c3 = 0;
    last_wide_root = last_wide_begin = last_wide_end = 0;
    last_bound_tex = (void *)1;
    clip_l = 10;
    clip_t = 20;
    clip_r = 100;
    clip_b = 110;
    g_frontendViewportWidth = 320;
    g_frontendViewportHeight = 240;
    g_frontendRenderStateInitialized = 0;
    g_widgetTextBatchMode = 0;
}

int main(void) {
    MenuImageState img;
    int f;

    /* Frames 0..11 of sprite 103 sweep the real sprite resource. */
    reset_state();
    for (f = 0; f < 12; ++f) {
        memset(&img, 0, sizeof img);
        img.resource = 103;
        img.frame = f;
        img.state = 1;
        Frontend_DrawMenuImage(&img);
        assert(sprite_calls == f + 1);
        assert(last_sprite_id == 103 && last_sprite_frame == f);
        assert(rect_calls == 0);
        assert(wide_calls == f + 1);
    }

    /* Frame 12 (the final whoosh frame and Quit/Back hold frame) must NOT call sprite 103
     * (which would wrap 12 % 12 = 0 to transparent frame 0); it must draw a full-wide solid
     * opaque black rectangle across the whole viewport and restore caller clip bounds. */
    reset_state();
    memset(&img, 0, sizeof img);
    img.resource = 103;
    img.frame = 12;
    img.state = 1;
    Frontend_DrawMenuImage(&img);
    assert(sprite_calls == 0);
    assert(rect_calls == 1);
    assert(last_rect_x == 0.0f && last_rect_y == 0.0f);
    assert(last_rect_w == 320.0f && last_rect_h == 240.0f);
    assert(last_rect_c0 == 0xFF000000u && last_rect_c1 == 0xFF000000u);
    assert(last_rect_c2 == 0xFF000000u && last_rect_c3 == 0xFF000000u);
    assert(bind_calls == 1 && last_bound_tex == 0);
    assert(rect_clip_l == 0 && rect_clip_t == 0 && rect_clip_r == 319 && rect_clip_b == 239);
    assert(clip_l == 10 && clip_t == 20 && clip_r == 100 && clip_b == 110);
    assert(wide_calls == 1);
    assert(last_wide_root == arena.commands && last_wide_begin == arena.commands &&
           last_wide_end == &arena.commands[1]);

    /* Non-whoosh sprite ids still draw through OnScreen_DrawSpriteResource at frame 12. */
    reset_state();
    memset(&img, 0, sizeof img);
    img.resource = 507;
    img.frame = 12;
    img.state = 1;
    Frontend_DrawMenuImage(&img);
    assert(sprite_calls == 1 && last_sprite_id == 507 && last_sprite_frame == 12);
    assert(rect_calls == 0);

    puts("menu_image_hold: ok");
    return 0;
}
