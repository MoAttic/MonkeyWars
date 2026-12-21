#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "include_asm.h"

#include "ui/ui_submit.h"
#include "renderer/r_font.h"

void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag);

void Text_DrawTileGridF(void *handle, s32 index, f32 start, f32 y, f32 sx, f32 sy, s32 scaled,
                        u32 rgba, int language, int code) {
    void *resource = NULL;
    u8 intensity = 0;
    if (!handle)
        return;
    OnScreen_GetImageEntry(handle, index, &resource, &intensity);
    TextureTileGrid *grid = resource;
    if (!grid)
        return;
    if (!scaled)
        sx = sy = 1.0f;
    TextureTileBlock *tile = (TextureTileBlock *)grid->blocks;
    int row, col;
    for (row = 0; row < grid->rows; ++row) {
        float x = start, h = 0;
        for (col = 0; col < grid->columns; ++col) {
            int width = tile->width, height = tile->height;
            size_t area = (size_t)width * (size_t)height;
            float w = (float)width * sx;
            h = (float)height * sy;
            if (language >= 0 && intensity && !row && !col)
                R_FontRemember(language, (unsigned)code, tile->pixels, width, height);
            UI_DrawTile(tile->pixels, intensity ? NULL : tile->pixels + area * 2, width, height,
                        x, y, w, h, rgba, (float)g_hudReferenceViewportWidth, (float)g_hudReferenceViewportHeight);
            x += w;
            tile = (TextureTileBlock *)((u8 *)(tile + 1) + area / 2 + (intensity ? 0 : area * 2));
        }
        y += h;
    }
}

void Text_DrawTileGrid(void *handle, s32 index, s32 x, s16 y, f32 sx, f32 sy, s32 scaled) {
    Text_DrawTileGridF(handle, index, (float)x, (float)y, sx, sy, scaled, 0xffffffffu, -1, 0);
}

void OnScreen_DrawScaledMaskedImage(void *pixels, void *mask, float x, float y, int w, int h, float sx, float sy) {
    UI_DrawTile(pixels, mask, w, h, x, y, (float)w * sx, (float)h * sy, 0xffffffffu,
                (float)g_hudReferenceViewportWidth, (float)g_hudReferenceViewportHeight);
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
