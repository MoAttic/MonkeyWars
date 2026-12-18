#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/WORLD.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"


void Pools_ResetActorPools(void *owner, s32 count);

void Player_InitializePlayerPool(void *pool, s32 count, s32 force_active);

#if __SIZEOF_POINTER__ > 4
#include <stdbool.h>
#include "gfx/n64c_dl_tags.h"
#include "ui/n64c_hud.h"
extern bool n64c_native_render_fill_in_list_exact(s32 left, s32 top, s32 right, s32 bottom);
#endif

#if __SIZEOF_POINTER__ > 4
/* Writes the two tagged no-ops of a native fill. The caller has checked n64c_native_render_fill_in_list_exact. */
void SetN64_EmitNativeFill(u8 red, u8 green, u8 blue, u8 alpha, s32 left, s32 top, s32 right, s32 bottom) {
    Gfx *colorCmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
    colorCmd->words.w0 = n64c_dl_fill_color_w0(red, green, blue);
    colorCmd->words.w1 = n64c_dl_fill_color_w1(alpha);
    Gfx *rectCmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
    rectCmd->words.w0 = n64c_dl_fill_rect_w0(left, top);
    rectCmd->words.w1 = n64c_dl_fill_rect_w1(right, bottom);
}

/* The one pixel black outline of a viewport (x, y, width, height), as the guest draws it in fill cycle: each edge is
 * inclusive of its last pixel, the right edge is two pixels wide. True when the renderer drew it natively. Nothing is
 * written when any edge would not land alike (a widescreen picture), and the caller draws the guest's commands. */
bool SetN64_DrawNativeOutline(f32 x, f32 y, f32 width, f32 height, const void *borderRoot) {
    const s32 left = (s32)x, top = (s32)y;
    const s32 edgeRight = (s32)((x + width) - 1.0f), edgeBottom = (s32)((y + height) - 1.0f);
    const s32 farRight = (s32)(x + width);
    if (!n64c_native_render_fill_in_list_exact(left, top, edgeRight + 1, top + 1) ||
        !n64c_native_render_fill_in_list_exact(left, edgeBottom, edgeRight + 1, edgeBottom + 1) ||
        !n64c_native_render_fill_in_list_exact(left, top, left + 1, edgeBottom + 1) ||
        !n64c_native_render_fill_in_list_exact(edgeRight, top, farRight + 1, edgeBottom + 1)) {
        return false;
    }
    /* A view's border declares its side around each edge, so the widescreen picture moves an edge mask to the target
     * edge as it does the guest's fill (borderRoot is the list's root, null for a border the game never declared). */
    if (borderRoot) n64c_f3d_border_begin(N64C_HUD_TOP, borderRoot, GUEST_GET(g_displayListCursor, Gfx *));
    SetN64_EmitNativeFill(0, 0, 0, 255, left, top, edgeRight + 1, top + 1);
    if (borderRoot) n64c_f3d_border_end(GUEST_GET(g_displayListCursor, Gfx *));
    if (borderRoot) n64c_f3d_border_begin(N64C_HUD_BOTTOM, borderRoot, GUEST_GET(g_displayListCursor, Gfx *));
    SetN64_EmitNativeFill(0, 0, 0, 255, left, edgeBottom, edgeRight + 1, edgeBottom + 1);
    if (borderRoot) n64c_f3d_border_end(GUEST_GET(g_displayListCursor, Gfx *));
    if (borderRoot) n64c_f3d_border_begin(N64C_HUD_LEFT, borderRoot, GUEST_GET(g_displayListCursor, Gfx *));
    SetN64_EmitNativeFill(0, 0, 0, 255, left, top, left + 1, edgeBottom + 1);
    if (borderRoot) n64c_f3d_border_end(GUEST_GET(g_displayListCursor, Gfx *));
    if (borderRoot) n64c_f3d_border_begin(N64C_HUD_RIGHT, borderRoot, GUEST_GET(g_displayListCursor, Gfx *));
    SetN64_EmitNativeFill(0, 0, 0, 255, edgeRight, top, farRight + 1, edgeBottom + 1);
    if (borderRoot) n64c_f3d_border_end(GUEST_GET(g_displayListCursor, Gfx *));
    return true;
}
#endif

void SetN64_DrawColorRectangle(void *unused, u8 *color, s32 left, s32 top, s32 right, s32 bottom) {
#if __SIZEOF_POINTER__ > 4
    /* The renderer draws the fill natively at this place in the list: two tagged no-ops in place of the fill's commands. */
    if (color[3] != 0 && n64c_native_render_fill_in_list_exact(left, top, right, bottom)) {
        SetN64_EmitNativeFill(color[0], color[1], color[2], color[3], left, top, right, bottom);
        return;
    }
#endif
    if (color[3] != 0) {
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 20
        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CYC_1CYCLE);
#else
#line 21
        gDPSetCycleType(g_displayListCursor++, G_CYC_1CYCLE);
#endif
        Geometry_SetModePreset(19);
        Geometry_SetCombineMode(25);
#if __SIZEOF_POINTER__ > 4
        gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 255, 255, color[0], color[1], color[2], color[3]);
#else
#line 24
        gDPSetPrimColor(g_displayListCursor++, 255, 255, color[0], color[1], color[2], color[3]);
#endif
        {
#if __SIZEOF_POINTER__ > 4
            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 26
            Gfx *cmd = g_displayListCursor++;
#endif
            s32 x, y, x0, y0;
            u32 high, low, high0;
            x = right;
            if (x < 0) x = 0;
            y = bottom;
            high = _SHIFTL(x,14,10);
            if (y < 0) y = 0;
            low = _SHIFTL(y,2,10) | _SHIFTL(G_FILLRECT,24,8);
            cmd->words.w0 = high | low;
            x0 = left;
            if (x0 < 0) x0 = 0;
            y0 = top;
            high0 = _SHIFTL(x0,14,10);
            if (y0 < 0) y0 = 0;
            cmd->words.w1 = high0 | _SHIFTL(y0,2,10);
        }
    }
}

/** Thin wrapper around Control_CommitControllerInputs. */
void SetN64_CommitSessionInputs(void *unused) {
    Control_CommitControllerInputs();
}

void SetN64_SelectSpawnAndStartSession(GameSession *gameSession, s32 target) {
    Shared_Placed spawn;
    s32 selectionValues;

    selectionValues = target;
    if (Scene_FindPlacedObjectsByKey(&g_world, -1, selectionValues, &spawn, 1) == 0) {
        selectionValues = 0;
    }
    g_gameSettings.counters.m_GameTimeFifteenth = 0;
    g_gameSettings.counters.m_GameTimeSeconds = 0;
    g_gameSettings.counters.m_GameTimeMinutes = 0;
    g_gameSettings.counters.m_GameTimeHours = 0;
    g_gameSettings.counters.first = 0;
    gameSession->phase = 2;
    gameSession->selector = selectionValues;
    gameSession->selectionActive = 1;
    gameSession->target = 13;
}

void SetN64_ResetSessionPlayerPools(void *owner, s32 count, s32 force_active) {
    GameSession *session = owner;
    Pools_ResetActorPools(session->players, count);
    Player_InitializePlayerPool(session->menu, count, force_active);
}
