#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "abi.h"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/WORLD.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "GFX/TEXT/ONSCREEN_GETFONTTEXTURE.H"
#include "include_asm.h"

/* 802A6AC0_9.CPP */
extern void Onscrn_SetupSpriteMode(s32 color);

/* Draws one of the two gauges of the head-up panel, the first at hud->bars[0] and the second at
   hud->bars[1]: steps the gauge's scripted mover, walks its shown amount toward the gauge's target
   count by eight a frame up or four a frame down without passing it, fills the bar from x+80 to the
   right margin in the gauge's own colour at the options fade g_playerHudSpriteMode times 180/255, and draws the
   gauge's label at the bar's left edge. The first gauge also draws its two end caps, at the screen
   edges, unit width and one and a half times the panel scale. */

extern s32 SetN64_IsModeThirteen(void);

void OnScreen_UpdateMoverScript(COverlay *m);
extern void OnScreen_FillRectangle(s32 x0, s32 y0, s32 x1, s32 y1, unsigned char red, unsigned char green, unsigned char blue, u8 alpha);

void OnScreen_DrawStatusBar(Hud *hud, s32 which) {
    Bar *bar;
    f32 scale;
    f32 wide;
    f32 target;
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
    if (SetN64_IsModeThirteen() == 0) {
        return;
    }
    wide = Frontend_GetScreenMode() == 0 ? 0.75f : 1.0f;
#if __SIZEOF_POINTER__ > 4
    scale = GUEST_GET(g_gameplayCameraList.camera, struct GameplayCamera *)->viewHeight / (f32) g_hudReferenceViewportHeight;
#else
#line 57
    scale = g_gameplayCameraList.camera->viewHeight / (f32) g_hudReferenceViewportHeight;
#endif
#line 58
    scale = scale * wide;
    switch (which) {
    case 1:
        bar = &hud->bars[0];
        target = (f32) hud->bars[0].target;
        red = 29;
        green = 83;
        blue = 226;
        offset = 31;
        break;
    case 2:
        bar = &hud->bars[1];
        target = (f32) hud->bars[1].target;
        red = 139;
        green = 185;
        blue = 70;
        offset = 48;
        break;
    default:
        return;
    }
    x = (s32) bar->x;
    y = (s32) (bar->y + (f32) offset * scale);
    OnScreen_SetupFillMode();
    OnScreen_UpdateMoverScript((COverlay *)bar);
    if (bar->state == 1) {
        value = bar->fill;
        if ((f32) value < target) {
            value += 8;
            bar->fill = value;
            if (target < (f32) value) {
                bar->fill = (s32) target;
            }
        } else if (target < (f32) value) {
            value -= 4;
            bar->fill = value;
            if ((f32) value < target) {
                bar->fill = (s32) target;
            }
        }
    }
    left = x + 80;
    inset = x - 112;
    right = inset + g_hudReferenceViewportWidth;
    fade = &g_gameSettings.hudFade;
    OnScreen_FillRectangle(left, (s32) ((f32) y + scale * 9.0f),
                  left + ((right - left) * bar->fill) / 100,
                  (s32) ((f32) y + scale * 15.0f), red, green, blue,
                  (u8) (*fade * 180 / 255));
    Onscrn_SetupSpriteMode(*fade);
    if (which == 1) {
        shift = scale * 27.0f;
        OnScreen_DrawSpriteResource(514, 0, (s16) (x + 70), (s16) (s32) (bar->y + shift), 1.0f, scale * 1.5f, which);
        OnScreen_DrawSpriteResource(515, 0, (s16) (g_hudReferenceViewportWidth + x - 109), (s16) (s32) (bar->y + shift), 1.0f, scale * 1.5f, which);
        OnScreen_SetupTextRendering();
        OnScreen_SetTextScale(0.4f, scale * 0.4f);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
#if __SIZEOF_POINTER__ > 4
        Onscrn_DrawText(GUEST_GET(hud->bars[0].label, void *), left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#else
#line 115
        Onscrn_DrawText(hud->bars[0].label, left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#endif
#line 116
    } else {
        OnScreen_SetupTextRendering();
        OnScreen_SetTextScale(0.4f, scale * 0.4f);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
#if __SIZEOF_POINTER__ > 4
        Onscrn_DrawText(GUEST_GET(hud->bars[1].label, void *), left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#else
#line 120
        Onscrn_DrawText(hud->bars[1].label, left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#endif
#line 121
    }
}

/* 802A8A94.CPP */
static inline void rectangle(s32 x0,s32 y0,s32 x1,s32 y1,s32 r,s32 g,s32 b,s32 a) {
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 126
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),255,255,r,g,b,a);
#else
#line 127
    gDPSetPrimColor(g_displayListCursor++,255,255,r,g,b,a);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), x0>0?x0:0,y0>0?y0:0,x1>0?x1:0,y1>0?y1:0);
#else
#line 128
    gDPFillRectangle(g_displayListCursor++, x0>0?x0:0,y0>0?y0:0,x1>0?x1:0,y1>0?y1:0);
#endif
}

/* Draws a signed integer of up to four digits with the font sprite set from Scene_StartWorldEffect: splits the magnitude into thousands, hundreds, tens and ones, draws a leading minus sign through OnScreen_DrawSpriteResource when negative, then draws at least minDigits digits through Text_DrawTileGrid, advancing 13 units per digit (0.7 of that for a one) scaled by the size, laid out right to left when rightAlign is set, and releases the sprite set. */

extern s32 Scene_StartWorldEffect(void *world, s32 effectId, s32 flags, s32 extra);

extern void Text_DrawTileGrid(void *handle, s32 index, int initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled);
extern void Text_DrawTileGridF(void *handle, s32 index, f32 initialX, f32 initialY, f32 scaleX, f32 scaleY, s32 scaled);

extern void Geometry_SetCombineMode(u32 mode);

extern s32 Geometry_SetModePreset(s32);

void OnScreen_UpdateMoverScript(COverlay *m) {
    s32 next;
    f32 dx;
    f32 dy;
    s32 bottom;
    s32 right;

    bottom = g_hudReferenceViewportHeight + 96;
    right = g_hudReferenceViewportWidth + 96;
    do {
        next = 0;
        switch (m->state) {
        case 0:
        case 1:
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(m->script)!= 0) {
#else
#line 157
            if (m->script != 0) {
#endif
#line 158
#if __SIZEOF_POINTER__ > 4
                switch (*((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)))) {
#else
#line 158
                switch (*m->script++) {
#endif
#line 159
                case 6:
                    m->state = 0;
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(m->script, 0);
#else
#line 161
                    m->script = 0;
#endif
#line 162
                    break;
                case 1:
                    next = 1;
#if __SIZEOF_POINTER__ > 4
                    m->x = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)));
#else
#line 165
                    m->x = *m->script++;
#endif
#line 166
#if __SIZEOF_POINTER__ > 4
                    m->y = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)));
#else
#line 166
                    m->y = *m->script++;
#endif
#line 167
                    break;
                case 2:
                    m->state = 3;
#if __SIZEOF_POINTER__ > 4
                    m->wait = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)));
#else
#line 170
                    m->wait = *m->script++;
#endif
#line 171
                    break;
                case 3:
                    m->active = 1;
                    m->state = 4;
#if __SIZEOF_POINTER__ > 4
                    m->targetX = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)));
#else
#line 175
                    m->targetX = *m->script++;
#endif
#line 176
#if __SIZEOF_POINTER__ > 4
                    m->targetY = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)));
#else
#line 176
                    m->targetY = *m->script++;
#endif
#line 177
#if __SIZEOF_POINTER__ > 4
                    m->rate = 1.0f / *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32)));
#else
#line 177
                    m->rate = 1.0f / *m->script++;
#endif
#line 178
                    break;
                case 4:
                    m->active = 1;
                    m->state = 5;
                    m->velY = 0.0f;
#if __SIZEOF_POINTER__ > 4
                    m->accelY = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32))) * (1.0f / 65536.0f);
#else
#line 183
                    m->accelY = *m->script++ * (1.0f / 65536.0f);
#endif
#line 184
                    break;
                case 5:
                    m->active = 1;
                    m->state = 6;
                    m->velX = 0.0f;
#if __SIZEOF_POINTER__ > 4
                    m->accelX = *((s32 *)n64c_guest_postinc(&(m->script), (long)sizeof(s32))) * (1.0f / 65536.0f);
#else
#line 189
                    m->accelX = *m->script++ * (1.0f / 65536.0f);
#endif
#line 190
                    break;
                default:
                    m->state = 1;
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(m->script, 0);
#else
#line 193
                    m->script = 0;
#endif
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
            if ((dx < 0.0f ? -dx < 0.25f : dx < 0.25f) && (dy < 0.0f ? -dy < 0.25f : dy < 0.25f)) {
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
        }
        if (next) {
            m->state = 2;
        }
    } while (next);
}

void OnScreen_DrawBevelBox(s32 x0,s32 y0,s32 x1,s32 y1,s32 border,s32 invert,s32 red,s32 green,s32 blue,s32 alpha) {
    u8 r=red,g=green,b=blue,a=alpha;
    s32 lightR,lightG,lightB,darkR,darkG,darkB;
    lightR=invert ? r>>1 : r<<1;
    lightG=invert ? g>>1 : g<<1;
    lightB=invert ? b>>1 : b<<1;
    darkR=invert ? r<<1 : r>>1;
    darkG=invert ? g<<1 : g>>1;
    darkB=invert ? b<<1 : b>>1;
    rectangle(x0,y0,x1,y1,r,g,b,a);
    rectangle(x0,y0,x1,y0+border,lightR,lightG,lightB,a);
    rectangle(x1-border,y0,x1,y1,lightR,lightG,lightB,a);
    rectangle(x0,y1-border,x1,y1,darkR,darkG,darkB,a);
    rectangle(x0,y0,x0+border,y1,darkR,darkG,darkB,a);
}

void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled, s32 rightAlign, s32 minDigits) {
    s32 sprites;
    s32 negative;
    s32 thousands;
    s32 hundreds;
    s32 tens;
    s32 ones;
    s32 rest;
    s32 last;
    s32 i;
    s32 place;
    s32 digit;
    f32 width;
    f32 scale;

    sprites = Scene_StartWorldEffect(&g_world, 4, 16, 1);
    if (sprites == 0) {
        return;
    }
    negative = 0;
    if (value < 0) {
        value = -value;
        negative = 1;
        if (value < 0) {
            goto release;
        }
    }
    thousands = value * 0.001f;
    rest = value - thousands * 1000;
    hundreds = rest * 0.01f;
    rest -= hundreds * 100;
    tens = rest * 0.1f;
    ones = rest - tens * 10;
    last = 3;
    if (thousands == 0) {
        last = 2;
        if (hundreds == 0) {
            last = tens != 0;
        }
    }
    if (last < minDigits - 1) {
        last = minDigits - 1;
    }
    if (negative) {
        OnScreen_DrawSpriteResource(4, 10, x, y, size, scaleY, scaled);
        x += size * 13.0f;
    }
    for (i = last; i >= 0; i--) {
        place = i;
        if (rightAlign) {
            place = last - i;
        }
        switch (place) {
        case 3:
            digit = thousands;
            break;
        case 2:
            digit = hundreds;
            break;
        case 1:
            digit = tens;
            break;
        case 0:
        default:
            digit = ones;
            break;
        }
        scale = 1.0f;
        if (digit == 1) {
            scale = 0.7f;
        }
        width = scale * (size * 13.0f);
        if (rightAlign) {
            x -= width;
        }
        if ((u32)digit < 10) {
            /* The pen moves by a fraction of a pixel a digit (a split screen scale, a digit 1 at 0.7), so the digit is drawn at
               its exact pen: the integer tile grid cut the pen to a whole pixel and the digits sat unevenly. */
            Text_DrawTileGridF(GUEST_PTR(sprites, void *), digit, x, y, size, scaleY, scaled);
        }
        if (!rightAlign) {
            x += width;
        }
    }
release:
#if __SIZEOF_POINTER__ > 4
    Cache_UnlockResource(0, GUEST_PTR(sprites, struct CacheResourceNode *));
#else
#line 338
    Cache_UnlockResource(0, (struct CacheResourceNode *)sprites);
#endif
#line 339
}

void OnScreen_SetupTextRendering(void) {
    u8 *texture;

    texture = OnScreen_GetFontTexture();
    if (texture != 0) {

        {
            Gfx *cmd;
#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 349
            cmd = g_displayListCursor++;
#endif
            gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 351
            cmd = g_displayListCursor++;
#endif
            gDPSetCycleType(cmd, G_CYC_2CYCLE);
        }

        Geometry_SetCombineMode(26);
        Geometry_SetModePreset(21);

        g_creditsTextDrawingEnabled = 0;
        {
        Gfx *cmd;
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 361
        cmd = g_displayListCursor++;
#endif
        gSPTexture(cmd, 32768, 32768, 0, 0, G_ON);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 363
        cmd = g_displayListCursor++;
#endif
        gDPSetTextureLUT(cmd, G_TT_NONE);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 365
        cmd = g_displayListCursor++;
#endif
        gDPSetTexturePersp(cmd, G_TP_NONE);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 367
        cmd = g_displayListCursor++;
#endif
        gDPSetTextureFilter(cmd, G_TF_BILERP);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 369
        cmd = g_displayListCursor++;
#endif
        gDPSetTextureImage(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 1, texture);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 371
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 373
        cmd = g_displayListCursor++;
#endif
        gDPLoadSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 375
        cmd = g_displayListCursor++;
#endif
        gDPLoadBlock(cmd, G_TX_LOADTILE, 0, 0, 143, 2048);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 377
        cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 379
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_4b, 2, 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 381
        cmd = g_displayListCursor++;
#endif
        gDPSetTileSize(cmd, G_TX_RENDERTILE, 0, 0, 92, 92);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 383
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_4b, 0, 0, 1, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 385
        cmd = g_displayListCursor++;
#endif
        gDPSetTileSize(cmd, 1, 0, 0, 60, 60);
        }

        OnScreen_SetTextColors(140, 140, 140, 140, 140, 140);
        OnScreen_SetTextScale(g_onscreenDefaultTextScale, g_onscreenDefaultTextScale);
        g_tutorialStatusBars.shadowX = 2;
        g_tutorialStatusBars.shadowY = 2;
    }
}

void OnScreen_LoadTextTileModeOne(void) {
    Gfx *cmd;
    u8 *v0;

    v0 = OnScreen_GetFontTexture();
    if (v0 != 0) {
        g_creditsTextDrawingEnabled = 1;
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 403
        cmd = g_displayListCursor++;
#endif
        gDPSetTextureImage(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 1, v0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 405
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 3, 0, G_TX_WRAP, 4, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 407
        cmd = g_displayListCursor++;
#endif
        gDPLoadSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 409
        cmd = g_displayListCursor++;
#endif
        gDPLoadBlock(cmd, G_TX_LOADTILE, 0, 0, 31, 2048);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 411
        cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 413
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_4b, 1, 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 3, 0, G_TX_WRAP, 4, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 415
        cmd = g_displayListCursor++;
#endif
        gDPSetTileSize(cmd, G_TX_RENDERTILE, 0, 0, 60, 28);
    }
}

void OnScreen_LoadTextTileModeTwo(void) {
    Gfx *cmd;
    u8 *v0;

    v0 = OnScreen_GetFontTexture();
    if (v0 != 0) {
        g_creditsTextDrawingEnabled = 2;
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 427
        cmd = g_displayListCursor++;
#endif
        gDPSetTextureImage(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 1, v0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 429
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 3, 0, G_TX_WRAP, 4, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 431
        cmd = g_displayListCursor++;
#endif
        gDPLoadSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 433
        cmd = g_displayListCursor++;
#endif
        gDPLoadBlock(cmd, G_TX_LOADTILE, 0, 0, 31, 2048);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 435
        cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 437
        cmd = g_displayListCursor++;
#endif
        gDPSetTile(cmd, G_IM_FMT_I, G_IM_SIZ_4b, 1, 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 3, 0, G_TX_WRAP, 4, 0);
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 439
        cmd = g_displayListCursor++;
#endif
        gDPSetTileSize(cmd, G_TX_RENDERTILE, 0, 0, 60, 28);
    }
}
