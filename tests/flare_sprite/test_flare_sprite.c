/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A lens flare skips each sprite that cannot be drawn and goes on with the next one. The real Sky_DrawLensFlare and the real
 * sprite drawer run, the resource requests and the HUD tiles are recorded here. */
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LENS_FLARE.H"
#include "COMMON/LONE/SCREEN_IMAGE_RESOURCES_ENABLED.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "ONSCRN/HUD_DRAW.H"
#include "test_check.h"

#include <stddef.h>

extern void Sky_DrawLensFlare(const GameplayCamera *camera, f32 x, f32 y, f32 intensity, s32 special, s32 unused);

enum { SOURCE_SPRITE = 600, FLARE_SPRITE = 601, SPRITES = 7, GRID_OFFSET = 16, TILE_WIDTH = 4, TILE_HEIGHT = 2 };

Shared_World g_world;
s32 g_screenImageResourcesEnabled;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
const FlareRadii k_lensFlareRadii = {{32, 32, 32, 32, 32, 32, 32}};
const FlareAlphas k_lensFlareAlphas = {{100, 100, 100, 100, 100, 100, 100}};
const FlareColors k_lensFlareColors;

/* An image table of one entry, then a grid of one tile, laid out as the game's image resources are. */
static union {
    struct OnScreenImageTableView table;
    u8 bytes[GRID_OFFSET + offsetof(TextureTileGrid, blocks) + sizeof(TextureTileBlock) + TILE_WIDTH * TILE_HEIGHT / 2];
} image;
static void *loaded = &image;
static GameplayCamera view;
static s32 requested[SPRITES], absent;
static f32 tile_x[SPRITES];
static int requests, tiles, locks;

void *Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra)
{
    (void)flags; (void)extra;
    Test_Check(world == &g_world && requests < SPRITES, "each sprite is requested once from the world");
    requested[requests++] = id;
    if (id == absent) return nullptr;
    locks++;
    return (void *)&loaded;
}

void Cache_UnlockResource(void *cache, void *resource)
{
    (void)cache;
    Test_Check(resource == (void *)&loaded, "the sprite that was loaded is unlocked");
    locks--;
}

/* The view is no taller than its art, so a row of the picture is the row of the art. */
float Hud_SceneRow(float y);
float Hud_SceneRow(float y) {
    return y;
}

float Hud_TextAspectScale(void)
{
    return 1.0f;
}

void Hud_Tile(const uint8_t *, const uint8_t *, int width, int height, float x, float, float, float, uint32_t)
{
    Test_Check(width == TILE_WIDTH && height == TILE_HEIGHT && x > 0.0f && tiles < SPRITES,
               "a sprite draws its one tile inside the view");
    tile_x[tiles++] = x;
}

/* Draws a flare left of the middle of the view, where all its sprites fit, while the sprite missing does not load. */
static void draw_flare(s32 special, s32 missing)
{
    requests = tiles = locks = 0;
    absent = missing;
    Sky_DrawLensFlare(&view, 80.0f, 120.0f, 1.0f, special, 0);
    Test_Check(locks == 0, "every sprite that was loaded is unlocked");
}

int main(void)
{
    TextureTileGrid *grid = (TextureTileGrid *)&image.bytes[GRID_OFFSET];
    TextureTileBlock *tile = (TextureTileBlock *)grid->blocks;

    image.table.count = 1;
    image.table.entries[0].offset = GRID_OFFSET;
    image.table.entries[0].tag = 1;
    grid->columns = grid->rows = 1;
    tile->width = TILE_WIDTH;
    tile->height = TILE_HEIGHT;

    draw_flare(0, 0);
    Test_Check(requests == 0 && tiles == 0, "a flare draws nothing while screen images are off");

    g_screenImageResourcesEnabled = 1;
    draw_flare(0, 0);
    Test_Check(requests == SPRITES && requested[0] == FLARE_SPRITE && tiles == SPRITES, "a flare draws all its sprites");

    draw_flare(0, FLARE_SPRITE);
    Test_Check(requests == SPRITES && tiles == 0, "a flare draws nothing when its sprite does not load");

    draw_flare(1, FLARE_SPRITE);
    Test_Check(requests == SPRITES && requested[0] == SOURCE_SPRITE && tiles == 1,
               "the source sprite is drawn when the flare sprite does not load");

    draw_flare(1, SOURCE_SPRITE);
    Test_Check(requests == SPRITES && tiles == SPRITES - 1 && tile_x[0] == 135.0f,
               "the flare sprites are drawn in their places when the source sprite does not load");

    requests = tiles = 0;
    Sky_DrawLensFlare(&view, 80.0f, 120.0f, 0.0f, 0, 0);
    Sky_DrawLensFlare(&view, 80.0f, 120.0f, -0.0f, 1, 0);
    view.monochrome = 1;
    Sky_DrawLensFlare(&view, 80.0f, 120.0f, 1.0f, 1, 0);
    view.monochrome = 0;
    Test_Check(requests == 0 && tiles == 0, "a flare with no light, or in a view with no colour, draws nothing");

    image.table.entries[0].tag = 0;
    draw_flare(0, 0);
    Test_Check(requests == SPRITES && tiles == 0, "a flare draws nothing when its sprite is no intensity grid");
    puts("flare_sprite: ok");
    return 0;
}
