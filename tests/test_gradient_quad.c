/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu gradient quad (GFX_DRAWCLIPPEDGRADIENTQUAD.c) draws natively in both of its forms and writes no guest
 * triangle or line: the early draw before the render mode is set, the filled quad once the switches ask for triangles,
 * and the outline when they ask for lines. The clip bounds, the render switches, the gradient submission and the queue
 * are faked, so the test reads exactly what the game unit hands the renderer. 64 bit hosts only: the 32 bit build keeps
 * the guest commands. */
#include "TYPES.H"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    s32 x, y, z, pad0, pad1;
} Switches;

/* The guest memory the display list cursor points into. */
static struct {
    _Alignas(8) unsigned char list[512];
} arena;

enum { ARENA_WORD = 0x80100000u };

u32 n64c_guest_word(const void *host) {
    const uintptr_t a = (uintptr_t)host, b = (uintptr_t)&arena;
    if (!host)
        return 0;
    if (a >= b && a < b + sizeof(arena))
        return ARENA_WORD + (u32)(a - b);
    return (u32)a;
}

void *guest_pointer(u32 word) {
    if (word >= ARENA_WORD && word < ARENA_WORD + (u32)sizeof(arena))
        return (void *)((uintptr_t)&arena + (word - ARENA_WORD));
    return NULL;
}

/* The game's records the unit reads: the render switches and its display list cursor. */
_Alignas(Switches) unsigned char g_combineRenderSwitches[sizeof(Switches)];
struct {
    u32 gword;
} g_displayListCursor;

static s32 clip[4];

void N64Eng_GetClipBounds(s32 *left, s32 *top, s32 *right, s32 *bottom) {
    *left = clip[0];
    *top = clip[1];
    *right = clip[2];
    *bottom = clip[3];
}

static int ui_on = 1;
_Bool n64c_native_ui_part(const char *name) {
    (void)name;
    return ui_on;
}

/* What the renderer was handed: each gradient with its corners, and each queued id with its place. */
typedef struct {
    float left, top, right, bottom, ref_width, ref_height;
    uint8_t rgba[4][4];
} Gradient;

static Gradient gradients[8];
static size_t gradient_count;
static const void *queued_at[8];
static size_t queued_count;

uint64_t R_RenderSubmitGradient(float left, float top, float right, float bottom, const uint8_t rgba[4][4],
                                float ref_width, float ref_height) {
    if (gradient_count == 8)
        return 0;
    Gradient *g = &gradients[gradient_count++];
    *g = (Gradient){left, top, right, bottom, ref_width, ref_height, {{0}}};
    memcpy(g->rgba, rgba, sizeof g->rgba);
    return gradient_count;
}

void R_QueueDraw(const void *at, uint64_t id) {
    if (queued_count < 8 && id == queued_count + 1)
        queued_at[queued_count] = at;
    ++queued_count;
}

extern int Combine_DrawGradientQuadNative(f32 x, f32 y, f32 w, f32 h, u32 c0, u32 c1, u32 c2, u32 c3);
extern void Combine_DrawClippedGradientQuad(f32 x, f32 y, f32 w, f32 h, u32 c0, u32 c1, u32 c2, u32 c3);

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static void set_switches(s32 x, s32 y) {
    const Switches s = {x, y, 0, 0, 0};
    memcpy(g_combineRenderSwitches, &s, sizeof s);
}

static void reset(void) {
    gradient_count = queued_count = 0;
    g_displayListCursor.gword = ARENA_WORD;
}

/* Gradient i covers (left, top) to (right, bottom) of the 284 by 222 menu screen, its corners top left, top right,
 * bottom right then bottom left of the colours named (0xAARRGGBB), and is queued at the cursor. */
static int gradient_is(size_t i, float left, float top, float right, float bottom, const u32 argb[4]) {
    if (i >= gradient_count || i >= queued_count)
        return 0;
    const Gradient *g = &gradients[i];
    int ok = g->left == left && g->top == top && g->right == right && g->bottom == bottom && g->ref_width == 284.0f &&
             g->ref_height == 222.0f && queued_at[i] == (const void *)&arena.list[0];
    for (int c = 0; c < 4; c++)
        ok = ok && g->rgba[c][0] == (uint8_t)(argb[c] >> 16) && g->rgba[c][1] == (uint8_t)(argb[c] >> 8) &&
             g->rgba[c][2] == (uint8_t)argb[c] && g->rgba[c][3] == (uint8_t)(argb[c] >> 24);
    return ok;
}

int main(void) {
    const u32 tl = 0xFF102030u, tr = 0x80405060u, bl = 0x40708090u, br = 0x20A0B0C0u;
    clip[2] = 283;
    clip[3] = 221;

    /* The early draw: one gradient at the cursor and no guest command. */
    reset();
    set_switches(0, 1);
    check(Combine_DrawGradientQuadNative(10.0f, 20.0f, 30.0f, 40.0f, tl, tr, bl, br) == 1, "the early draw takes the quad");
    check(g_displayListCursor.gword == ARENA_WORD, "the early draw writes no guest command");
    check(gradient_count == 1 && gradient_is(0, 10.0f, 20.0f, 40.0f, 60.0f, (const u32[4]){tl, tr, br, bl}),
          "the early draw keeps each corner's place and colour");

    /* Stale switches refuse the early draw, and so does the switch being off. */
    set_switches(1, 1);
    check(Combine_DrawGradientQuadNative(10.0f, 20.0f, 30.0f, 40.0f, tl, tr, bl, br) == 0, "stale switches refuse");
    set_switches(0, 1);
    ui_on = 0;
    check(Combine_DrawGradientQuadNative(10.0f, 20.0f, 30.0f, 40.0f, tl, tr, bl, br) == 0, "the switch off refuses");
    ui_on = 1;

    /* Once the render mode is set the filled form draws natively. */
    reset();
    set_switches(0, 1);
    Combine_DrawClippedGradientQuad(10.0f, 20.0f, 30.0f, 40.0f, tl, tr, bl, br);
    check(g_displayListCursor.gword == ARENA_WORD, "the filled quad writes no guest triangle");
    check(gradient_count == 1 && gradient_is(0, 10.0f, 20.0f, 40.0f, 60.0f, (const u32[4]){tl, tr, br, bl}),
          "the filled quad keeps its corners");

    /* The outline: four edge bands one pixel wide inside the quad, top, right, bottom then left. */
    reset();
    set_switches(0, 0);
    Combine_DrawClippedGradientQuad(10.0f, 20.0f, 30.0f, 40.0f, tl, tr, bl, br);
    check(g_displayListCursor.gword == ARENA_WORD, "the outline writes no guest line");
    check(gradient_count == 4, "the outline is four edges");
    check(gradient_is(0, 10.0f, 20.0f, 40.0f, 21.0f, (const u32[4]){tl, tr, tr, tl}), "the top edge");
    check(gradient_is(1, 39.0f, 20.0f, 40.0f, 60.0f, (const u32[4]){tr, tr, br, br}), "the right edge");
    check(gradient_is(2, 10.0f, 59.0f, 40.0f, 60.0f, (const u32[4]){bl, br, br, bl}), "the bottom edge");
    check(gradient_is(3, 10.0f, 20.0f, 11.0f, 60.0f, (const u32[4]){tl, tl, bl, bl}), "the left edge");

    /* A quad with no width (the menu draws some, 142 to 142): the filled form covers no pixel and writes nothing, the
     * outline keeps its one pixel lines. */
    reset();
    set_switches(0, 1);
    check(Combine_DrawGradientQuadNative(142.0f, 109.0f, 0.0f, 5.0f, tl, tr, bl, br) == 1, "an empty quad is done early");
    Combine_DrawClippedGradientQuad(142.0f, 109.0f, 0.0f, 5.0f, tl, tr, bl, br);
    check(g_displayListCursor.gword == ARENA_WORD && gradient_count == 0, "an empty filled quad writes nothing");
    set_switches(0, 0);
    Combine_DrawClippedGradientQuad(142.0f, 109.0f, 0.0f, 5.0f, tl, tr, bl, br);
    check(g_displayListCursor.gword == ARENA_WORD && gradient_count == 4, "an empty outline keeps its four lines");
    check(gradient_is(3, 142.0f, 109.0f, 143.0f, 114.0f, (const u32[4]){tl, tl, bl, bl}), "the empty outline's left line");

    /* A quad wholly outside the clip draws nothing and the early draw still takes it. */
    reset();
    set_switches(0, 1);
    clip[2] = 5;
    check(Combine_DrawGradientQuadNative(10.0f, 20.0f, 30.0f, 40.0f, tl, tr, bl, br) == 1, "a clipped away quad is done");
    check(gradient_count == 0 && queued_count == 0, "a clipped away quad draws nothing");

    if (failures)
        return 1;
    printf("gradient quad: ok\n");
    return 0;
}
