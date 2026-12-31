#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "include_asm.h"

#include "ONSCRN/HUD_DRAW.H"
#include "ONSCRN/ONSCREEN_DRAWSPRITETURN.H"
#include "PORT/GAME_FAIL.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "ui/hud.h"
#include "ONSCRN/TEXT_DRAWTILEGRID.H"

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
    const TextureTileBlock *block = (const TextureTileBlock *)(void *)grid->blocks;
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
    const R_ImagePlay *play; /* the textures it runs through, or null for an image that stands */
} GridDraw;

/** The tile stored after one of its grid. */
static const TextureTileBlock *next_tile(const TextureTileBlock *tile, bool intensity) {
    const size_t area = (size_t)tile->width * (size_t)tile->height;
    return (const TextureTileBlock *)(const void *)((const u8 *)(tile + 1) + area / 2 + (intensity ? 0 : area * 2));
}

/**
 * Walks the tiles of a grid to their places in the one image they were cut from.
 * @param grid Tile grid.
 * @param intensity True for four bit intensity tiles.
 * @param picture Receives the decoded image, or NULL to measure it only.
 * @param width In: texels in a row of the picture, unused while measuring. Out: width of the image.
 * @param height Receives the height of the image.
 */
static void assemble(const TextureTileGrid *grid, bool intensity, u8 *picture, size_t *width, size_t *height) {
    const TextureTileBlock *tile = (const TextureTileBlock *)(const void *)grid->blocks;
    const size_t stride = *width;
    size_t widest = 0, tallest = 0, top = 0;
    int row, col;
    for (row = 0; row < grid->rows; ++row) {
        size_t left = 0, rowHeight = 0;
        for (col = 0; col < grid->columns; ++col) {
            const size_t area = (size_t)tile->width * (size_t)tile->height;
            if (picture)
                Hud_TileDecode(picture + (top * stride + left) * 4u, stride, tile->pixels,
                               intensity ? NULL : tile->pixels + area * 2, (int)tile->width, (int)tile->height);
            left += tile->width;
            rowHeight = tile->height;
            if (top + rowHeight > tallest)
                tallest = top + rowHeight;
            tile = next_tile(tile, intensity);
        }
        if (left > widest)
            widest = left;
        top += rowHeight;
    }
    *width = widest;
    *height = tallest;
}

/**
 * Decodes a grid into one picture.
 * @param grid Tile grid.
 * @param intensity True for four bit intensity tiles.
 * @param width Width of the picture, from assemble.
 * @param height Height of the picture, from assemble.
 * @return Newly allocated texels, released with free.
 */
static u8 *picture_of(const TextureTileGrid *grid, bool intensity, size_t width, size_t height) {
    u8 *picture = calloc(width * height, 4u);
    if (!picture)
        G_Fatal("no memory for a %zux%zu HUD picture", width, height);
    assemble(grid, intensity, picture, &width, &height);
    return picture;
}

/** Registers one image of a set as draw_picture asks for it. Gives its texture, or R_TEXTURE_NONE for one with no texels. */
static u32 register_picture(const TextureTileGrid *grid, bool intensity) {
    size_t width = 0, height = 0;
    assemble(grid, intensity, NULL, &width, &height);
    if (!width || !height)
        return R_TEXTURE_NONE;
    u8 *picture = picture_of(grid, intensity, width, height);
    const u32 texture = Hud_PictureRegister(picture, (int)width, (int)height);
    free(picture);
    return texture;
}

/** Registers one intensity tile as Hud_Tile asks for it. */
static void register_tile(const TextureTileBlock *tile) {
    const size_t area = (size_t)tile->width * (size_t)tile->height;
    u8 *texels = malloc(area * 4u);
    if (!texels)
        G_Fatal("no memory for a %ux%u HUD tile", (unsigned)tile->width, (unsigned)tile->height);
    Hud_TileDecode(texels, tile->width, tile->pixels, NULL, (int)tile->width, (int)tile->height);
    Hud_PictureRegister(texels, (int)tile->width, (int)tile->height);
    free(texels);
}

/** Registers every tile of a grid on its own, as the lens flare or the screen flash asks for it. */
static void register_tiles(const TextureTileGrid *grid, bool intensity, HudImageUse use) {
    const TextureTileBlock *tile = (const TextureTileBlock *)(const void *)grid->blocks;
    const size_t tiles = (size_t)grid->rows * grid->columns;
    for (size_t i = 0; i < tiles; ++i) {
        const size_t area = (size_t)tile->width * (size_t)tile->height;
        if (area && use == HUD_IMAGE_FLASH)
            Hud_FlashRegister(intensity ? tile->pixels : tile->pixels + area * 2, (int)tile->width, (int)tile->height);
        else if (area && intensity) /* the flare draws no other */
            register_tile(tile);
        tile = next_tile(tile, intensity);
    }
}

void Text_RegisterImages(void *handle, HudImageUse use) {
    const s32 count = ((const OnScreenImageTableView *)*(void **)handle)->count;
    for (s32 i = 0; i < count; ++i) {
        void *grid = NULL;
        u8 intensity = 0;
        OnScreen_GetImageEntry((OnScreenImageTableView **)handle, i, &grid, &intensity);
        if (!grid)
            continue;
        if (use == HUD_IMAGE_PICTURE)
            (void)register_picture(grid, intensity != 0);
        else
            register_tiles(grid, intensity != 0, use);
    }
}

/**
 * Draws a grid as one picture. A texture per tile would clamp the linear filter at every tile edge and show the cuts on
 * a scaled picture.
 */
static void draw_picture(const TextureTileGrid *grid, bool intensity, const GridDraw *draw) {
    size_t width = 0, height = 0;
    assemble(grid, intensity, NULL, &width, &height);
    const float w = (float)width * draw->sx * Hud_TextAspectScale();
    const float h = (float)height * draw->sy;
    /* A picture with no texels, no size at its place or a clear tint draws nothing. */
    const bool sized = width != 0 && height != 0;
    const bool placed = draw->x + w > draw->x && draw->y + h > draw->y;
    if (!sized || !placed || !(draw->rgba & 255u))
        return;
    if (draw->play) {
        Hud_PicturePlay(register_picture(grid, intensity), draw->play, draw->x, draw->y, draw->x + w, draw->y + h, draw->rgba);
        return;
    }
    u8 *picture = picture_of(grid, intensity, width, height);
    Hud_Image(picture, (int)width, (int)height, draw->x, draw->y, draw->x + w, draw->y + h, 0.0f, 0.0f, 1.0f, 1.0f,
              draw->rgba);
    free(picture);
}

/** Draws the coverage tiles of a screen flash corner, each cropped to the corner's panel. */
static void draw_flash(const TextureTileGrid *grid, bool intensity, const GridDraw *draw) {
    const HudCorner *corner = draw->corner;
    const TextureTileBlock *tile = (const TextureTileBlock *)(const void *)grid->blocks;
    float y = draw->y;
    int row, col;
    size_t art_width = 0, art_height = 0;
    assemble(grid, intensity, NULL, &art_width, &art_height);
    const float start = hud_flash_left(corner, (float)art_width);
    for (row = 0; row < grid->rows; ++row) {
        float x = start, h = 0;
        for (col = 0; col < grid->columns; ++col) {
            const int width = (int)tile->width, height = (int)tile->height;
            const u8 *coverage = intensity ? tile->pixels : tile->pixels + (size_t)width * (size_t)height * 2;
            Hud_FlashTile(coverage, width, height, x, y, corner->sx, corner->sy, corner->left, corner->top,
                          corner->right, corner->bottom, draw->rgba);
            x += (float)width * draw->sx;
            h = (float)height * draw->sy;
            tile = next_tile(tile, intensity);
        }
        y += h;
    }
}

static void draw_grid(void *handle, s32 index, const GridDraw *draw) {
    void *resource = NULL;
    u8 intensity = 0;
    if (!handle)
        return;
    OnScreen_GetImageEntry((OnScreenImageTableView **)handle, index, &resource, &intensity);
    const TextureTileGrid *grid = resource;
    if (!grid)
        return;
    const bool remembered = draw->language >= 0 && intensity;
    if (remembered && grid->rows && grid->columns) {
        const TextureTileBlock *first = (const TextureTileBlock *)(const void *)grid->blocks;
        R_FontRemember(draw->language, (unsigned)draw->code, first->pixels, (int)first->width, (int)first->height);
    }
    if (draw->corner)
        draw_flash(grid, intensity != 0, draw);
    else
        draw_picture(grid, intensity != 0, draw);
}

void Text_DrawTileGridF(void *handle, s32 index, f32 start, f32 y, f32 sx, f32 sy, s32 scaled,
                        u32 rgba, int language, int code) {
    const f32 scaleX = scaled ? sx : 1.0f;
    const GridDraw draw = {start, y, scaleX, scaled ? sy : 1.0f, rgba, language, code, NULL, NULL};
    draw_grid(handle, index, &draw);
}

/** Gives the texture of one image of a set, R_TEXTURE_NONE for one with no texels. */
static u32 set_texture(void *handle, s32 index) {
    void *grid = NULL;
    u8 intensity = 0;
    OnScreen_GetImageEntry((OnScreenImageTableView **)handle, index, &grid, &intensity);
    return grid ? register_picture(grid, intensity != 0) : R_TEXTURE_NONE;
}

void Text_DrawTileGridPlay(void *handle, s32 index, const R_ImagePlay *play, f32 x, f32 y, f32 sx, f32 sy, u32 rgba) {
    R_ImagePlay textures = *play;
    bool whole = true;
    for (int i = 0; i < 3; ++i) {
        textures.images[i] = set_texture(handle, (s32)play->images[i]);
        whole = whole && textures.images[i] != R_TEXTURE_NONE;
    }
    const GridDraw draw = {x, y, sx, sy, rgba, -1, 0, NULL, whole ? &textures : NULL};
    draw_grid(handle, index, &draw);
}

void OnScreen_DrawFlashGrid(void *handle, s32 index, const HudCorner *corner, u32 tint) {
    const GridDraw draw = {corner->x, corner->y, corner->sx, corner->sy, tint, -1, 0, corner, NULL};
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
