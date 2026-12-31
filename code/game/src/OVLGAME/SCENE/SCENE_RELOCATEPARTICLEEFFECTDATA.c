#include "COMMON/WORLD.H"
#include "COMMON/LEVEL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "OVLGAME/SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "RENDER/GETPACKSECTION.H"
#include "ENGINE/SCENE_LOADLEVELRESOURCES.H"
#include "RENDER/PARTICLE_SPAWNINTERPOLATEDTRAIL.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "PORT/GAME_FAIL.H"
#include "assets/particle_sounds.h"
#include "OVLGAME/SCENE/SCENE_RELOCATEPARTICLEEFFECTDATA.H"

/* Spawns the pickups of a level: between Cinema_ClearPlaybackFlag and Cinema_SetPlaybackFlag it passes every item of both item tables whose kind is 1, 2, 4 or 10 to Scene_DispatchEnabledEntityTrigger. */







extern s32 Scene_GetIndexedModelResource(void *, s32);

static bool is_triggered_kind(s32 kind) {
    switch (kind) {
    case 1:
    case 2:
    case 4:
    case 10:
        return true;
    default:
        return false;
    }
}

static void dispatch_triggered(Shared_World *world, LevelItem *items, s32 count) {
    for (s32 i = 0; i < count; i++) {
        if (is_triggered_kind(items[i].kind)) {
            Scene_DispatchEnabledEntityTrigger(world, &items[i]);
        }
    }
}

void Scene_DispatchSelectedEntityKinds(Shared_World *world) {
    Cinema_ClearPlaybackFlag();
    dispatch_triggered(world, (LevelItem *)world->recordArray, world->recordCount);
    dispatch_triggered(world, (LevelItem *)world->alternateRecordArray, world->alternateRecordCount);
    Cinema_SetPlaybackFlag();
}

void Scene_DispatchAndRecycleQueuedTriggers(Shared_World *scene) {
    CActiveLink *entry;
    CActiveLink *next;

    entry = ((CActiveLink *)(scene->activeLinks.head));
#line 52
    while (entry != 0) {
        next = ((CActiveLink *)(entry->next));
#line 54
        Link_DispatchTrigger(((struct Trigger *)(entry->object)));
#line 55
        List_RemoveIntrusive(&scene->activeLinks, entry);
        List_PrependIntrusive(&scene->freeLinks, entry);
        entry = next;
    }
}

void Scene_RelocateParticleEffectData(uintptr_t world, struct ResourceLoadRequest *loadRequest) {
    void ***handle = (void ***)loadRequest;
    void *obj;
    EffectBlock *group;
    EffectEntry *entries;
    s32 count;
    s32 i;
    const char *why;
    /* The size of the pack, read from the stored block before the unpack replaces it. */
    const s32 packSize = ((ResourcePayloadSizeView *)(*(void **)handle))->byteCount;

    if (Ppdecom_UnpackResource(handle, 0) != 0) {
        obj = ((void *)(*((void **)(*(void **)handle))));
        /* The cartridge's weapon impact sounds sit on the wrong templates of seven effects: repaired on the offsets, once per unpack. */
        why = "size";
        if (packSize <= 0 || pack_particle_sounds_repair(obj, (size_t)packSize, NULL, &why) != 0) {
            G_Fatal("the particle effects pack does not have the shape of the sound repair: %s, %d bytes", why, packSize);
        }
        group = GetPackSection(obj, 2);
        count = group->count;
        entries = group->entries;
        for (i = 0; i < count; i++) {
            if (entries[i].rangeModeFlag == -1) {
                entries[i].rangeModeFlag = 0;
            } else {
                entries[i].rangeModeFlag = Scene_GetIndexedModelResource(((void *)(world)), entries[i].rangeModeFlag);
            }
        }
    }
}

/* The bytes of a definition that the scaling reads or writes. */
static size_t definition_fields(const Ent *ent) {
    if (ent->kind == 1) {
        return offsetof(struct Ent, scaledValueF) + sizeof(f32);
    }
    if (ent->kind == 11) {
        return offsetof(struct Ent, scaledKind11ValueB) + sizeof(f32);
    }
    return sizeof(ent->kind);
}

/* Scales the lengths of a definition of kind 1 or 11. */
static void scale_definition(Ent *ent, f32 scale) {
    if (ent->kind == 1) {
        ent->scaledValueA = ent->scaledValueA * scale;
        ent->scaledValueB = ent->scaledValueB * scale;
        ent->scaledValueC = ent->scaledValueC * scale;
        ent->scaledValueD = ent->scaledValueD * scale;
        ent->scaledValueE = ent->scaledValueE * scale;
        ent->scaledValueF = ent->scaledValueF * scale;
    } else if (ent->kind == 11) {
        ent->scaledKind11ValueA = ent->scaledKind11ValueA * scale;
        ent->scaledKind11ValueB = ent->scaledKind11ValueB * scale;
    }
}

void Scene_ScaleDefinitionFields(uintptr_t unusedArgument, struct ResourceLoadRequest *loadRequest) {
    (void)unusedArgument;
    void ***handle = (void ***)loadRequest;
    /* The size of the pack, read from the stored block before the unpack replaces it. */
    const s32 packSize = ((ResourcePayloadSizeView *)(*(void **)handle))->byteCount;

    if (Ppdecom_UnpackResource(handle, 0) == 0) {
        return;
    }
    void *obj = ((void *)(*((void **)(*(void **)handle))));
    /* The count, one offset for each record and the total size come first. */
    if (packSize < 8 || *(s32 *)obj < 0 || *(s32 *)obj > packSize / 4 - 2) {
        G_Fatal("the actor definitions of %d bytes do not hold their table", packSize);
    }
    const s32 count = *(s32 *)obj;
    for (s32 i = 0; i < count; i++) {
        const u32 offset = ((const u32 *)obj)[1 + i];
        if (offset > (u32)packSize - 4U) {
            G_Fatal("actor definition %d starts past the %d bytes of the definitions", i, packSize);
        }
        Ent *ent = GetPackSection(obj, i);
        if (definition_fields(ent) > (size_t)((u32)packSize - offset)) {
            G_Fatal("actor definition %d ends past the %d bytes of the definitions", i, packSize);
        }
        scale_definition(ent, k_sceneDefinitionFieldScale_de);
    }
}

void Scene_ResolveFrameItemReferences(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    Shared_World *scene = (Shared_World *)argument;
    void ***handle = (void ***)loadRequest;
    if (Ppdecom_UnpackResource(handle, 0) != 0) {
        ((scene->routeCount) = (*((void **)(*(void **)handle))));
#line 182
    }
}
