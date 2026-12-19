#include "COMMON/HOST_LIBC.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/STATEPAIR.H"
#include "COMMON/OBJRECAT18V6.H"
#include "TYPES.H"
#include "RESMGR/TSMOS_UPDATEFRONTEND.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/WORLD.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/AIPROFILE.H"
#include "GFX/TEXT/ONSCREEN_GETFONTTEXTURE.H"
#include "COMMON/ENTRYRECATE.H"
#include "ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "render/native_sky_data.h"
#include "gfx/n64c_dl_tags.h"

/* 802A8A94_4.CPP */
s32 OnScreen_UpdateMoverScript(void *);

extern void OnScreen_DrawStatusBar(void *hud, int which);

void OnScreen_InitMover(void *moverStorage, s16 x, s16 y)
{
  COverlay *mover = moverStorage;
  mover->handle = -1;
  mover->active = 0;
  mover->state = 0;
  mover->x = (f32) x;
  mover->y = (f32) y;
}

s32 OnScreen_StartMoverScript(void *widget, s32 *script) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct OverlayScriptTableView *) ((s8 *) widget))->script), script);
#else
#line 46
    (((struct OverlayScriptTableView *) ((s8 *) widget))->script) = script;
#endif
#line 47
    (((struct OverlayScriptTableView *) ((s8 *) widget))->state) = 2;
    return OnScreen_UpdateMoverScript(widget);
}

s32 OnScreen_StartFirstStatusBar(void *widget, s32 owner, s32 target) {
    (((struct OverlayScriptPrimaryRangeView *) ((s8 *) widget))->owner) = owner;
    (((struct OverlayScriptPrimaryRangeView *) ((s8 *) widget))->target) = target;
    (((struct OverlayScriptPrimaryRangeView *) ((s8 *) widget))->initialPercent) = 100;
    return OnScreen_StartMoverScript(widget, &g_firstStatusBarMoverScript);
}

void OnScreen_StartSecondStatusBar(struct OverlayScriptSecondaryRangeView *hud, s32 owner, s32 target) {
    hud->owner = owner;
    hud->target = target;
    hud->initialPercent = 100;
    OnScreen_StartMoverScript(&((Hud *)hud)->bars[1], &g_secondStatusBarMoverScript);
}

void OnScreen_SetFirstBarTarget(char *object, int value) {
    Hud *hud = (void *)object;
    hud->bars[0].target = value;
}

void OnScreen_SetSecondBarTarget(void *object, int value) {
    Hud *hud = (void *)object;
    hud->bars[1].target = value;
}

void OnScreen_DrawStatusBars(void *playerHud) {
    char pad[256];
    (void)pad;

    if (Tsmos_IsFrontendActive() == 1) {
        Tsmos_UpdateFrontend();
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
    }
    OnScreen_SetupTextRendering();
    OnScreen_LoadTextTileModeOne();
    OnScreen_SetTextScale(g_hudStatusBarTextScale, g_hudStatusBarTextScale);
    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
    Onscrn_SetupSpriteMode(g_gameSettings.hudFade);
    if (((Hud *)playerHud)->bars[0].enabled != 0) {
        OnScreen_DrawStatusBar(playerHud, 1);
    }
    if (((Hud *)playerHud)->bars[1].enabled != 0) {
        OnScreen_DrawStatusBar(playerHud, 2);
    }
}

/** Return the floating parameter selected by the current global mode. */
f32 OnScreen_GetGlyphWidth(void) {
    {
        s32 sw_mode_value = g_creditsTextDrawingEnabled;
        if ((unsigned int)sw_mode_value > 6) {
            goto sw_mode_default;
        }
        switch (sw_mode_value) {
        case 0: goto sw_mode_0;
        case 1: goto sw_mode_1;
        case 2: goto sw_mode_2;
        case 3: goto sw_mode_3;
        case 4: goto sw_mode_4;
        case 5: goto sw_mode_4;
        case 6: goto sw_mode_2;
        }
    }
    do {
    sw_mode_0:
        return 24.0f;
    sw_mode_1:
        return 12.0f;
    sw_mode_2:
    sw_mode_6:
        return 8.0f;
    sw_mode_3:
        return 6.0f;
    sw_mode_4:
    sw_mode_5:
        return 16.0f;
    sw_mode_default:
        return 1.0f;

    } while (0);
}

void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag) {
    OnScreenImageTableView *table;
    ImageTableEntry *entry;
    void *result;
    u8 entryTag;
    s32 remainder;

    *out = 0;
    if (handle != 0) {
#if __SIZEOF_POINTER__ > 4
        table = GUEST_GET(*(N64cGuestPtr *)handle, OnScreenImageTableView *);
#else
#line 140
        table = *handle;
#endif
        entry = &table->entries[0];
        remainder = index % table->count;
        remainder *= 8;
#if __SIZEOF_POINTER__ > 4
        remainder += GUEST_WORD(s32, entry);
        entry = GUEST_PTR(remainder, ImageTableEntry *);
#else
#line 146
        remainder += (s32)entry;
        entry = (ImageTableEntry *)remainder;
#endif
#line 148
        entryTag = entry->pad4[0];
        result = (u8 *)table + entry->offset;
        *tag = entryTag;
        *out = result;
    }
}

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 168
extern Gfx *g_displayListCursor;
#endif

extern s32 Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra);
extern void Cache_UnlockResource(void *cacheContext, void *resource);
extern s32 Geometry_SetModePreset(s32);
extern void Geometry_SetCombineMode(u32);

#if defined(VERSION_EU_X)
void OnScreen_GetImageDimensions(s32 resourceId, s32 frameIndex, s32 *widthOutput, s32 *heightOutput)
{
  void *imageEntry;
  s32 entryTag;
  void *imageData;
  s32 resourceHandle;
  if (g_screenImageResourcesEnabled != 0)
  {
    resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1);
    if (resourceHandle != 0)
    {
#if __SIZEOF_POINTER__ > 4
      OnScreen_GetImageEntry(GUEST_PTR((u32)resourceHandle, OnScreenImageTableView **), frameIndex, &imageEntry, &entryTag);
#else
      OnScreen_GetImageEntry(resourceHandle, frameIndex, &imageEntry, &entryTag);
#endif
      imageData = imageEntry;
      *widthOutput = ((ImageSet *)imageEntry)->width;
      *heightOutput = ((ImageSet *)imageData)->height;
#if __SIZEOF_POINTER__ > 4
      Cache_UnlockResource(0, GUEST_PTR((u32)resourceHandle, struct CacheResourceNode *));
#else
      Cache_UnlockResource(0, resourceHandle);
#endif
    }
  }
}
#endif

#if defined(VERSION_EU_X)
void OnScreen_SetupFillMode(void) {

    Gfx *gfx;

#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 202
    gfx = g_displayListCursor++;
#endif
    gDPPipeSync(gfx);
#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 204
    gfx = g_displayListCursor++;
#endif
    gDPSetCycleType(gfx, G_CYC_1CYCLE);
    Geometry_SetModePreset(21);
    Geometry_SetCombineMode(25);
}
#endif

#if defined(VERSION_EU_X)
void OnScreen_FillRectangle(s32 x0,s32 y0,s32 x1,s32 y1,u8 r,u8 g,u8 b,u8 a) {

#if __SIZEOF_POINTER__ > 4
 gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 214
 gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
 gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 255, 255, r, g, b, a);
#else
#line 215
 gDPSetPrimColor(g_displayListCursor++, 255, 255, r, g, b, a);
#endif
#if __SIZEOF_POINTER__ > 4
 gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((x0))>((0))?((x0)):((0)), ((y0))>((0))?((y0)):((0)), ((x1))>((0))?((x1)):((0)), ((y1))>((0))?((y1)):((0)));
#else
#line 216
 gDPFillRectangle(g_displayListCursor++, ((x0))>((0))?((x0)):((0)), ((y0))>((0))?((y0)):((0)), ((x1))>((0))?((x1)):((0)), ((y1))>((0))?((y1)):((0)));
#endif
}
#endif

#if defined(VERSION_EU_X)
extern s32 Scene_StartWorldEffect(void *,s32,s32,s32);
#if __SIZEOF_POINTER__ > 4
extern void Cache_UnlockResource(void *,struct CacheResourceNode *);
#else
extern void Cache_UnlockResource(s32,s32);
#endif

void OnScreen_SetTextColors(int topRed, int topGreen, int topBlue, int alpha, int bottomGreen, int bottomBlue) {
    g_tutorialStatusBars.envR = topRed;
    g_tutorialStatusBars.envG = topGreen;
    g_tutorialStatusBars.envB = topBlue;
    g_tutorialStatusBars.primR = alpha;
    g_tutorialStatusBars.primG = bottomGreen;
    g_tutorialStatusBars.primB = bottomBlue;
}
#endif

#if defined(VERSION_EU_X)
void OnScreen_SetTextScale(float scaleX, float scaleY) {
    g_tutorialStatusBars.width = scaleX;
    g_tutorialStatusBars.height = scaleY;
}
#endif

#if defined(VERSION_EU_X)
void OnScreen_DrawTextWithShadow(u8 *text, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 drawShadow, s32 alpha, s32 textFlags) {
    if (drawShadow != 0) {
        OnScreen_DrawTextGlyphs(text, x, y, scaleX, scaleY, 1, alpha, textFlags);
    }
    OnScreen_DrawTextGlyphs(text, x, y, scaleX, scaleY, 0, alpha, textFlags);
}
#endif

#if !(defined(VERSION_EU_X))

/* Appends a pipe synchronisation and an other-mode setting to the display list g_displayListCursor_SimpleDrawcachedmodel points
   into, then calls Geometry_SetModePreset with 0x15 and Geometry_SetCombineMode_GeometryDrawcharactereffectparts with 0x19. */

/* Emits pipe sync, primitive color and a rectangle with nonnegative coordinates. */

extern void Text_DrawTileGrid(void *handle, s32 index, int initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled);

void OnScreen_GetImageDimensions(s32 resourceId, s32 frameIndex, s32 *outWidth, s32 *outHeight)
{
  void *image;
  s32 imageTag;
  void *imageResource;
  s32 resourceHandle;
  if (g_screenImageResourcesEnabled != 0)
  {
    resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1);
    if (resourceHandle != 0)
    {
#if __SIZEOF_POINTER__ > 4
      OnScreen_GetImageEntry(GUEST_PTR(resourceHandle, OnScreenImageTableView **), frameIndex, &image, &imageTag);
#else
#line 257
      OnScreen_GetImageEntry(GUEST_PTR(resourceHandle, void *), frameIndex, &image, &imageTag);
#endif
#line 258
      imageResource = image;
      *outWidth = ((ImageSet *)image)->width;
      *outHeight = ((ImageSet *)imageResource)->height;
      Cache_UnlockResource(0, GUEST_PTR(resourceHandle, void *));
    }
  }
}

void OnScreen_SetupFillMode(void) {

    Gfx *gfx;

#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 270
    gfx = g_displayListCursor++;
#endif
    gDPPipeSync(gfx);
#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 272
    gfx = g_displayListCursor++;
#endif
    gDPSetCycleType(gfx, G_CYC_1CYCLE);
    Geometry_SetModePreset(21);
    Geometry_SetCombineMode(25);
}

void OnScreen_FillRectangle(s32 x0,s32 y0,s32 x1,s32 y1,u8 r,u8 g,u8 b,u8 a) {

#if __SIZEOF_POINTER__ > 4
 gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 280
 gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
 gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 255, 255, r, g, b, a);
#else
#line 281
 gDPSetPrimColor(g_displayListCursor++, 255, 255, r, g, b, a);
#endif
#if __SIZEOF_POINTER__ > 4
 gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((x0))>((0))?((x0)):((0)), ((y0))>((0))?((y0)):((0)), ((x1))>((0))?((x1)):((0)), ((y1))>((0))?((y1)):((0)));
#else
#line 282
 gDPFillRectangle(g_displayListCursor++, ((x0))>((0))?((x0)):((0)), ((y0))>((0))?((y0)):((0)), ((x1))>((0))?((x1)):((0)), ((y1))>((0))?((y1)):((0)));
#endif
}

/** Store six words into the global record. */
void OnScreen_SetTextColors(int environmentRed, int environmentGreen, int environmentBlue, int primitiveRed, int primitiveGreen, int primitiveBlue) {
    g_tutorialStatusBars.envR = environmentRed;
    g_tutorialStatusBars.envG = environmentGreen;
    g_tutorialStatusBars.envB = environmentBlue;
    g_tutorialStatusBars.primR = primitiveRed;
    g_tutorialStatusBars.primG = primitiveGreen;
    g_tutorialStatusBars.primB = primitiveBlue;
}

void OnScreen_SetTextScale(float horizontalScale, float verticalScale) {
    g_tutorialStatusBars.width = horizontalScale;
    g_tutorialStatusBars.height = verticalScale;
}

void OnScreen_DrawTextWithShadow(s32 text, f32 x, f32 y, f32 width, f32 height, s32 drawShadow, s32 alpha, s32 language) {
    if (drawShadow != 0) {
#if __SIZEOF_POINTER__ > 4
        OnScreen_DrawTextGlyphs(GUEST_PTR(text, u8 *), x, y, width, height, 1, alpha, language);
    }
    OnScreen_DrawTextGlyphs(GUEST_PTR(text, u8 *), x, y, width, height, 0, alpha, language);
#else
#line 302
        OnScreen_DrawTextGlyphs(GUEST_PTR(text, void *), x, y, width, height, 1, alpha, language);
    }
    OnScreen_DrawTextGlyphs(GUEST_PTR(text, void *), x, y, width, height, 0, alpha, language);
#endif
#line 305
}

#endif

extern void Text_DrawTileGrid(void *handle, s32 index, int initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled);
s32 OnScreen_DrawSpriteResource(s32 resourceId, s32 index, s16 x, s16 y, f32 scaleX, f32 scaleY, s32 scaled) {

    s32 resourceHandle;

#if __SIZEOF_POINTER__ > 4
    if ((u32)(g_displayListCapacityUsRev1 - ((GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) >> 3)) < 1000
#else
#line 314
    if ((u32)(g_displayListCapacityUsRev1 - (((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) >> 3)) < 1000
#endif
#line 315
        || g_screenImageResourcesEnabled == 0
        || (resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1), resourceHandle == 0)) {
        return 0;
    }
    Text_DrawTileGrid(GUEST_PTR(resourceHandle, void *), index, x, y, scaleX, scaleY, scaled);
    Cache_UnlockResource(0, GUEST_PTR(resourceHandle, void *));
    return 1;
}

#if __SIZEOF_POINTER__ > 4
/* The intensity sprite of OnScreen_DrawSpriteResource (index 0, scaled) as native texture rectangles, one per tile of
 * its grid, written as tagged no-ops in the place of the guest's tile commands. env is the guest's environment colour.
 * Returns 1 when drawn. It returns 0 and writes nothing when the sprite is not an intensity grid or the renderer cannot
 * draw a tile, and the caller then draws the guest's commands. */
extern float g_maskedImageRectangleCoordinateScale;
static inline s32 onscrn_flare_round(f32 value) {
    return value <= 0.0f ? 0 : (s32)(value + 0.5f);
}
s32 OnScreen_DrawFlareSpriteNative(s32 resourceId, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]) {
    s32 resourceHandle;
    void *resource;
    u8 intensity;
    TextureTileGrid *grid;
    TextureTileBlock *tile;
    f32 px, py, column, row;
    s32 done = 0;
    int pass;

    if (n64c_sky_flare_native_tile == 0 || g_screenImageResourcesEnabled == 0 ||
        (resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1), resourceHandle == 0)) {
        return 0;
    }
    OnScreen_GetImageEntry(GUEST_PTR((u32)resourceHandle, OnScreenImageTableView **), 0, &resource, &intensity);
    grid = resource;
    if (grid != 0 && intensity != 0) {
        /* Pass 0 asks the renderer about every tile, pass 1 writes them, so a sprite is never half native. */
        for (pass = 0; pass < 2; pass++) {
            tile = (TextureTileBlock *)grid->blocks;
            py = (f32)y;
            row = (f32)grid->rows;
            while (row-- != 0.0f) {
                u32 height = 0;
                column = (f32)grid->columns;
                px = (f32)x;
                while (column-- != 0.0f) {
                    u32 width = tile->width;
                    N64cSkyFlareTile native;
                    height = tile->height;
                    native.pixels = tile->pixels;
                    native.width = width;
                    native.height = height;
                    native.left = (u32)onscrn_flare_round(px * g_maskedImageRectangleCoordinateScale);
                    native.top = (u32)onscrn_flare_round(py * g_maskedImageRectangleCoordinateScale);
                    native.right = (u32)onscrn_flare_round((px + width * scaleX) * g_maskedImageRectangleCoordinateScale);
                    native.bottom = (u32)onscrn_flare_round((py + height * scaleY) * g_maskedImageRectangleCoordinateScale);
                    native.dsdx = scaleX != 0.0f ? (s32)((f32)(1 << 10) / scaleX) : 1 << 10;
                    native.dtdy = scaleY != 0.0f ? (s32)((f32)(1 << 10) / scaleY) : 1 << 10;
                    native.env[0] = env[0];
                    native.env[1] = env[1];
                    native.env[2] = env[2];
                    native.env[3] = env[3];
                    if (pass == 0) {
                        if (!n64c_sky_flare_native_tile(&native, 0)) { done = -1; break; }
                    } else {
                        u64 parts[N64C_DL_TEXRECT_PARTS];
                        unsigned part;
                        if (!n64c_sky_flare_native_tile(&native, parts)) { done = -1; break; }
                        for (part = 0; part < N64C_DL_TEXRECT_PARTS; part++) {
                            Gfx *tag = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
                            tag->words.w0 = n64c_dl_texrect_w0(parts[part]);
                            tag->words.w1 = n64c_dl_texrect_w1(part, parts[part]);
                        }
                        done = 1;
                    }
                    px += (f32)width * scaleX;
                    tile = (TextureTileBlock *)((u8 *)tile + ((width * height >> 1)));
                    tile++;
                }
                if (done < 0) break;
                py += (f32)height * scaleY;
            }
            if (done < 0) break;
        }
    } else {
        done = -1;
    }
    Cache_UnlockResource(0, GUEST_PTR(resourceHandle, void *));
    return done > 0;
}
#endif

extern u8 g_onScreenFontTextureStorage[144];

#if __SIZEOF_POINTER__ > 4
typedef struct ResourceView {
    N64cGuestPtr data;
    u8 type;
} ResourceView;
#else
#line 326
typedef struct ResourceView {
    u8 *data;
    u8 type;
} ResourceView;
#endif
void OnScreen_LoadFontTexture(void) {
    OnScreenImageTableView **handle;
    OnScreenImageTableView *table;
    ImageTableEntry *entry;
    ResourceView view;
    u8 entryTag;
    s32 remainder;
    void *result;
    void *base;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_onScreenFontTexture, 0);
#else
#line 339
    g_onScreenFontTexture = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    handle = GUEST_PTR(Scene_StartWorldEffect(&g_world, 2, 0, 1), OnScreenImageTableView **);
#else
#line 340
    handle = GUEST_PTR(Scene_StartWorldEffect(&g_world, 2, 0, 1), void *);
#endif
#line 341
    if (handle != 0) {
#if __SIZEOF_POINTER__ > 4
        table = GUEST_GET(*(N64cGuestPtr *)handle, OnScreenImageTableView *);
#else
#line 140
        table = *handle;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(view.data, 0);
#else
#line 343
        view.data = 0;
#endif
        entry = &table->entries[0];
        remainder = 0 % table->count;
        entry += remainder;
        base = table;
        result = base + entry->offset;
        entryTag = entry->pad4[0];
        view.type = entryTag;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(view.data, result);
#else
#line 351
        view.data = result;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(view.data, u8 *) != 0) {
#else
#line 352
        if (view.data != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(view.data, GUEST_GET(view.data, u8 *) + 0x10);
#else
#line 353
            view.data += 0x10;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        Libc_CopyBytes(g_onScreenFontTextureStorage, GUEST_GET(view.data, u8 *), 144);
#else
#line 355
        Libc_CopyBytes(g_onScreenFontTextureStorage, view.data, 144);
#endif
        Cache_UnlockResource(0, handle);
#line 357
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_onScreenFontTexture, g_onScreenFontTextureStorage);
#else
#line 357
        g_onScreenFontTexture = g_onScreenFontTextureStorage;
#endif
    }
}

/** Return the global word at g_onScreenFontTexture. */

u8 *OnScreen_GetFontTexture(void) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_onScreenFontTexture, u8 *);
#else
#line 364
    return g_onScreenFontTexture;
#endif
}

/* Draws a grid of 16-bit image tiles with a 4-bit mask: the header holds the column and row counts,
   each tile holds its width, height, two bytes per pixel and then half a byte per pixel of mask,
   and every tile goes to OnScreen_DrawTextureWithOpacity at the running position, advancing x by the tile width and
   y by the last tile height per row. Adapted from Pickup_DrawIntensityTileGrid with the mask pointer added. */

extern void OnScreen_DrawTextureWithOpacity(s32 *pixels, char *mask, s32 x, int y, s32 w, s32 h);

void OnScreen_DrawMaskedTileGrid(u16 *grid, s16 x0, s32 y) {
    s32 *tile;
    s32 rows;
    s32 cols;
    s32 x;
    s32 w;
    s32 h;
    u32 area;

    tile = (s32 *)(grid + 4);
    h = 0;
    rows = grid[1];
    while (--rows != -1) {
        x = x0;
        cols = grid[0];
        while (--cols != -1) {
            w = tile[0];
            h = tile[1];
            area = w * h;
            OnScreen_DrawTextureWithOpacity(tile + 2, (char *)tile + (area * 2 + 8), x, y, w, h);
            x += w;
            tile = (s32 *)((char *)tile + (area * 2 + (area >> 1)));
            tile += 2;
        }
        y += h;
    }
}

/* Draws a grid of 16-bit image tiles with a 4-bit mask scaled by sx and sy: the header holds the column
   and row counts, each tile holds its width, height, two bytes per pixel and then half a byte per pixel
   of mask, and every tile goes to OnScreen_DrawScaledMaskedImage at the running float position, advancing x by the
   scaled tile width and y by the scaled last tile height per row. Scaled counterpart of
   OnScreen_DrawMaskedTileGrid; the float counters count down with `rows-- != 0.0f` as in Pickup_DrawScaledIntensityTileGrid. */
extern void OnScreen_DrawScaledMaskedImage(void *pTexture, void *pOpacity, float XPos, float YPos, int TextureWidth, int TextureHeight, float ScaleX, float ScaleY);
void OnScreen_DrawScaledMaskedTileGrid(u16 *grid, f32 x0, f32 y, f32 sx, f32 sy) {
    u32 *tile;
    f32 rows;
    f32 cols;
    f32 x;
    u32 w;
    u32 h;
    u32 area;

    tile = (u32 *)(grid + 4);
    h = 0;
    rows = grid[1];
    while (rows-- != 0.0f) {
        x = x0;
        cols = grid[0];
        while (cols-- != 0.0f) {
            w = tile[0];
            h = tile[1];
            area = w * h;
            OnScreen_DrawScaledMaskedImage(tile + 2, (char *)tile + (area * 2 + 8), x, y, w, h, sx, sy);
            x += w * sx;
            tile = (u32 *)((char *)tile + (area * 2 + (area >> 1)));
            tile += 2;
        }
        y += h * sy;
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../include/PORT/GUEST_CHECKS/SRC_ONSCRN_ONSCREEN_DRAWSCALEDMASKEDTILEGRID_C.H")
#include "../../include/PORT/GUEST_CHECKS/SRC_ONSCRN_ONSCREEN_DRAWSCALEDMASKEDTILEGRID_C.H"
#endif
#endif
/* end of guest layout checks */
