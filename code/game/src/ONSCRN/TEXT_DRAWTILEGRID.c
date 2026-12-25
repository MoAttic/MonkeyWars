#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "include_asm.h"

#include "ONSCRN/HUD_DRAW.H"
#include "renderer/r_font.h"
#include "ui/hud.h"

void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag);

/**
 * Hands the first tile of one font glyph to the font cache the renderer draws HUD text from.
 * @param handle Font resource of the language.
 * @param index Glyph index in the font resource.
 * @param language The game's text language, which picks its font.
 * @param code Character code the glyph draws.
 */
void Text_RememberGlyphCell(void *handle, s32 index, int language, int code, int cellWidth) {
    void *resource = NULL;
    u8 intensity = 0;
    TextureTileGrid *grid;
    if (!handle)
        return;
    OnScreen_GetImageEntry((OnScreenImageTableView **)handle, index, &resource, &intensity);
    grid = resource;
    if (!grid || !intensity)
        return;
    const TextureTileBlock *block = (const TextureTileBlock *)grid->blocks;
    R_FontRememberCell(language, (unsigned)code, block->pixels, (int)block->width, (int)block->height, cellWidth);
}

void Text_RememberGlyph(void *handle, s32 index, int language, int code) {
    Text_RememberGlyphCell(handle, index, language, code, 0);
}

/** Where one image grid goes and how it is drawn. A language below zero hands no glyph to the font cache, and a null
 * corner draws plain tiles. */
typedef struct GridDraw {
    f32 x, y, sx, sy;
    u32 rgba;
    int language, code;
    const HudCorner *corner;
} GridDraw;

static void draw_grid(void *handle, s32 index, const GridDraw *draw) {
    void *resource = NULL;
    u8 intensity = 0;
    if (!handle)
        return;
    OnScreen_GetImageEntry((OnScreenImageTableView **)handle, index, &resource, &intensity);
    TextureTileGrid *grid = resource;
    if (!grid)
        return;
    const HudCorner *corner = draw->corner;
    TextureTileBlock *tile = (TextureTileBlock *)grid->blocks;
    const float square = Hud_TextAspectScale();
    float y = draw->y;
    int row, col;
    for (row = 0; row < grid->rows; ++row) {
        float x = draw->x, h = 0;
        for (col = 0; col < grid->columns; ++col) {
            int width = (int)tile->width, height = (int)tile->height;
            size_t area = (size_t)width * (size_t)height;
            float w = (float)width * draw->sx * (corner ? 1.0f : square);
            h = (float)height * draw->sy;
            if (draw->language >= 0 && intensity && !row && !col)
                R_FontRemember(draw->language, (unsigned)draw->code, tile->pixels, width, height);
            const u8 *mask = intensity ? NULL : tile->pixels + area * 2;
            if (corner)
                Hud_FlashTile(intensity ? tile->pixels : mask, width, height, x, y, corner->sx, corner->sy,
                              corner->left, corner->top, corner->right, corner->bottom, draw->rgba);
            else
                Hud_Tile(tile->pixels, mask, width, height, x, y, w, h, draw->rgba);
            x += w;
            tile = (TextureTileBlock *)((u8 *)(tile + 1) + area / 2 + (intensity ? 0 : area * 2));
        }
        y += h;
    }
}

void Text_DrawTileGridF(void *handle, s32 index, f32 start, f32 y, f32 sx, f32 sy, s32 scaled,
                        u32 rgba, int language, int code) {
    const GridDraw draw = {start, y, scaled ? sx : 1.0f, scaled ? sy : 1.0f, rgba, language, code, NULL};
    draw_grid(handle, index, &draw);
}

void OnScreen_DrawFlashGrid(void *handle, s32 index, const HudCorner *corner, u32 tint) {
    const GridDraw draw = {corner->x, corner->y, corner->sx, corner->sy, tint, -1, 0, corner};
    draw_grid(handle, index, &draw);
}

void Text_DrawTileGrid(void *handle, s32 index, s32 x, s16 y, f32 sx, f32 sy, s32 scaled) {
    Text_DrawTileGridF(handle, index, (float)x, (float)y, sx, sy, scaled, 0xffffffffu, -1, 0);
}

void OnScreen_DrawScaledMaskedImage(void *pixels, void *mask, float x, float y, int w, int h, float sx, float sy) {
    Hud_Tile(pixels, mask, w, h, x, y, (float)w * sx * Hud_TextAspectScale(), (float)h * sy, 0xffffffffu);
}

void OnScreen_DrawTextureWithOpacity(s32 *pixels, char *mask, s32 x, int y, s32 w, s32 h) {
    OnScreen_DrawScaledMaskedImage(pixels, mask, (float)x, (float)y, w, h, 1, 1);
}

void OnScreen_DrawScaledIntensityTexture(u32 *pixels, f32 x, f32 y, u32 w, u32 h, f32 sx, f32 sy) {
    OnScreen_DrawScaledMaskedImage(pixels, NULL, x, y, (int)w, (int)h, sx, sy);
}

void OnScreen_DrawIntensityTexture(s32 *pixels, s32 x, int y, s32 w, s32 h) {
    OnScreen_DrawScaledMaskedImage(pixels, NULL, (float)x, (float)y, w, h, 1, 1);
}

/* The status bar digit advance for a one. */
const float g_OnScreen_DrawStatusBarsConstantWords[1] = {
    0.7f,
};
