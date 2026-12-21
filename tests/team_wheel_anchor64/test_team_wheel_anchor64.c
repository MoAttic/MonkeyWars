/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Select Team caption drew as S, a gap, ELECT TEA, a gap, then A and
   M, because the widescreen HUD corner anchor moved each drawn primitive by where its own centre fell. The team wheel
   (icons and caption) is one centred overlay. A HUD element now declares its own anchor, so the wheel stays in the frame
   by declaring none: it must open no HUD span. The test runs the game's own TeamSelect_DrawTeamWheelSprites against a
   model of the HUD spans that records the anchor in force at each draw. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "gbi.h"
#include "COMMON/GFX.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void TeamSelect_DrawTeamWheelSprites(s32 menu, s32 unused1, s32 player);

/* The model of the HUD spans: anchor is what the renderer would apply to a draw written now (0: none declared). */
static int anchor;
static int spans_opened;
static int wheel_draws;
static int wheel_anchor_seen;
static int sprite_mode_anchor_seen;

static Gfx list[64];
N64cGuestPtr g_displayListCursor;
static unsigned char arena[sizeof list];

#define LIST_BASE 0x80100000u
void *guest_pointer(unsigned int word) { return word ? (void *)((char *)list + (word - LIST_BASE)) : NULL; }
unsigned int n64c_guest_word(const void *host) { return host ? LIST_BASE + (unsigned)((const char *)host - (const char *)list) : 0u; }

void R_MarkHudBegin(int side, const void *root, const void *cursor, int views) {
    (void)root; (void)cursor; (void)views;
    anchor = side;
    ++spans_opened;
}
void R_MarkHudEnd(const void *cursor) {
    (void)cursor;
    anchor = 0;
}
/* No native reader runs here, so the span macros write no tags beside the model's spans. */
_Bool UI_SpansWanted(void) { return 0; }
void R_QueueSpan(const void *at, unsigned int kind, unsigned int data) { (void)at; (void)kind; (void)data; }
int UI_SpanPanelSkipped(void) { return 0; }

void Onscrn_SetupSpriteMode(s32 color) { (void)color; sprite_mode_anchor_seen = anchor; }
void Onscrn_SetSpriteEnvColor(s32 r, s32 g, s32 b, s32 a) { (void)r; (void)g; (void)b; (void)a; }
void Cteamselect_DrawTeamWheel(s32 menu, s32 unused1, s32 player) {
    (void)menu; (void)unused1; (void)player;
    ++wheel_draws;
    wheel_anchor_seen = anchor;
}

f32 g_teamWheelResetAngleStep;
f32 g_teamWheelInitialSlotScale;

int main(void) {
    (void)arena;
    memset(list, 0, sizeof list);
    GUEST_SET(g_displayListCursor, list);

    anchor = 0;
    TeamSelect_DrawTeamWheelSprites(0, 0, 0);

    assert(wheel_draws == 1);
    /* The icons and the caption between them draw with no anchor, so no glyph moves by itself. */
    assert(wheel_anchor_seen == 0);
    assert(sprite_mode_anchor_seen == 0);
    /* The wheel declares no HUD span of its own. */
    assert(spans_opened == 0);

    /* A second frame with the cursor moved on gives the same result. */
    GUEST_SET(g_displayListCursor, list + 10);
    TeamSelect_DrawTeamWheelSprites(0, 0, 0);
    assert(wheel_draws == 2 && wheel_anchor_seen == 0 && anchor == 0 && spans_opened == 0);

    printf("team_wheel_anchor64: PASS\n");
    return 0;
}
