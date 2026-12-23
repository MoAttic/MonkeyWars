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

/* Spawns the pickups of a level: between Cinema_ClearPlaybackFlag and Cinema_SetPlaybackFlag it passes every item of both item tables whose kind is 1, 2, 4 or 10 to Scene_DispatchEnabledEntityTrigger. */







extern s32 Scene_GetIndexedModelResource(void *, s32);

void Scene_DispatchSelectedEntityKinds(Level *level) {
    s32 i;
    s32 n;
    ItemOvlSceneDispatchSelectedEntityKinds *item;

    Cinema_ClearPlaybackFlag();
    n = level->counts[0];
    for (i = 0; i < n; i++) {
        item = &((ItemOvlSceneDispatchSelectedEntityKinds *)(level->items[0]))[i];
#line 33
        if (item->kind == 1 || item->kind == 4 || item->kind == 2 || item->kind == 10) {
            Scene_DispatchEnabledEntityTrigger(level, item);
        }
    }
    n = level->counts[1];
    for (i = 0; i < n; i++) {
        item = &((ItemOvlSceneDispatchSelectedEntityKinds *)(level->items[1]))[i];
#line 40
        if (item->kind == 1 || item->kind == 4 || item->kind == 2 || item->kind == 10) {
            Scene_DispatchEnabledEntityTrigger(level, item);
        }
    }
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

void Scene_RelocateParticleEffectData(uintptr_t world, void ***handle) {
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

void Scene_ScaleDefinitionFields(s32 unused0, void ***handle) {
    f32 scale;
    void *obj;
    Ent *ent;
    s32 count;
    s32 i;

    scale = k_sceneDefinitionFieldScale_de;
    if (Ppdecom_UnpackResource(handle, 0) != 0) {
        obj = ((void *)(*((void **)(*(void **)handle))));
        count = *(s32 *) obj;
        for (i = 0; i < count; i++) {
            ent = GetPackSection(obj, i);
            switch (ent->kind) {
            case 1:
                ent->scaledValueA = ent->scaledValueA * scale;
                ent->scaledValueB = ent->scaledValueB * scale;
                ent->scaledValueC = ent->scaledValueC * scale;
                ent->scaledValueD = ent->scaledValueD * scale;
                ent->scaledValueE = ent->scaledValueE * scale;
                ent->scaledValueF = ent->scaledValueF * scale;
                break;
            case 11:
                ent->scaledKind11ValueA = ent->scaledKind11ValueA * scale;
                ent->scaledKind11ValueB = ent->scaledKind11ValueB * scale;
                break;
            case 0:
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
                break;
            }
        }
    }
}

void Scene_ResolveFrameItemReferences(Shared_World *scene, void ***handle) {
    void *obj;
    ParticleEffectRelocationFrame *frame;
    SceneFrameItemBank *bank;
    struct SceneFrameItemReference *items;
    struct SceneFrameItemReference *item;
    ParticleEffectRelocationSlot *slot;
    s32 count;
    s32 inner;
    s32 i;
    s32 j;
    s32 index;

    if (Ppdecom_UnpackResource(handle, 0) != 0) {
        obj = ((void *)(*((void **)(*(void **)handle))));
        count = *(s32 *) obj;
        for (i = 0; i < count; i++) {
            frame = GetPackSection(GetPackSection(obj, i), 1);
            inner = frame->count;
            j = 0;
            if (j < inner) {
                slot = frame->slots;
                do {
                    index = slot->index;
                    if (index != -1) {
                        bank = GetPackSection(((void *)(scene->modelSections)), 2);
#line 166
                        items = bank->items;
                        if ((index < 0) || (index >= bank->count)) {
                            item = 0;
                        } else {
                            item = &items[index];
                        }
                        slot->item = item;
#line 173
                    } else {
                        slot->item = 0;
                    }
                    slot++;
                    j++;
                } while (j < inner);
            }
        }
        ((scene->routeCount) = (obj));
#line 182
    }
}
