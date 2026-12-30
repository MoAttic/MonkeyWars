#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "abi.h"
#include "ONSCRN/HUD_DRAW.H"
#include "COMMON/WORLD.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "GFX/TEXT/ONSCREEN_GETFONTTEXTURE.H"
#include "include_asm.h"
#include "COMMON/FIXED_STEP.H"
#include "ONSCRN/ONSCRN_DECLARATIONS.H"

/* 802A6AC0_9.CPP */

/* Draws one of the two gauges of the head-up panel, the first at hud->bars[0] and the second at
   hud->bars[1]: steps the gauge's scripted mover, walks its shown amount toward the gauge's target
   count by eight a frame up or four a frame down without passing it, fills the bar from x+80 to the
   right margin in the gauge's own colour at the options fade g_gameSettings.hudFade times 180/255, and draws the
   gauge's label at the bar's left edge. The first gauge also draws its two end caps, at the screen
   edges, unit width and one and a half times the panel scale. */

extern s32 IsModeThirteen(void);

void OnScreen_UpdateMoverScript(COverlay *m);
extern void OnScreen_FillRectangle(s32 x0, s32 y0, s32 x1, s32 y1, unsigned char red, unsigned char green, unsigned char blue, u8 alpha);

void OnScreen_DrawStatusBar(Hud *hud, s32 which) {
    Bar *bar;
    f32 scale;
    f32 wide;
    s32 target;
    f32 shift;
    s32 red;
    s32 green;
    s32 blue;
    s32 offset;
    s32 x;
    s32 y;
    s32 left;
    s32 right;
    s32 inset;
    u8 *fade;
    s32 value;

    if (Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    if (IsModeThirteen() == 0) {
        return;
    }
    if (g_gameSession.players->active.head == 0) {
        return; /* no view to scale the gauge to */
    }
    wide = Frontend_GetScreenMode() == 0 ? 0.75f : 1.0f;
    scale = ((struct GameplayCamera *)(g_gameSession.players->active.head))->viewHeight / (f32) g_hudReferenceViewportHeight;
#line 58
    scale = scale * wide;
    switch (which) {
    case 1:
        bar = &hud->bars[0];
        target = hud->bars[0].target;
        red = 29;
        green = 83;
        blue = 226;
        offset = 31;
        break;
    case 2:
        bar = &hud->bars[1];
        target = hud->bars[1].target;
        red = 139;
        green = 185;
        blue = 70;
        offset = 48;
        break;
    default:
        return;
    }
    x = (s32) bar->mover.x;
    y = (s32) (bar->mover.y + (f32) offset * scale);
    OnScreen_UpdateMoverScript(&bar->mover);
    if (bar->mover.state == 1 && Game_AuthoredFrameDue()) {
        value = bar->mover.handle;
        /* The distance is taken in 64 bits, so no count steps past the ends of its range. */
        if (value < target) {
            bar->mover.handle = (int64_t) target - value > 8 ? value + 8 : target;
        } else if (target < value) {
            bar->mover.handle = (int64_t) value - target > 4 ? value - 4 : target;
        }
    }
    left = x + 80;
    inset = x - 112;
    right = inset + g_hudReferenceViewportWidth;
    fade = &g_gameSettings.hudFade;
    OnScreen_FillRectangle(left, (s32) ((f32) y + scale * 9.0f),
                  (s32) (left + ((int64_t) (right - left) * bar->mover.handle) / 100),
                  (s32) ((f32) y + scale * 15.0f), (unsigned char)red, (unsigned char)green, (unsigned char)blue,
                  (u8) (*fade * 180 / 255));
    if (which == 1) {
        shift = scale * 27.0f;
        OnScreen_DrawSpriteResource(514, 0, (s16) (x + 70), (s16) (s32) (bar->mover.y + shift), 1.0f, scale * 1.5f, which, (0xffffff00u | (u8)(*fade)));
        OnScreen_DrawSpriteResource(515, 0, (s16) (g_hudReferenceViewportWidth + x - 109), (s16) (s32) (bar->mover.y + shift), 1.0f, scale * 1.5f, which, (0xffffff00u | (u8)(*fade)));
        OnScreen_SetupTextRendering();
        OnScreen_SetTextScale(0.4f, scale * 0.4f);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
        Onscrn_DrawText(((void *)(hud->bars[0].label)), left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#line 116
    } else {
        OnScreen_SetupTextRendering();
        OnScreen_SetTextScale(0.4f, scale * 0.4f);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
        Onscrn_DrawText(((void *)(hud->bars[1].label)), left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#line 121
    }
}

/* 802A8A94.CPP */
static inline void rectangle(s32 x0,s32 y0,s32 x1,s32 y1,s32 r,s32 g,s32 b,s32 a) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    Hud_ArtFill((f32)x0, (f32)y0, (f32)x1, (f32)y1, (u8)r, (u8)g, (u8)b, (u8)a);
}

extern void *Scene_StartWorldEffect(void *world, s32 effectId, s32 flags, s32 extra);

extern void Text_DrawTileGridF(void *handle, s32 index, f32 initialX, f32 initialY, f32 scaleX, f32 scaleY, s32 scaled, u32, int, int);


void OnScreen_UpdateMoverScript(COverlay *m) {
    s32 next;
    f32 dx;
    f32 dy;
    s32 bottom;
    s32 right;

    /* A script, its waits and its glides count authored frames. */
    if (!Game_AuthoredFrameDue()) {
        return;
    }
    bottom = g_hudReferenceViewportHeight + 96;
    right = g_hudReferenceViewportWidth + 96;
    do {
        next = 0;
        switch (m->state) {
        case 0:
        case 1:
            break;
        case 2:
            if (((uintptr_t)(m->script))!= 0) {
#line 158
                switch (*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)))) {
#line 159
                case 6:
                    m->state = 0;
                    ((m->script) = (void *)(0));
#line 162
                    break;
                case 1:
                    next = 1;
                    m->x = (f32)*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
#line 166
                    m->y = (f32)*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
#line 167
                    break;
                case 2:
                    m->state = 3;
                    m->wait = *((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
#line 171
                    break;
                case 3:
                    m->active = 1;
                    m->state = 4;
                    m->targetX = (f32)*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
#line 176
                    m->targetY = (f32)*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
#line 177
                    {
                        /* A glide of no frames arrives in one. */
                        const s32 frames = *((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
                        m->rate = frames > 0 ? 1.0f / (f32)frames : 1.0f;
                    }
#line 178
                    break;
                case 4:
                    m->active = 1;
                    m->state = 5;
                    m->velY = 0.0f;
                    m->accelY = (f32)*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32))) * (1.0f / 65536.0f);
#line 184
                    break;
                case 5:
                    m->active = 1;
                    m->state = 6;
                    m->velX = 0.0f;
                    m->accelX = (f32)*((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32))) * (1.0f / 65536.0f);
#line 190
                    break;
                default:
                    m->state = 1;
                    ((m->script) = (void *)(0));
#line 194
                    break;
                }
            } else {
                m->state = 1;
            }
            break;
        case 3:
            if (m->wait-- <= 0) {
                next = 1;
            }
            break;
        case 4:
            dx = (m->targetX - m->x) * m->rate;
            dy = (m->targetY - m->y) * m->rate;
            m->x += dx;
            m->y += dy;
            const bool nearX = dx < 0.0f ? -dx < 0.25f : dx < 0.25f;
            if (nearX && (dy < 0.0f ? -dy < 0.25f : dy < 0.25f)) {
                m->x = m->targetX;
                m->y = m->targetY;
                next = 1;
            }
            break;
        case 5:
            m->y += m->velY;
            m->velY += m->accelY;
            if ((f32)bottom < m->y || m->y < -90.0f) {
                m->active = 0;
                next = 1;
            }
            break;
        case 6:
            m->x += m->velX;
            m->velX += m->accelX;
            if ((f32)right < m->x || m->x < -90.0f) {
                m->active = 0;
                next = 1;
            }
            break;
        default:
            break;
        }
        if (next) {
            m->state = 2;
        }
    } while (next);
}

void OnScreen_DrawBevelBox(s32 x0,s32 y0,s32 x1,s32 y1,s32 border,s32 invert,s32 red,s32 green,s32 blue,s32 alpha) {
    u8 r=(u8)red,g=(u8)green,b=(u8)blue,a=(u8)alpha;
    s32 lightR,lightG,lightB,darkR,darkG,darkB;
    lightR=(s32)(invert ? (u32)r>>1U : (u32)r<<1U);
    lightG=(s32)(invert ? (u32)g>>1U : (u32)g<<1U);
    lightB=(s32)(invert ? (u32)b>>1U : (u32)b<<1U);
    darkR=(s32)(invert ? (u32)r<<1U : (u32)r>>1U);
    darkG=(s32)(invert ? (u32)g<<1U : (u32)g>>1U);
    darkB=(s32)(invert ? (u32)b<<1U : (u32)b>>1U);
    rectangle(x0,y0,x1,y1,r,g,b,a);
    rectangle(x0,y0,x1,y0+border,lightR,lightG,lightB,a);
    rectangle(x1-border,y0,x1,y1,lightR,lightG,lightB,a);
    rectangle(x0,y1-border,x1,y1,darkR,darkG,darkB,a);
    rectangle(x0,y0,x0+border,y1,darkR,darkG,darkB,a);
}

void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled, s32 rightAlign, s32 minDigits, u32 rgba) {
    if (minDigits < 0 || minDigits > 4 || value < -9999 || value > 9999)
        return;
    if (!scaled)
        size = scaleY = 1.0f;
    if (size <= 0 || scaleY <= 0)
        return;
    void *sprites = Scene_StartWorldEffect(&g_world, 4, 16, 1);
    if (!sprites)
        return;

    /* Store the sign in the same run as the digits so either edge anchors the whole number. */
    s32 digits[5], count = 0;
    s32 magnitude = value < 0 ? -value : value;
    do {
        digits[count++] = magnitude % 10;
        magnitude /= 10;
    } while (magnitude || count < minDigits);
    if (value < 0)
        digits[count++] = 10;

    struct CacheResourceNode *font = sprites;
    s32 i;
    for (i = 0; i < count; ++i) {
        const s32 digit = digits[rightAlign ? i : count - 1 - i];
        const f32 advance = (digit == 1 ? 0.7f : 1.0f) * (size * 13.0f) * Hud_TextAspectScale();
        if (rightAlign)
            x -= advance;
        Text_DrawTileGridF(font, digit, x, y, size, scaleY, 1, rgba, -1, 0);
        if (!rightAlign)
            x += advance;
    }
    Cache_UnlockResource(0, font);
}

void OnScreen_SetupTextRendering(void) {
    g_creditsTextDrawingEnabled = 0;
    OnScreen_SetTextColors(140, 140, 140, 140, 140, 140);
    OnScreen_SetTextScale(g_onscreenDefaultTextScale, g_onscreenDefaultTextScale);
}

void OnScreen_LoadTextTileModeOne(void) {
    g_creditsTextDrawingEnabled = 1;
}

void OnScreen_LoadTextTileModeTwo(void) {
    g_creditsTextDrawingEnabled = 2;
}
