#include <math.h>
#include "COMMON/WORLD.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "ENGINE/SCENE/SCENE_REGISTERACTORINSCENELISTS.H"
#include "ENGINE/SCENE/SCENE_SAMPLEVOLUMELIGHTING.H"
#include "include_asm.h"
#include "COMMON/TRIPLE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLDRECAT1B6A4.H"
#include "TYPES.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/OBJB.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_SAMPLEWORLDLIGHTING.H"
#include "ENGINE/LIGHTING/LIGHTING.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"

extern void Link_DispatchTriggerExit(RecGobjinstSampleBoneTranslation *trigger);








void Scene_DispatchSecondaryTriggersOfKind(void *world, s32 triggerKind) {
    RecGobjinstSampleBoneTranslation *trigger;
    RecGobjinstSampleBoneTranslation *edgeTrigger;
    s32 remainingFaces;
    s32 remainingEdges;

    remainingFaces = ((Shared_World *)(world))->recordCount;
    trigger = ((RecGobjinstSampleBoneTranslation *)(((Shared_World *)(world))->recordArray));
#line 39
    remainingFaces -= 1;
    if (remainingFaces != -1) {
        do {
            if (((Record14 *)(trigger))->kind == triggerKind) {
                Link_DispatchTriggerExit(trigger);
            }
            remainingFaces -= 1;
            trigger += 1;
        } while (remainingFaces != -1);
    }

    remainingEdges = ((Shared_World *)(world))->alternateRecordCount;
    edgeTrigger = ((RecGobjinstSampleBoneTranslation *)(((Shared_World *)(world))->alternateRecordArray));
#line 52
    remainingEdges -= 1;
    if (remainingEdges != -1) {
        do {
            if (((Record14 *)(edgeTrigger))->kind == triggerKind) {
                Link_DispatchTriggerExit(edgeTrigger);
            }
            remainingEdges -= 1;
            edgeTrigger += 1;
        } while (remainingEdges != -1);
    }
}

s32 Scene_QueueTriggerTimer(Shared_World *world, Record14 *trigger) {
    void *rec;
    f32 val;
    s32 flag;

    rec = ((void *)(world->freeLinks.head));
#line 70
    if (rec != 0) {
        List_RemoveIntrusive(&world->freeLinks, rec);
        List_PrependIntrusive(&world->activeLinks, rec);
        ((((CActiveLink *)(rec))->object) = (trigger));
#line 74
    } else {
        rec = ((void *)(world->activeLinks.tail));
#line 76
        Link_DispatchTrigger(((struct Trigger *)(((CActiveLink *)(rec))->object)));
#line 77
        ((((CActiveLink *)(rec))->object) = (trigger));
#line 78
    }
    val = recordValue((s32) trigger->lifetime);
    ((CActiveLink *)(rec))->remaining = val;
    flag = (s32)((u32)trigger->flags & 2u);
    if (flag != 0) {
        ((CActiveLink *)(rec))->remaining = val * g_triggerTimerFrameScale;
    }
    return flag;
}










void Scene_UpdateTriggerTimers(void *world) {
    void *node;
    void *next;
    void *object;
    s32 remove;
    s32 expired;
    f32 zero;
    f32 value;

    node = ((void *)(((Shared_World *)(world))->activeLinks.head));
#line 107
    remove = 0;
    if (node != 0) {
        zero = 0.0f;
        do {
            object = ((void *)(((CActiveLink *)(node))->object));
#line 112
            next = ((void *)(((CActiveLink *)(node))->next));
#line 113
            expired = remove;
            if ((u32)((Record14 *)(object))->flags & 2u) {
                value = ((CActiveLink *)(node))->remaining - g_frameElapsedTime;
                ((CActiveLink *)(node))->remaining = value;
                if (value <= zero) {
                    expired = 1;
                    remove = 1;
                }
            }
            if (expired != 0) {
                Link_DispatchTrigger(object);
            }
            if (remove != 0) {
                List_RemoveIntrusive(&((Shared_World *)(world))->activeLinks, node);
                List_PrependIntrusive(&((Shared_World *)(world))->freeLinks, node);
            }
            node = next;
            remove = 0;
        } while (node != 0);
    }
}

/* Half the edge of the box that asks for the lamps of a place. The query takes what overlaps, so a place on the edge of a cell
   needs a size. A lamp that reaches the box and not the place gives no light. */
static constexpr f32 PLACE_REACH = 1.0f;

static inline s32 worldHasLightVolumes(Shared_World *world) {
    s32 i;
    for (i = 0; i < world->sectorCount; i++) {
        if (((LightVolumeList *)GetPackSection(((void *)(((WorldSectorModel *)(world->sectors[i].resource))->pack)), 2))->count != 0) {
#line 153
            return 1;
        }
    }
    return 0;
}

/* Lights a place, as of a fighter and the weapon in its hand, by every lamp that lights the walls and props there. Cells overlap, and
   each lists the lamps of its own walls alone, so one cell never answers for a place. A place the lamps leave at the floor, a
   world without lamps and one with them off (g_vertexLightingMode) take the light of the level. */
void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out) {
    void *volumes[LIGHT_HIT_LIMIT];
    s32 count;
    if (!worldHasLightVolumes(world) || g_vertexLightingMode == 0) {
        *out = g_playerModelLighting[0];
    } else {
        Bounds place = {.minX = position->x - PLACE_REACH, .minY = position->y - PLACE_REACH, .minZ = position->z - PLACE_REACH,
                        .maxX = position->x + PLACE_REACH, .maxY = position->y + PLACE_REACH, .maxZ = position->z + PLACE_REACH};
        Lighting_QueryWorldLightVolumes(&place, volumes, &count);
        Scene_SamplePlaceLighting((SceneLightVolume **)volumes, count, position, &g_playerModelLighting[0], out);
    }
}

/* Searches the counted pointer list at offset 0x1B664 of a world record for the first entry whose definition id at 0x18->0xC equals the given id, returning it or null. Adapted from Scene_FindSwitchByDefinitionId with the list offset changed to 0x1B664. */







LevelActor *Scene_FindTypeFourteenActorByDefinitionId(Shared_World *world, s32 id) {
    s32 i;
    LevelActor *found = 0;

    for (i = 0; i < world->count; i++) {
        if (((MenuActorInputView *)(((LevelActor *)(world->objects[i]))->definition))->input == id) {
#line 183
            found = ((LevelActor *)(world->objects[i]));
#line 184
            break;
        }
    }
    return found;
}

/* Returns the object in the world's object list nearest to the current player actor, comparing whole-unit distances and starting from a bound of 9999999. */







extern SharedPlayer *Playerai_GetFirstPlayer(void *list);

SharedPlayer *Scene_FindNearestObjectToFirstPlayer(Shared_World *world) {
    CVector3 delta;
    SharedPlayer *player;
    SharedPlayer *object;
    SharedPlayer *nearest;
    s32 best;
    s32 distance;
    s32 i;

    player = Playerai_GetFirstPlayer(&g_gameSession.menu[0]);
    best = 9999999;
    nearest = 0;
    if (player == 0) {
        return 0;
    }
    for (i = 0; i < world->count; i++) {
        object = ((SharedPlayer *)(world->objects[i]));
#line 220
        Graphu64_SubtractVectors(&delta, &object->actor.position0, &player->actor.position0);
        const f32 length = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        /* A position that is not finite, or past the starting bound, is never the nearest. */
        if (!(length < 10000000.0f)) {
            continue;
        }
        distance = (s32)length;
        if (distance <= best) {
            nearest = object;
            best = distance;
        }
    }
    return nearest;
}

/* Registers an object with a world after preparing it with Gobjinst_RotatePoseMatrixBuffers: adds it to the lists of objects accepted by InstHdr_CanActorReceiveInteraction and InstHdr_HasEnabledMotionHooks, to the list of all objects, to the type 1 list (storing its slot in the object), to the list of objects flagged 2, to the type 5 list, and to the lists of model 0x64F and model 0x64D objects, each while that list has room. */







extern void Gobjinst_RotatePoseMatrixBuffers(LevelActor *object);
extern s32 InstHdr_CanActorReceiveInteraction(LevelActor *object);
extern s32 InstHdr_HasEnabledMotionHooks(LevelActor *object);

/* Lists an actor among those that can be interacted with, moved against and drawn. */
static void list_by_use(Shared_World *world, LevelActor *object) {
    if (InstHdr_CanActorReceiveInteraction(object) != 0 && world->interactiveCount != 512) {
        world->interactive[world->interactiveCount++] = object;
    }
    if (InstHdr_HasEnabledMotionHooks(object) != 0 && world->moverCount != 128) {
        world->movers[world->moverCount++] = object;
    }
    if (world->registeredCount < WORLD_REGISTERED_MAX) {
        world->registered[world->registeredCount++] = object;
    }
}

/* Lists an actor among those its definition, flags and model mark out. */
static void list_by_definition(Shared_World *world, LevelActor *object) {
    const struct MemoryUsageStats *definition = (const struct MemoryUsageStats *)(object->definition);

    if (world->kind1Count < 64 && definition->value == 1) {
        world->kind1[world->kind1Count] = object;
        object->behavior.kind1Slot = (s8)world->kind1Count++;
    }
    if (world->flaggedCount < 32 && ((u32)object->flags & 2u)) {
        world->flagged[world->flaggedCount++] = object;
    }
    if (world->kind5Count < 16 && definition->value == 5) {
        world->kind5[world->kind5Count++] = object;
    }
    if (world->model64FCount < 32 && object->type == 1615) {
        world->model64F[world->model64FCount++] = object;
    }
    if (object->type == 1613 && world->model64DCount < 4) {
        world->model64D[world->model64DCount++] = object;
    }
}

void Scene_RegisterActorInSceneLists(Shared_World *world, LevelActor *object) {
    Gobjinst_RotatePoseMatrixBuffers(object);
    list_by_use(world, object);
    list_by_definition(world, object);
}

/* Returns the nearest other object matching the optional team, kind and active filters, by squared distance. */
LevelActor *Scene_FindNearestMatchingActor(Shared_World *world, LevelActor *self, s32 team, s32 kind, s32 activeOnly) {
    s32 i;
    LevelActor *obj;
    LevelActor *best;
    f32 min;
    f32 dx, dy, dz, distSq;

    s32 count;

    i = 0;
    min = 3.4028235e38f;
    count = world->actorCount;
    best = 0;
    for (; i < count; i++) {
        obj = &((LevelActor *)(world->actors))[i];
#line 319
        if (obj == self) {
            continue;
        }
        if (team != -1 && obj->type != team) {
            continue;
        }
        if (kind != -1 && *((s32 *)(obj->definition)) != kind) {
#line 326
            continue;
        }
        if (activeOnly && obj->behavior.health == 0) {
            continue;
        }
        dx = self->position0.x - obj->position0.x;
        dy = self->position0.y - obj->position0.y;
        dz = self->position0.z - obj->position0.z;
        distSq = dx * dx + dy * dy + dz * dz;
        if (distSq < min) {
            min = distSq;
            best = obj;
        }
    }
    return best;
}

/* Returns the entry in an object's pointer list at 0x1024, counted at 0x10A4, whose position lies nearest a given position, or null when none lies closer than g_transitionAlphaScaleTable. Adapted from Playerai_FindNearestPlayer with the linked list walk replaced by a do-while loop, guarded by the zero index against the count, over a counted array of entry pointers read before the guard, the position read from a record at offset 8, and the differences taken from the position. */





LevelActor *Scene_FindNearestListedEntry(Shared_World *owner, LevelActor *pos) {
    s32 i;
    LevelActor *best;
    f32 min;
    f32 dx, dy, dz, distSq;
    LevelActor *e;
    s32 n;

    i = 0;
    best = 0;
    min = (3.4028234663852886e+38f);
    n = owner->model64FCount;
    {
        void **gentries = owner->model64F;
        if (i < n) {
            void **gp = gentries;
            do {
                e = ((LevelActor *)(*gp));
                dx = pos->position0.x - e->position0.x;
                dx = dx * dx;
                dy = pos->position0.y - e->position0.y;
                dy = dy * dy;
                dz = pos->position0.z - e->position0.z;
                dz = dz * dz;
                distSq = (dx + dy) + dz;
                if (distSq < min) {
                    min = distSq;
                    best = e;
                }
                i++;
                gp++;
            } while (i < n);
        }
    }
#line 383
    return best;
}

/* Finds the first of the object's listed actors (count at 0xE50, pointers from 0xC50) linked to an id
   at 0x1D8, clears that actor's link and relinks every other actor with that id to it; returns the
   actor, or 0. */




LevelActor *Scene_ResolveActorLinkGroup(Shared_World *obj, int id) {
    int i;
    LevelActor *found;
    int count;

    i = 0;
    found = 0;
    count = obj->registeredCount;
    {
        void **glist = obj->registered;
        for (; i < count; i++) {
            LevelActor *a = ((LevelActor *)(glist[i]));
            if ((intptr_t)a->behavior.animation == id) {
                found = a;
                found->behavior.animation = 0;
                break;
            }
        }
        for (i = 0; i < count; i++) {
            LevelActor *a = ((LevelActor *)(glist[i]));
            if ((intptr_t)a->behavior.animation == id) {
                a->behavior.animation = found;
            }
        }
    }
#line 416
    return found;
}

void Scene_ClearActorLinksById(void *scene, s32 linkId) {
    s32 count;
    s32 i;
    void *entry;

    i = 0;
    count = ((Shared_World *)((scene)))->registeredCount;
    {
        void **garr = &((Shared_World *)((scene)))->registered[0];
        if (count > 0) {
            do {
                entry = ((void *)(*garr));
                if ((intptr_t)((LevelActor *)((entry)))->behavior.animation == linkId) {
                    ((LevelActor *)((entry)))->behavior.animation = 0;
                }
                i += 1;
                garr += 1;
            } while (i < count);
        }
    }
#line 437
}

extern void Barrel_RunDamageHook(LevelActor *actor, s32 *behavior, CDamageInfo *event);
void Scene_ApplyDamageToTypeOneActors(Shared_World *world, s32 damage, s32 flags) {
    CDamageInfo event;
    s32 count;
    s32 i;

    Barrel_FillDamagePacket(&event, 0, damage, 102.399994f, flags, 0);
    count = world->kind1Count;
    {
        void **gactors = world->kind1;
        for (i = 0; i < count; i++) {
            LevelActor *a = ((LevelActor *)(gactors[i]));
            Barrel_RunDamageHook(a, (s32 *)&a->behavior.flags, &event);
        }
    }
#line 453
}
