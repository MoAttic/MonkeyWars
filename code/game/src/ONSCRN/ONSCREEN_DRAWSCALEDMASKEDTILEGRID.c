#include <string.h>
#include "PORT/MENU_SEAM.H"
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
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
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
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_ANCHOR.H"
#include "PORT/BOSS_GAUGES.H"
#include "ONSCRN/PACK_PICTURE.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"

/* 802A8A94_4.CPP */
void OnScreen_UpdateMoverScript(COverlay *mover);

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
    COverlay *mover = widget;
    mover->script = script;
#line 47
    mover->state = 2;
    mover->seconds = 0.0f;
    OnScreen_UpdateMoverScript(mover);
    return 0;
}

s32 OnScreen_StartFirstStatusBar(void *storage, void *owner, void *target) {
    Bar *bar = &((Hud *)storage)->bars[0];
    bar->enabled = owner != 0;
    bar->label = target;
    bar->target = 100;
    return OnScreen_StartMoverScript(bar, (s32 *)g_firstStatusBarMoverScript);
}

void OnScreen_StartSecondStatusBar(void *storage, void *owner, void *target) {
    Bar *bar = &((Hud *)storage)->bars[1];
    bar->enabled = owner != 0;
    bar->label = target;
    bar->target = 100;
    OnScreen_StartMoverScript(bar, (s32 *)g_secondStatusBarMoverScript);
}

void OnScreen_SetFirstBarTarget(char *object, int value) {
    Hud *hud = (void *)object;
    hud->bars[0].target = value;
}

void OnScreen_SetSecondBarTarget(void *object, int value) {
    Hud *hud = (void *)object;
    hud->bars[1].target = value;
}

void OnScreen_SettleStatusBars(void *object) {
    Hud *hud = (void *)object;
    hud->bars[0].mover.handle = hud->bars[0].target;
    hud->bars[1].mover.handle = hud->bars[1].target;
}

void OnScreen_DrawStatusBars(void *playerHud) {
    if (G_FrontendActive()) {
        Geometry_InvalidateMaterialKeys();
        TextLoad_ResetTextureCache();
    }
    OnScreen_SetupTextRendering();
    OnScreen_LoadTextTileModeOne();
    OnScreen_SetTextScale(g_hudStatusBarTextScale, g_hudStatusBarTextScale);
    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
    /* The gauges glide in from above the screen and hang from its top edge. */
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_CENTRE, HUD_ANCHOR_TOP);
    if (((Hud *)playerHud)->bars[0].enabled != 0) {
        OnScreen_DrawStatusBar(playerHud, 1);
    }
    if (((Hud *)playerHud)->bars[1].enabled != 0) {
        OnScreen_DrawStatusBar(playerHud, 2);
    }
    HUD_ANCHOR_END();
}

void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag) {
    OnScreenImageTableView *table;
    ImageTableEntry *entry;
    void *result;
    u8 entryTag;

    *out = 0;
    *tag = 0;
    if (handle != 0) {
        table = ((OnScreenImageTableView *)(*(void **)handle));
        if (table->count <= 0) {
            return; /* an empty table holds no image */
        }
        /* A negative index wraps from the end of the table, as a positive one wraps from the start. */
        s32 slot = index % table->count;
        if (slot < 0) {
            slot += table->count;
        }
        entry = &table->entries[slot];
#line 148
        entryTag = entry->tag;
        result = (u8 *)table + entry->offset;
        *tag = entryTag;
        *out = result;
    }
}


extern void *Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra);
extern void Cache_UnlockResource(void *cacheContext, void *resource);


/* Emits pipe sync, primitive color and a rectangle with nonnegative coordinates. */

extern void Text_DrawTileGrid(void *handle, s32 index, int initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled);

void OnScreen_GetImageDimensions(s32 resourceId, s32 frameIndex, s32 *outWidth, s32 *outHeight)
{
  void *image;
  u8 imageTag;
  void *imageResource;
  void *resourceHandle;
  if (resourceId >= PACK_PICTURE_FIRST)
  {
    PackPicture_Size(resourceId, outWidth, outHeight);
    return;
  }
  if (g_screenImageResourcesEnabled != 0)
  {
    resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1);
    if (resourceHandle != 0)
    {
      OnScreen_GetImageEntry(((OnScreenImageTableView **)(resourceHandle)), frameIndex, &image, &imageTag);
#line 258
      imageResource = image;
      if (imageResource != 0) {
        *outWidth = ((ImageSet *)image)->width;
        *outHeight = ((ImageSet *)imageResource)->height;
      }
      Cache_UnlockResource(0, ((void *)(resourceHandle)));
    }
  }
}

void OnScreen_FillRectangle(s32 x0,s32 y0,s32 x1,s32 y1,u8 r,u8 g,u8 b,u8 a) {

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    Hud_ArtFill((f32)x0, (f32)y0, (f32)x1, (f32)y1, r, g, b, a);
}

/** Store six words into the global record. */
void OnScreen_SetTextColors(int environmentRed, int environmentGreen, int environmentBlue, int primitiveRed, int primitiveGreen, int primitiveBlue) {
    const int environment[3] = {environmentRed, environmentGreen, environmentBlue};
    const int primitive[3] = {primitiveRed, primitiveGreen, primitiveBlue};
    g_tutorialStatusBars.envR = environment[0];
    g_tutorialStatusBars.envG = environment[1];
    g_tutorialStatusBars.envB = environment[2];
    g_tutorialStatusBars.primR = primitive[0];
    g_tutorialStatusBars.primG = primitive[1];
    g_tutorialStatusBars.primB = primitive[2];
}

void OnScreen_SetTextScale(float horizontalScale, float verticalScale) {
    g_tutorialStatusBars.width = horizontalScale;
    g_tutorialStatusBars.height = verticalScale;
}

void OnScreen_DrawTextWithShadow(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 drawShadow, s32 alpha, s32 language) {
    if (drawShadow != 0) {
        OnScreen_DrawTextGlyphs(text, x, y, width, height, 1, alpha, language);
    }
    OnScreen_DrawTextGlyphs(text, x, y, width, height, 0, alpha, language);
#line 305
}


extern void Text_DrawTileGrid(void *handle, s32 index, int initialX, s16 initialY, f32 scaleX, f32 scaleY, s32 scaled);
extern void Text_DrawTileGridF(void *, s32, f32, f32, f32, f32, s32, u32, int, int);
extern void OnScreen_DrawFlashGrid(void *, s32, const HudCorner *, u32);
void OnScreen_DrawFlashCorner(s32 index, const HudCorner *corner, u32 tint) {
    if (!g_screenImageResourcesEnabled)
        return;
    void *handle = Scene_StartWorldEffect(&g_world, 520, 0, 1);
    if (!handle)
        __builtin_trap();
    void *resource = handle;
    OnScreen_DrawFlashGrid(resource, index, corner, tint);
    Cache_UnlockResource(0, resource);
}

s32 OnScreen_DrawSpriteResource(s32 resourceId, s32 index, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba) {
    void *resourceHandle;
    if (resourceId >= PACK_PICTURE_FIRST) {
        const f32 across = scaled ? scaleX : 1.0f;
        const f32 down = scaled ? scaleY : 1.0f;
        return PackPicture_Draw(resourceId, x, y, across, down, rgba);
    }
    if (g_screenImageResourcesEnabled == 0) {
        return 0;
    }
    resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1);
    if (resourceHandle == 0) {
        return 0;
    }
    Text_DrawTileGridF(resourceHandle, index, x, y, scaleX, scaleY, scaled, rgba, -1, 0);
    Cache_UnlockResource(0, resourceHandle);
    return 1;
}

/* Draws the intensity sprite of OnScreen_DrawSpriteResource (index 0, scaled) as one HUD tile per tile of its grid, tinted
 * by env. A sprite that is not an intensity grid or whose resource is absent draws nothing. */
void OnScreen_DrawFlareSpriteNative(s32 resourceId, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]) {
    void *resourceHandle;
    void *resource;
    u8 intensity;
    TextureTileGrid *grid;
    TextureTileBlock *tile;
    f32 px, py, column, row;
    const f32 origin[2] = {(f32)x, (f32)y};
    const u32 tint = ((u32)env[0] << 24U) | ((u32)env[1] << 16U) | ((u32)env[2] << 8U) | (u32)env[3];

    if (g_screenImageResourcesEnabled == 0) {
        return;
    }
    resourceHandle = Scene_StartWorldEffect(&g_world, resourceId, 0, 1);
    if (resourceHandle == 0) {
        return;
    }
    OnScreen_GetImageEntry(((OnScreenImageTableView **)(resourceHandle)), 0, &resource, &intensity);
    grid = resource;
    if (grid != 0 && intensity != 0) {
        tile = (TextureTileBlock *)(void *)grid->blocks;
        py = origin[1];
        row = (f32)grid->rows;
        while (row-- != 0.0f) {
            u32 height = 0;
            column = (f32)grid->columns;
            px = origin[0];
            while (column-- != 0.0f) {
                u32 width = tile->width;
                const f32 drawn = (f32)width * scaleX * Hud_TextAspectScale();
                height = tile->height;
                Hud_Tile(tile->pixels, NULL, (int)width, (int)height, px, py, drawn, (f32)height * scaleY, tint);
                px += drawn;
                tile = (TextureTileBlock *)(void *)((u8 *)tile + ((width * height >> 1U)));
                tile++;
            }
            py += (f32)height * scaleY;
        }
    }
    Cache_UnlockResource(0, ((void *)(resourceHandle)));
}

extern u8 g_onScreenFontTextureStorage[144];

typedef struct ResourceView {
    void *data;
    u8 type;
} ResourceView;
void OnScreen_LoadFontTexture(void) {
    OnScreenImageTableView **handle;
    OnScreenImageTableView *table;
    ImageTableEntry *entry;
    ResourceView view;
    u8 entryTag;
    void *result;
    void *base;
    ((g_onScreenFontTexture) = (0));
    handle = ((OnScreenImageTableView **)(Scene_StartWorldEffect(&g_world, 2, 0, 1)));
#line 341
    if (handle != 0) {
        table = ((OnScreenImageTableView *)(*(void **)handle));
        ((view.data) = (0));
        entry = &table->entries[0];
        base = table;
        result = (u8 *)base + entry->offset;
        entryTag = entry->tag;
        view.type = entryTag;
        ((view.data) = (result));
        if (((u8 *)(view.data)) != 0) {
            ((view.data) = (((u8 *)(view.data)) + 0x10));
        }
        memcpy(g_onScreenFontTextureStorage, ((u8 *)(view.data)), 144);
        Cache_UnlockResource(0, (void *)handle);
#line 357
        ((g_onScreenFontTexture) = (g_onScreenFontTextureStorage));
    }
}

/** Return the global word at g_onScreenFontTexture. */

u8 *OnScreen_GetFontTexture(void) {
    return ((u8 *)(g_onScreenFontTexture));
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

    tile = (s32 *)(void *)(grid + 4);
    h = 0;
    rows = grid[1];
    while (--rows != -1) {
        x = x0;
        cols = grid[0];
        while (--cols != -1) {
            w = tile[0];
            h = tile[1];
            area = (u32)(w * h);
            OnScreen_DrawTextureWithOpacity(tile + 2, (char *)tile + (area * 2 + 8), x, y, w, h);
            x += w;
            tile = (s32 *)(void *)((char *)tile + (area * 2 + (area >> 1U)));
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

    tile = (u32 *)(void *)(grid + 4);
    h = 0;
    rows = grid[1];
    while (rows-- != 0.0f) {
        x = x0;
        cols = grid[0];
        while (cols-- != 0.0f) {
            w = tile[0];
            h = tile[1];
            area = w * h;
            OnScreen_DrawScaledMaskedImage(tile + 2, (char *)tile + (area * 2 + 8), x, y, (int)w, (int)h, sx, sy);
            x += (f32)w * sx;
            tile = (u32 *)(void *)((char *)tile + (area * 2 + (area >> 1U)));
            tile += 2;
        }
        y += (f32)h * sy;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
