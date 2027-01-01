/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module What a match can show, walked once while its level loads. SCENE/MATCH_TEXTURES.H tells why. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SCENE/MATCH_TEXTURES.H"

#include "COMMON/AIPROFILE.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "PORT/PICKUP_LOOK.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_GRID_AND_GEOMETRY_OPERATIONS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/QUICKMATCH.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "level/level_draw.h"
#include "motech/status.h"
#include "particle/MINE_LAMP.H"
#include "renderer/r_draw.h"
#include "sys/sys_public.h"

enum {
    OBJECT_HEADER_BYTES = 24, /* what an object keeps before its sections */
    OBJECT_MODELS = 1,        /* the section with the variants of its model */
    EFFECT_RECORDS = 2,       /* the section of the effect pack with its records */
    CELL_PROPS = 0,
    CELL_OBJECTS = 1,
    LOW_WEAPON_MODELS = 23, /* the low detail model of a weapon stands this far behind the high one */
    SCOPE_MARKER = 3204,    /* and the next */
    PORTRAIT_MODEL = 75,    /* the id every bust of character select has, one object for each fighter */
    HEAD_MODELS = 3750,     /* the heads over the chains of the arena page */
    HEADS = 4,
    ONE_VIEW = 1,
    SPLIT_VIEWS = 2, /* the weapon detail of two views is the one of every split screen */
    CHARACTER_MODELS = sizeof g_characterModelIds / sizeof g_characterModelIds[0]
};

/** What the common part takes at most: its models, their images in the registry and the same images on the GPU. */
#define COMMON_BYTES ((uint64_t)64 * 1024 * 1024)

/** The fonts of the text styles a match writes in. */
static const s32 matchFonts[] = {0, 1};

/** Image sets of a match by their resource ids, both ends included. */
typedef struct ImageRange {
    s32 first, last;
    HudImageUse use;
} ImageRange;

static const ImageRange matchImages[] = {
    {4, 4, HUD_IMAGE_PICTURE},       /* the digits of the counters */
    {300, 300, HUD_IMAGE_PICTURE},   /* the health sign */
    {500, 519, HUD_IMAGE_PICTURE},   /* the signs of the modes and the message bars */
    {520, 520, HUD_IMAGE_FLASH},     /* the flash of a hit */
    {521, 599, HUD_IMAGE_PICTURE},   /* the gauges */
    {600, 601, HUD_IMAGE_TILES},     /* the lens flare */
    {700, 799, HUD_IMAGE_PICTURE},   /* the aim signs and the markers of the players */
    {3000, 3199, HUD_IMAGE_PICTURE}, /* the signs of the weapons, the ammunition and the teams */
};

extern s32 GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);
extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);
extern void Cache_UnlockResource(void *cache, void *resource);
extern s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 modelId);
extern s32 Scene_FindIndexedModelObject(const Shared_World *world, s32 resourceKey);
extern void Scene_LocateTextureResource(void *world, s32 sectionIndex, s32 *resourceAddressOutput, s32 *sectionSizeOut);
extern void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra);
extern void Scene_BuildPlacedInstances(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void **Textload_RequestTextureVariationSync(s32 *resource, s32 variation, s32 palette);

/**
 * Tells how a match draws an image set of the world.
 * @param id Resource id of the set, as Scene_StartWorldEffect takes it.
 * @return Its use, HUD_IMAGE_NONE for a font and for a set of the menus.
 */
HudImageUse Scene_MatchImageUse(s32 id) {
    for (size_t i = 0; i < sizeof matchImages / sizeof matchImages[0]; ++i) {
        if (id >= matchImages[i].first && id <= matchImages[i].last) {
            return matchImages[i].use;
        }
    }
    return HUD_IMAGE_NONE;
}

/**
 * Loads the model of an object in all its variants, which registers their images. A fighter holds
 * each weapon as a variant of its own model.
 * @param world The world.
 * @param object The object by its place in the directory. One outside of it registers nothing.
 */
static void register_object(Shared_World *world, s32 object) {
    s32 *directory = world->indexedDirectory;
    s32 *variants;
    if (object < 0 || object >= *directory) {
        return;
    }
    const s32 key = GetDirectoryEntry(directory, world->indexedBank, object);
    void **header = (void **)Cache_RequestResource(0, (u32)key, (u32)key, OBJECT_HEADER_BYTES, 0, 0, 0, s_simpObjectIndexText, 1);
    if (header == NULL) {
        return;
    }
    const s32 models = GetDirectoryEntry(*header, key, OBJECT_MODELS);
    Cache_UnlockResource(0, (void *)header);
    void **found = Cache_RequestWordCountedResource(0, (void **)&variants, models, s_simpModelsIndexText, 1);
    if (found == NULL) {
        return;
    }
    for (s32 variant = 0; variant < *variants; ++variant) {
        s32 bytes;
        const uint32_t model = (uint32_t)LocatePackSection(variants, models, variant, &bytes);
        Geometry_ModelKeyRegisterVariant(model, (uint32_t)object, (uint32_t)variant);
        Geometry_ModelLoad(model);
    }
    Cache_UnlockResource(0, (void *)found);
}

/**
 * Loads the model of an id. The table of a level names some ids that the cartridge has no model
 * for.
 * @param world The world.
 * @param id The model id.
 */
static void register_model(Shared_World *world, s32 id) {
    register_object(world, Scene_FindModelIdIndex(world, id));
}

/**
 * Registers one cell of the level: its props and the things that stand in it.
 * @param world The world.
 * @param cell The loaded cell.
 */
static void register_cell(Shared_World *world, void *cell) {
    const struct {
        s32 kind, count;
        PlacedProp items[];
    } *props = GetPackSection(cell, CELL_PROPS);
    const struct {
        s32 kind, count;
        StaticObject items[];
    } *objects = GetPackSection(cell, CELL_OBJECTS);
    for (s32 i = 0; i < props->count; ++i) {
        register_object(world, props->items[i].id);
    }
    for (s32 i = 0; i < objects->count; ++i) {
        register_object(world, objects->items[i].id);
    }
}

/**
 * Registers the actors of the level, the geometry of a pack arena and every cell of its grid.
 * @param world The world, its level loaded.
 */
static void register_level(Shared_World *world) {
    const LevelActor *actors = world->actors;
    for (s32 i = 0; i < world->actorCount; ++i) {
        register_object(world, (u16)actors[i].modelIndex);
    }
    const Level *arena = Level_InPlay();
    if (arena != NULL && LevelDraw_Register(arena) != MOTECH_OK) {
        G_Fatal("the renderer refused a model of %s", Level_ArenaOf(arena)->name);
    }
    if (world->gridBoundsAndSections == NULL) {
        return;
    }
    const s32 columns = ((DraftStreamTable *)GetPackSection(world->gridBoundsAndSections, 0))->count;
    const s32 rows = ((DraftStreamTable *)GetPackSection(world->gridBoundsAndSections, 2))->count;
    const DraftStreamCell *cells = (DraftStreamCell *)(void *)((DraftStreamTable *)GetPackSection(world->gridBoundsAndSections, 4))->data;
    for (s32 slot = 0; slot < columns * rows; ++slot) {
        s32 bytes;
        if (cells[slot].occupied) {
            continue;
        }
        const s32 key = LocatePackSection(world->sceneIndexData, world->sceneDirectoryKey, slot, &bytes);
        void **cell = (void **)Cache_RequestResource(0, (u32)key, (u32)key, (u32)bytes, 4, (uintptr_t)world, (void *)Scene_BuildPlacedInstances,
                                                     s_gridSectionText, 1);
        if (cell == NULL) {
            continue;
        }
        if (*(const s32 *)*cell != 0) {
            register_cell(world, *cell);
        }
        Cache_UnlockResource(0, (void *)cell);
    }
}

/**
 * Registers every character a match can cast, and the monkey of Frag Tag.
 * @param world The world.
 */
static void register_fighters(Shared_World *world) {
    for (size_t i = 0; i < CHARACTER_MODELS; ++i) {
        register_model(world, g_characterModelIds[i]);
    }
    register_model(world, g_fragTagModelId);
}

/**
 * Registers the weapons as a number of views draws them.
 * @param world The world.
 * @param views The number of views.
 */
static void register_weapons(Shared_World *world, s32 views) {
    const bool high[2] = {use_hd_weapon_models(views) != 0, use_hd_actor_weapon_models(1, views) != 0};
    for (s32 i = 0; i < WEAPON_COUNT; ++i) {
        const s32 model = g_weaponInfoByType[i]->fields.model;
        if (high[0] || high[1]) {
            register_model(world, model);
        }
        if (!high[0] || !high[1]) {
            register_model(world, model + LOW_WEAPON_MODELS);
        }
    }
    register_model(world, SCOPE_MARKER);
    register_model(world, SCOPE_MARKER + 1);
    register_object(world, MINE_LAMP_GREEN);
    register_object(world, MINE_LAMP_RED);
}

/**
 * Registers what a fighter picks up. Some of it lies in no level and is dropped in play.
 * @param world The world.
 */
static void register_pickups(Shared_World *world) {
    const Pack_PickupSet *game = Pack_PickupsOf("");
    for (size_t i = 0; i < game->count; ++i) {
        register_model(world, (s32)game->defs[i].looks[PACK_PICKUP_BASE].native.model);
    }
    Pickup_LoadTheme();
}

/**
 * Registers every frame of one texture of the world.
 * @param world The world.
 * @param texture The texture number. One outside of the directory registers nothing.
 * @param palette The palette it is drawn in.
 */
static void register_texture(Shared_World *world, s32 texture, s32 palette) {
    s32 resource[2];
    if (texture < 0 || texture >= *(const s32 *)world->textureDirectory) {
        return;
    }
    Scene_LocateTextureResource(world, texture, &resource[0], &resource[1]);
    void **handle = Textload_RequestTextureVariationSync(resource, -1, palette);
    if (handle != NULL) {
        Textload_RegisterFrames((void *)handle);
        Cache_UnlockResource(0, (void *)handle);
    }
}

/**
 * Registers the sprites, ribbons and models of the effects, and the images they share.
 * @param world The world.
 */
static void register_effects(Shared_World *world) {
    const EffectBlock *effects = GetPackSection(world->batchSlotPool.resource, EFFECT_RECORDS);
    for (s32 i = 0; i < effects->count; ++i) {
        const EffectEntry *effect = &effects->entries[i];
        const s32 palettes = (effect->flags & EFFECT_BLOOD_COLORS) != 0U ? TEXTURE_PALETTES : 1;
        for (s32 palette = 0; palette < palettes; ++palette) {
            register_texture(world, effect->textureId, palette);
            if (effect->ribbonId != -1) {
                register_texture(world, Fx_RibbonTexture(effect->ribbonId), palette);
            }
        }
        if (effect->rangeModeFlag != 0) {
            register_object(world, Scene_FindIndexedModelObject(world, effect->rangeModeFlag));
        }
    }
    Fx_RegisterMasks();
    Geometry_RegisterSoftDisc();
}

/**
 * Registers the sky layers of the level and the clouds of a pack arena.
 * @param world The world.
 */
static void register_sky(Shared_World *world) {
    const CROMSkyLayer *layers = world->resources.skyLayerEntries;
    for (s32 i = 0; i < world->resources.skyLayerCount; ++i) {
        if (layers[i].texture != 0) {
            register_texture(world, layers[i].texture, TEXTURE_PALETTE_STORED);
        }
    }
    Sky_RegisterPackClouds();
}

/**
 * Registers the pictures and the glyphs of the HUD.
 * @param world The world.
 */
static void register_hud(Shared_World *world) {
    const SceneModelIdTable *sets = world->resourceKindTable;
    for (s32 i = 0; i < sets->count; ++i) {
        const HudImageUse use = Scene_MatchImageUse(sets->entries[i]);
        void *handle = use != HUD_IMAGE_NONE ? Scene_StartWorldEffect(world, sets->entries[i], 0, 1) : NULL;
        if (handle != NULL) {
            Text_RegisterImages(handle, use);
            Cache_UnlockResource(0, handle);
        }
    }
    for (size_t i = 0; i < sizeof matchFonts / sizeof matchFonts[0]; ++i) {
        OnScreen_RegisterTextGlyphs(matchFonts[i]);
    }
}

/**
 * Registers what every match can show, whatever its level.
 * @param world The world.
 */
static void register_common(Shared_World *world) {
    register_fighters(world);
    register_pickups(world);
    register_effects(world);
    register_hud(world);
}

/**
 * Registers the models that turn on character select and on the arena page, so a cursor that flicks over them makes none.
 * @param world The world.
 */
static void register_previews(Shared_World *world) {
    const SceneModelIdTable *models = world->modelIds;
    for (s32 i = 0; i < models->count; ++i) {
        if (models->entries[i] == PORTRAIT_MODEL) {
            register_object(world, i);
        }
    }
    for (s32 i = 0; i < HEADS; ++i) {
        register_model(world, HEAD_MODELS + i);
    }
}

void Scene_RegisterCommonTextures(Shared_World *world) {
    if (!R_TexturesKept() || !Sys_MemoryHolds(COMMON_BYTES)) {
        return;
    }
    register_previews(world);
    register_common(world);
    register_weapons(world, ONE_VIEW);
    register_weapons(world, SPLIT_VIEWS);
}

/**
 * Registers every texture a match on the loaded level can show. A menu level, which has no fighter,
 * and a host that keeps no texture register nothing.
 * @param world The world, its level loaded.
 */
void Scene_RegisterMatchTextures(Shared_World *world) {
    if (!R_TexturesKept() || g_gameSession.menu->m_ActiveList.head == NULL) {
        return;
    }
    register_level(world);
    register_sky(world);
    if (!Sys_MemoryHolds(COMMON_BYTES)) {
        return;
    }
    register_common(world);
    register_weapons(world, g_gameSession.players->active.count);
}
