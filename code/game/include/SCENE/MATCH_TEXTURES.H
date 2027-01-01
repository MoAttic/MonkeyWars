/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SCENE_MATCH_TEXTURES_H
#define SCENE_MATCH_TEXTURES_H
/**
 * @module The textures of a match, registered with the renderer while its level loads. A texture the renderer learns of in
 * play is made on the GPU in the middle of a frame, and a slow GPU stalls on each one. So the level load asks for all a match
 * can show: the models of the level, its fighters, weapons and pickups, the effects, and the pictures of the HUD.
 *
 * Each part below sits beside the draw of its things and goes through the same decode, so what is registered is what the
 * draw asks for. The renderer keeps one texture for equal pixels, so a second load of a level makes none again.
 *
 * Most of it is the same for every level: the fighters, weapons, pickups, effects and the HUD. The boot registers that part
 * behind the loading bar, so the load of a match is left with the textures of its level. The load still asks for all of it,
 * since a change of the mounted packs releases the models.
 *
 * That common part holds every fighter and weapon of the game, whoever plays. A board that has no room for it (Sys_MemoryHolds)
 * registers the level alone, and each of the rest when a draw first asks for it.
 */
#include <stdbool.h>
#include <stdint.h>

#include "TYPES.H"

struct Shared_World;

/** How the HUD draws the images of a set, which decides the pixels it asks for. */
typedef enum HudImageUse {
    HUD_IMAGE_NONE,    /* no match draws the set */
    HUD_IMAGE_PICTURE, /* each image whole */
    HUD_IMAGE_TILES,   /* each tile of an image on its own */
    HUD_IMAGE_FLASH    /* the coverage of each tile, in white */
} HudImageUse;

/**
 * Registers every texture that a match can show on any level, in the weapon detail of one view and of a split screen, and the
 * models that turn on character select and on the arena page. A host that keeps no texture registers nothing.
 * @param world The world, its root sections and any level loaded, and the character tables of the HUD built.
 */
void Scene_RegisterCommonTextures(struct Shared_World *world);

/**
 * Registers every texture a match on the loaded level can show. A menu level, which has no fighter, and a host that keeps
 * no texture register nothing.
 * @param world The world, its level loaded.
 */
void Scene_RegisterMatchTextures(struct Shared_World *world);

/**
 * Tells how a match draws an image set of the world.
 * @param id Resource id of the set, as Scene_StartWorldEffect takes it.
 * @return Its use, HUD_IMAGE_NONE for a font and for a set of the menus.
 */
HudImageUse Scene_MatchImageUse(s32 id);

/**
 * Registers every image of an image set.
 * @param handle Cache handle of the set.
 * @param use How the HUD draws it.
 */
void Text_RegisterImages(void *handle, HudImageUse use);

/**
 * Registers the printable glyphs of one game font.
 * @param language The game's text language, which picks its font.
 */
void OnScreen_RegisterTextGlyphs(s32 language);

/**
 * Registers every frame of a texture resource in its first palette, the one the effects and the sky
 * layers draw.
 * @param resource Cache handle of the texture resource.
 */
void Textload_RegisterFrames(void *resource);

/**
 * Gives the registered texture of one frame of a texture resource in its first palette. The frame
 * is named by the content keys the importer files it under, and a frame the pack lacks stops the
 * game.
 * @param resource Cache handle of the texture resource.
 * @param frame Frame index.
 * @return The texture handle.
 */
uint32_t Textload_FrameTexture(void *resource, uint32_t frame);

/**
 * Names the texture a ribbon of the effects shows.
 * @param ribbon Number of the ribbon record.
 * @return The texture number, or -1 for a ribbon of plain colour.
 */
s32 Fx_RibbonTexture(s32 ribbon);

/** Registers the masks of the marks, the smoke and the glow of the effects. */
void Fx_RegisterMasks(void);

/** Registers the soft disc that lies under a body. */
void Geometry_RegisterSoftDisc(void);

/** Registers the clouds of the pack arena in play. An arena without a sky and a cartridge level have none. */
void Sky_RegisterPackClouds(void);

#endif
