#include <math.h>
#include <stdio.h>
#include "PORT/GAME_FAIL.H"
#include "TYPES.H"
#include "client/cl_quick_match.h"
extern s32 GetPackSectionSize(s32 *table, s32 index);
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/SCENERECAT10C0.H"
#include "SCENE/CODE.H"
#include "COMMON/WORLD.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/PLAYERPROFILES.H"
#include "CINEMA/CINEMA.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "qcommon/com_format.h"

/* Collects up to 10 light volumes holding a point from the world sector whose x/z extent holds it, returning their
 * count through total (0 outside every sector). */
void Scene_FindLightVolumes(Shared_World *world, CVector3 *point, SceneLightVolume **volumes, s32 *total) {
    WorldSector *sector;
    s32 i, found, sectorCount, volumeCount;
    f32 x, z;
    LightVolumeList *list;
    SceneLightVolume *volume, *base;
    sector = 0;
    i = 0;
    found = 0;
    x = point->x; z = point->z;
    sectorCount = world->sectorCount;
    for (; i < sectorCount; i++) {
        WorldSectorExtent *extent = ((WorldSectorExtent *)(world->sectors[i].bounds));
#line 34
        if (extent->maxX < x || x < extent->minX ||
            extent->maxZ < z || z < extent->minZ) continue;
        sector = &world->sectors[i];
        break;
    }
    if (sector == 0) {
        *total = 0;
    } else {
        /* The record block of section 2 is the stride, the count and count * stride bytes. A block that does not fit
         * its section stops the game. */
        void *pack = (void *)((WorldSectorModel *)(sector->resource))->pack;
        const unsigned int *block = GetPackSection(pack, 2);
        const unsigned int blockStride = block[0];
        const unsigned int blockCount = block[1];
        (void)list;
        if ((unsigned long long)blockCount * blockStride + 8u > (unsigned long long)GetPackSectionSize(pack, 2)) {
            G_Fatal("the light volume block of a sector holds %u records of %u bytes past its section", blockCount,
                    blockStride);
        }
        if (blockCount != 0 && blockStride < sizeof(SceneLightVolume)) {
            G_Fatal("the light volume block of a sector holds records of %u bytes, too short for a volume", blockStride);
        }
        volumeCount = (s32)blockCount;
        base = (void *)(block + 2);
#line 45
        for (i = 0; i < volumeCount; i++) {
            Box *bounds;
            volume = (SceneLightVolume *)((char *)base + (size_t)i * blockStride);
#line 48
            bounds = &volume->bounds;
            if (bounds->max.x > point->x && bounds->max.y > point->y && bounds->max.z > point->z &&
                bounds->min.x <= point->x && bounds->min.y <= point->y && bounds->min.z <= point->z) {
                volumes[found++] = volume;
                if (found == 10) break;
            }
        }
        *total = found;
    }
}

#include "stddef.h"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SHARED_GAMESLOT.H"
extern s32 Lighting_EvaluateLocalVolume(SceneLightVolume *, CVector3, CVector3 *, f32 *);
extern void Graphu64_ProjectPoint(void *, CVector3 *, CVector3 *);
extern f32 Link_GetLightAnimationOffset(void *);
static inline f32 sampleDot(CVector3 *a, f32 *b, s32 index) { f32 *d=b+index+128; return a->x*d[0] + a->y*d[1] + a->z*d[2]; }
/* One axis of a unit direction as a signed byte. A volume with a value that is not finite gives that axis no light. */
static inline s8 directionByte(f32 axis) {
    return isfinite(axis) ? (s8)(s32)(axis * 127.0f) : (s8)0;
}
void Scene_SampleVolumeLighting(SceneLightVolume **volumes, s32 count, CVector3 *position, Shared_ParticleLighting *lighting) {
    Shared_Game *settings;
    /* The first 128 floats are weights; the remaining 384 hold XYZ directions. */
    f32 samples[512];
    f32 *weights;
    f32 *directions;
    f32 *sampleDirection;
    CVector3 transformed;
    CVector3 combinedDirection;
    CVector3 color;
    CVector3 ambient;
    CVector3 backLight;
    CVector3 diffuse;
    CVector3 contribution;
    CVector3 localDirection;
    CVector3 translatedDirection;
    CVector3 animationColor;
    CVector3 animatedContribution;
    SceneLightVolume *animatedVolume;
    f32 zero;
    f32 one;
    f32 scale;
    f32 brightness;
    f32 level;
    f32 pulse;
    f32 amount;
    f32 backScale;
    f32 ambientRed;
    f32 ambientGreenLevel;
    f32 ambientBlueLevel;
    f32 diffuseRedLevel;
    f32 diffuseGreenLevel;
    f32 ambientGreen;
    f32 ambientBlue;
    f32 diffuseRed;
    f32 diffuseGreen;
    f32 diffuseBlue;
    s32 sampleIndex;
    SceneLightVolume *volume;

    settings = &g_gameSettings;
    brightness = (f32)(u32)settings->lightingGamma * 0.003921568859368563f;
    animatedVolume = NULL;
    if ((u32)settings->flags & 0x4000u) {
        lighting->ambientCopy[0] = 0;
        lighting->ambient[0] = 0;
        lighting->ambientCopy[1] = 0;
        lighting->ambient[1] = 0;
        lighting->ambientCopy[2] = 0;
        lighting->ambient[2] = 0;
        lighting->diffuseCopy[0] = 0;
        lighting->diffuse[0] = 0;
        lighting->diffuseCopy[1] = 0;
        lighting->diffuse[1] = 0;
        lighting->diffuseCopy[2] = 0;
        lighting->diffuse[2] = 0;
        lighting->direction[0] = 0x7F;
        lighting->direction[1] = 0;
        lighting->direction[2] = 0;
        return;
    }
    sampleIndex = 0;
    combinedDirection.x = combinedDirection.y = combinedDirection.z = 0.0f;
    ambient.x = ambient.y = ambient.z = 0.0f;
    backLight.x = backLight.y = backLight.z = 0.0f;
    diffuse.x = diffuse.y = diffuse.z = 0.0f;
    if (sampleIndex < count) {


        weights = samples;
        directions = samples + 128;
        do {
            sampleDirection = directions + (ptrdiff_t)sampleIndex * 3;
            volume = volumes[sampleIndex];
            Graphu64_TransformPoint(volume->inverse, position, &transformed);
            if (Lighting_EvaluateLocalVolume(volume, transformed, &localDirection, &weights[sampleIndex]) != 0) {
                Graphu64_AddVec3(&translatedDirection, &localDirection, &transformed);
                Graphu64_ProjectPoint(volume->transform, &translatedDirection, &localDirection);
                Graphu64_SubtractVectors(sampleDirection, position, &localDirection);
                Graphu64_NormalizeVec3(sampleDirection);
                color = volume->direction;
                if (volume->animatedLight != 0) {
                    level = Link_GetLightAnimationOffset(volume);
                    animationColor.x = level;
                    animationColor.y = level;
                    animationColor.z = level;
                    Graphu64_ScaleVector(&contribution, &animationColor, weights[sampleIndex] * volume->value);
                    animatedVolume = volume;
                    if (volume->flagB8 != 0) {
                        Graphu64_ScaleVector(&contribution, &contribution, -1.0f);
                    }
                    Graphu64_AddVec3(&ambient, &ambient, &contribution);
                }
                amount = volume->value * 0.5f;
                scale = 1.0f - amount;
                Graphu64_ScaleVector(&contribution, &color, weights[sampleIndex] * amount);
                if (volume->flagB8 != 0) {
                    Graphu64_ScaleVector(&contribution, &contribution, -1.0f);
                }
                Graphu64_AddVec3(&ambient, &ambient, &contribution);
                weights[sampleIndex] *= scale;
                amount = color.x; if (amount < 0.0f) amount = -amount;
                if (color.y < 0.0f) amount = amount - color.y; else amount = amount + color.y;
                if (color.z < 0.0f) scale = amount - color.z; else scale = amount + color.z;
                Graphu64_ScaleVector(&contribution, sampleDirection, weights[sampleIndex]);
                Graphu64_ScaleVector(&contribution, &contribution, scale);
                Graphu64_AddVec3(&combinedDirection, &combinedDirection, &contribution);
                if (volume->flagB8 != 0) {
                    weights[sampleIndex] = -weights[sampleIndex];
                }
            } else {
                sampleDirection[0] = 0.0f;
                sampleDirection[1] = 0.0f;
                sampleDirection[2] = 0.0f;
                weights[sampleIndex] = 0.0f;
            }


            sampleIndex += 1;

        } while (sampleIndex < count);
    }
    Graphu64_NormalizeVec3(&combinedDirection);
    sampleIndex = 0;
    if (sampleIndex < count) {
        one = 1.0f;
        zero = 0.0f;
        do {
            volume = volumes[sampleIndex];
            scale = sampleDot(&combinedDirection, samples, sampleIndex * 3);
            backScale = one - scale; if (scale < zero) backScale = one;
            backScale *= 0.5f;
            color = volume->direction;
            scale = one - backScale;
            if (volume == animatedVolume) {
                pulse = Link_GetLightAnimationOffset(volume);
                animationColor.x = pulse;
                animationColor.y = pulse;
                animationColor.z = pulse;
                Graphu64_ScaleVector(&animatedContribution, &animationColor, scale * samples[sampleIndex]);
                Graphu64_AddVec3(&diffuse, &diffuse, &animatedContribution);
                Graphu64_ScaleVector(&animatedContribution, &animationColor, backScale * samples[sampleIndex]);
                Graphu64_AddVec3(&backLight, &backLight, &animatedContribution);
            }
            Graphu64_ScaleVector(&contribution, &color, scale * samples[sampleIndex]);
            Graphu64_AddVec3(&diffuse, &diffuse, &contribution);


            Graphu64_ScaleVector(&contribution, &color, backScale * samples[sampleIndex]);
            Graphu64_AddVec3(&backLight, &backLight, &contribution);
            sampleIndex++;
        } while (sampleIndex < count);
    }
    Graphu64_ScaleVector(&backLight, &backLight, 0.5f);
    Graphu64_AddVec3(&ambient, &ambient, &backLight);
    if (ambient.x < 0.0f) {
        diffuse.x += ambient.x;
    }
    if (ambient.y < 0.0f) {
        diffuse.y += ambient.y;
    }
    if (ambient.z < 0.0f) {
        diffuse.z += ambient.z;
    }
    ambientRed = ambient.x;
    if (!(ambientRed <= 255.0f)) ambientRed = 255.0f;
    if (!(5.0f <= ambientRed)) ambientRed = 5.0f;
    ambient.x = ambientRed * (1.0f - brightness) + brightness * 255.0f;
    ambientGreen = ambient.y;
    if (!(ambientGreen <= 255.0f)) ambientGreen = 255.0f;
    ambientGreenLevel = ambientGreen;
    if (!(5.0f <= ambientGreenLevel)) ambientGreenLevel = 5.0f;
    ambient.y = ambientGreenLevel * (1.0f - brightness) + brightness * 255.0f;
    ambientBlue = ambient.z;
    if (!(ambientBlue <= 255.0f)) ambientBlue = 255.0f;
    ambientBlueLevel = ambientBlue;
    if (!(5.0f <= ambientBlueLevel)) ambientBlueLevel = 5.0f;
    ambient.z = ambientBlueLevel * (1.0f - brightness) + brightness * 255.0f;
    diffuseRed = diffuse.x;
    if (!(diffuseRed <= 255.0f)) diffuseRed = 255.0f;
    diffuseRedLevel = diffuseRed;
    if (!(5.0f <= diffuseRedLevel)) diffuseRedLevel = 5.0f;
    diffuse.x = diffuseRedLevel * (1.0f - brightness) + brightness * 255.0f;
    diffuseGreen = diffuse.y;
    if (!(diffuseGreen <= 255.0f)) diffuseGreen = 255.0f;
    diffuseGreenLevel = diffuseGreen;
    if (!(5.0f <= diffuseGreenLevel)) diffuseGreenLevel = 5.0f;
    diffuse.y = diffuseGreenLevel * (1.0f - brightness) + brightness * 255.0f;
    diffuseBlue = diffuse.z;
    if (!(diffuseBlue <= 255.0f)) diffuseBlue = 255.0f;
    if (!(5.0f <= diffuseBlue)) diffuseBlue = 5.0f;
    diffuse.z = diffuseBlue * (1.0f - brightness) + brightness * 255.0f;
    lighting->ambient[0] = lighting->ambientCopy[0] = (u32)ambient.x;
    lighting->ambient[1] = lighting->ambientCopy[1] = (u32)ambient.y;
    lighting->ambient[2] = lighting->ambientCopy[2] = (u32)ambient.z;
    lighting->diffuse[0] = lighting->diffuseCopy[0] = (u32)diffuse.x;
    lighting->diffuse[1] = lighting->diffuseCopy[1] = (u32)diffuse.y;
    lighting->diffuse[2] = lighting->diffuseCopy[2] = (u32)diffuse.z;
    lighting->direction[0] = directionByte(combinedDirection.x);
    lighting->direction[1] = directionByte(combinedDirection.y);
    lighting->direction[2] = directionByte(combinedDirection.z);
}

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
s32 Action_ShowTriggerMessage(void *, void *, void *);
typedef struct SceneTriggerDefinition {
    ActorDefinitionHeader header;
    char pad18[8];
    f32 enterRadius;
    f32 exitRadius;
    f32 touchRadius;
} SceneTriggerDefinition;
_Static_assert(sizeof(SceneTriggerDefinition) == 44, "pack record");
/* Fires the movement triggers an actor crosses between two positions. Only kinds 0xB and 1 trip triggers. Kind 6
 * triggers are rings (enter when moving inside enterRadius from outside it, exit when moving outside exitRadius
 * from inside it); kinds 10 and 7 fire their enter event inside their radius while the two actors overlap in height,
 * and a kind 10 trigger first asks Action_ShowTriggerMessage_SceneSamplevolumelighting. Distances are measured in the xz plane. */
void Scene_UpdateMovementTriggers(Shared_World *world, LevelActor *actor, CVector3 *before, CVector3 *after) {
    s32 isKindB;
    s32 isKind1;
    f32 bottom;
    f32 top;
    f32 triggerBottom;
    f32 triggerTop;
    f32 beforeDistance;
    f32 afterDistance;
    f32 enterRadius;
    f32 exitRadius;
    f32 radius;
    s32 kind;
    u32 flags;
    s32 enterOnB;
    s32 enterOn1;
    s32 exitOnB;
    s32 exitOn1;
    s32 entering;
    s32 exiting;
    s32 hit;
    s32 enterMode;
    s32 exitMode;
    s32 ring;
    s32 checkHeight;
    s32 i;
    SceneTriggerDefinition *definition;
    LevelActor *trigger;

    if (before->x == after->x && before->y == after->y && before->z == after->z) {
        return;
    }
    kind = ((struct ActorDefinitionFlagsView *)(actor->definition))->kind;
#line 320
    isKindB = kind == 11;
    isKind1 = kind == 1;
    bottom = actor->position0.y + InstHdr_GetActorBaseOffset(actor);
    top = bottom + Gobjinst_GetActorHeight(actor);
    for (i = 0; i < world->flaggedCount; i++) {
        trigger = ((LevelActor *)(world->flagged[i]));
#line 326
        if (trigger == actor) {
            continue;
        }
        ring = 0;
        checkHeight = 0;
        triggerBottom = trigger->position0.y + InstHdr_GetActorBaseOffset(trigger);
        triggerTop = triggerBottom + Gobjinst_GetActorHeight(trigger);
        definition = ((SceneTriggerDefinition *)(trigger->definition));
#line 334
        switch (definition->header.kind) {
        case 6:
            enterMode = 0;
            ring = 1;
            exitMode = 1;
            flags = (u32)definition->header.flags;
            enterRadius = definition->enterRadius;
            exitRadius = definition->exitRadius;
            enterOnB = (flags & 4u) != 0u;
            enterOn1 = (flags & 8u) != 0u;
            exitOnB = (flags & 0x10u) != 0u;
            exitOn1 = (flags & 0x20u) != 0u;
            break;
        case 10:
            enterMode = 1;
            exitMode = 0;
            exitOnB = 0;
            exitOn1 = 0;
            checkHeight = 1;
            flags = (u32)definition->header.flags;
            enterRadius = definition->exitRadius;
            exitRadius = 0.0f;
            enterOnB = (flags & 4u) != 0u;
            enterOn1 = (flags & 8u) != 0u;
            break;
        case 7:
            enterMode = 1;
            exitMode = 0;
            exitOnB = 0;
            exitOn1 = 0;
            checkHeight = 1;
            flags = (u32)definition->header.flags;
            enterRadius = definition->touchRadius;
            exitRadius = 0.0f;
            enterOnB = (flags & 8u) != 0u;
            enterOn1 = (flags & 0x10u) != 0u;
            break;
        default:
            enterMode = 0;
            enterRadius = 0.0f;
            enterOnB = 0;
            enterOn1 = 0;
            exitMode = 0;
            exitOnB = 0;
            exitOn1 = 0;
            exitRadius = 0.0f;
            break;
        }
        if (checkHeight && (top < triggerBottom || triggerTop < bottom)) {
            entering = 0;
            exiting = 0;
        } else {
            entering = 0;
            if ((isKindB && enterOnB) || (isKind1 && enterOn1)) {
                entering = 1;
            }
            exiting = 0;
            if ((isKindB && exitOnB) || (isKind1 && exitOn1)) {
                exiting = 1;
            }
        }
        if (entering || exiting) {
            beforeDistance = (before->x - trigger->position0.x) * (before->x - trigger->position0.x) +
                             (before->z - trigger->position0.z) * (before->z - trigger->position0.z);
            afterDistance = (after->x - trigger->position0.x) * (after->x - trigger->position0.x) +
                            (after->z - trigger->position0.z) * (after->z - trigger->position0.z);
            if (entering) {
                if (ring) {
                    radius = enterRadius * enterRadius;
                    hit = 0;
                    if (radius < beforeDistance && afterDistance <= radius) {
                        hit = 1;
                    }
                } else {
                    hit = 1;
                    if (!(afterDistance <= enterRadius * enterRadius)) {
                        hit = 0;
                    }
                }
                if (hit) {
                    if (((struct ActorDefinitionFlagsView *)(trigger->definition))->kind == 10 && enterMode == 1) {
#line 415
                        hit = Action_ShowTriggerMessage(trigger, &trigger->behavior.flags, actor);
                    }
                    if (hit) {
                        Actor_RequestActorState(trigger, &trigger->behavior.flags, enterMode);
                    }
                }
            }
            if (exiting) {
                if (ring) {
                    radius = exitRadius * exitRadius;
                    hit = 0;
                    if (beforeDistance <= radius && radius < afterDistance) {
                        hit = 1;
                    }
                } else {
                    hit = 1;
                    if (!(exitRadius * exitRadius < afterDistance)) {
                        hit = 0;
                    }
                }
                if (hit) {
                    Actor_RequestActorState(trigger, &trigger->behavior.flags, exitMode);
                }
            }
        }
    }
}

#include "TYPES.H"
#include "COMMON/COLORENTRY.H"
#include "COMMON/WORLD.H"
extern float g_frameElapsedTime;

#include "COMMON/MENU_MATCH_GLOBALS.H"

extern void *g_optionFlagsChangedMessageText;
extern void Track_RequestCameraRefresh(void), Track_RequestTrackByKey(s32);
extern s32 IsModeThirteen(void);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern struct CCameraText_t *Gsky_PostScaledScreenMessage(void *, void *, u8 *, f32);
static inline s32 transitionId(Shared_World *scene) {
    if (scene->selectionFlags != 0) return scene->selectionSpawn.kind;
    return scene->selectionValues[1];
}
void Scene_UpdateSelectionTransition(Shared_World *scene)
{
    ColorEntry *entry = &((ColorEntry *)&g_emacText)[scene->selectionState];
    s32 id;
    Shared_Game *settings;
    switch (scene->frozen) {
    case 0:
        break;
    case 1:
        if (scene->selectionTimer == entry->value) {
            if (scene->selectionValues[1] == 999) { Track_RequestCameraRefresh(); Track_RequestTrackByKey(400); }
            if (scene->selectionState == 0) scene->frozen = 0;
            else scene->frozen = 2;
            if (scene->selectionValues[1] < 0) { scene->selectionValues[1] = (s32)~(u32)scene->selectionValues[1]; scene->selectionFlags = 0; }
            else scene->selectionFlags = Scene_FindPlacedObjectsByKey(scene, -1, scene->selectionValues[1], &scene->selectionSpawn, 1);
            scene->selectionValues[0] = scene->selectionValues[1];
            id = transitionId(scene);
            Scene_LoadLevelResources(scene, id, scene->selectionFlags);
            settings = &g_gameSettings;
            /* The notice compares the word Scene_InitPreview kept at the round start, so a round that changes no option
             * shows none. */
            if (scene->previewStart != settings->unlockedLevels && IsModeThirteen()) {
                Gsky_PostScaledScreenMessage(g_gameSession.players, &g_gameSession.players->rendering, ((u8 *)(g_optionFlagsChangedMessageText)), 4.0f);
                scene->previewStart = settings->unlockedLevels;
            }
        } else {
            scene->selectionTimer += g_frameElapsedTime;
            if (entry->value < scene->selectionTimer) scene->selectionTimer = entry->value;
        }
        break;
    case 2:
        if (scene->selectionTimer == 0.0f) scene->frozen = 0;
        else {
            scene->selectionTimer -= g_frameElapsedTime;
            if (scene->selectionTimer < 0.0f) scene->selectionTimer = 0.0f;
        }
        break;
    default:
        break;
    }
}


#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_TEXT.H"
#include "COMMON/RESULTS_TEXT.H"
extern void Cache_ReleaseResource(void *, void *);
typedef struct LevelChallenge {
    u8 reservedBytes2[4];
    u8 character;     /* 0x4: the opponent's character key */
    u8 reservedWord;
    u16 weapons[8];   /* 0x6: starting weapon item ids (read by the achieve loadout) */
} LevelChallenge;
/* One row of the per level challenge table (challenge pack section): 6 + 16 = 22 bytes. */
_Static_assert(sizeof(LevelChallenge) == 22, "level challenge record");
#include "COMMON/LONE/g_currentStagePreset.H"
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];
extern char g_resultsNameFormat_de[];

extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern void *g_characterPreviewTextReferenceShared1, *g_characterPreviewTextReferenceShared2, *g_characterPreviewTextReferenceShared3, *g_characterPreviewTextReferenceShared4, *g_characterPreviewTextReferenceShared5, *g_resultsRoundsOneFormat, *g_resultsRoundsTwoFormat,
    *g_resultsRoundsThreeFormat, *g_resultsLapsOneFormat, *g_resultsLapsTwoFormat, *g_resultsLapsThreeFormat, *g_resultsLapsFourFormat, *g_resultsLapsFiveFormat, *g_resultsGoalOneFormat,
    *g_resultsGoalTwoFormat, *g_resultsTimeLimitFormat, *g_resultsMinutesSecondsOneFormat, *g_resultsMinutesSecondsTwoFormat, *g_resultsMinutesOneFormat, *g_resultsMinutesTwoFormat, *g_resultsPlayerOrLivesOneFormat,
    *g_pakDialogTextReferenceShared1, *g_resultsGoalLabelFormat, *g_resultsGoalValueFormat, *g_slotSelectionTextReferenceShared4;
extern void Cinema_AddMessage(char *);
#include "SCENE/CACHE_REQUESTRESOURCE.H"

extern int Player_GetLevelProgress(Profile *, s32);
extern void Scene_ReleaseCachedLevelData(Shared_World *);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern s32 Key_FindKeyIndex(s32);
extern void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes);
static inline LevelChallenge *findLevelChallenge(Shared_World *world, s32 level) {
    s32 size;
    void **index;
    s32 file;
    s32 mode;
    s32 direct;

    if (((uintptr_t)(world->resourceHandle))== 0 || world->resourceKey != level) {
#line 576
        Scene_ReleaseCachedLevelData(world);
        if (world->challengeFile != 0) {
            mode = 16;
            direct = 1;
            index = (void **)Cache_RequestResource(0, world->challengeFile, world->challengeFile, world->challengeFileSize, mode,
                                     0, 0, g_sceneResourceRequestSpareDe, direct);
            if (index != 0) {
                file = LocatePackSection(((void *)(((uintptr_t)(*(void **)index)))), world->challengeFile, level, &size);
#line 584
                Cache_ReleaseResource(0, (void *)index);
                world->resourceHandle = Cache_RequestResource(0, file, file, size, mode, 0, CResource_UnpackRequest, g_sceneUnpackRequestSpare, direct);
                if (world->resourceHandle == 0) {
#line 587
                    goto missing;
                }
                world->resourceKey = level;
            }
        }
    }
    if (((uintptr_t)(world->resourceHandle))!= 0) {
#line 594
        return ((LevelChallenge *)(*((void **)(world->resourceHandle))));
#line 595
    }
missing:
    return 0;
}

/* Print the level name, then the goal line and the mode's detail line of the results screen. */
/** Adds the line that counts the lives of the stage. */
static void addLives(void) {
    char line[40] = "";
    if (g_currentStagePreset->lives < 2) {
        (void)snprintf(line, sizeof line, RESULTS_TEXT(g_resultsPlayerOrLivesOneFormat, g_resultsPlayerOrLivesOneFormatLocalized), g_currentStagePreset->lives);
    } else {
        (void)snprintf(line, sizeof line, RESULTS_TEXT(g_pakDialogTextReferenceShared1, g_resultsPlayerOrLivesTwoFormatLocalized), g_currentStagePreset->lives);
    }
    Cinema_AddMessage(line);
}

/**
 * Adds the lines of a room of a Trials run. One with a boss names it and counts falls, any other names its goal.
 * @param goal The goal.
 */
static void addRoom(char *goal) {
    char boss[40] = "";
    if (g_currentStagePreset->lives == 0) {
        Cinema_AddMessage(goal);
        return;
    }
    Com_Text(boss, sizeof boss, "%s", TrialsFlow_Name());
    Cinema_AddMessage(boss);
    addLives();
}

/**
 * Writes the goal line of a stage as its match start shows it.
 * @param levelGoal Its kind (0 rounds, 1 laps, 2 single laps, 3 targets), then the target goal.
 * @param preset Its preset.
 * @param playMode The play mode, 2 for a trial for two.
 * @param goal Receives the line, empty for a kind with no goal.
 * @param size The bytes of the line.
 */
void Scene_GoalLine(const LevelGoal *levelGoal, const struct Preset *preset, s32 playMode, char *goal, size_t size) {
    goal[0] = '\0';
    switch (levelGoal->kind) {
    case 0:
        if (playMode == 2) {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsRoundsThreeFormat, g_resultsRoundsThreeFormatLocalized), preset->rounds);
        } else if (preset->rounds < 2) {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsRoundsOneFormat, g_resultsRoundsOneFormatLocalized), preset->rounds);
        } else {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsRoundsTwoFormat, g_resultsRoundsTwoFormatLocalized), preset->rounds);
        }
        break;
    case 1:
        if (playMode == 2) {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsLapsThreeFormat, g_resultsLapsThreeFormatLocalized), preset->laps);
        } else if (preset->laps < 2) {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsLapsOneFormat, g_resultsLapsOneFormatLocalized), preset->laps);
        } else {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsLapsTwoFormat, g_resultsLapsTwoFormatLocalized), preset->laps);
        }
        break;
    case 2:
        if (preset->laps < 2) {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsLapsFourFormat, g_resultsLapsFourFormatLocalized), preset->laps);
        } else {
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsLapsFiveFormat, g_resultsLapsFiveFormatLocalized), preset->laps);
        }
        break;
    case 3:
        switch (levelGoal->goal) {
        case 4:
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsGoalLabelFormat, g_resultsGoalLabelFormatLocalized), RESULTS_TEXT(g_characterPreviewTextReferenceShared2, g_characterPreviewTextReferenceShared6));
            break;
        case 9:
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsGoalValueFormat, g_resultsGoalValueFormatLocalized), RESULTS_TEXT(g_characterPreviewTextReferenceShared3, g_characterPreviewTextReferenceEu3),
                             RESULTS_TEXT(g_characterPreviewTextReferenceShared1, g_characterPreviewTextReferenceEu1));
            break;
        case 22:
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsGoalLabelFormat, g_resultsGoalLabelFormatLocalized), RESULTS_TEXT(g_characterPreviewTextReferenceShared4, g_characterPreviewTextReferenceShared7));
            break;
        case 35:
            (void)snprintf(goal, size, RESULTS_TEXT(g_resultsGoalLabelFormat, g_resultsGoalLabelFormatLocalized), RESULTS_TEXT(g_characterPreviewTextReferenceShared5, g_characterPreviewTextReferenceShared8));
            break;
        default:
            if (preset->targetCount < 2) {
                (void)snprintf(goal, size, ((char *)(RW_LOCALIZED_TEXT(g_resultsGoalOneFormat, g_resultsGoalOneFormatLocalized, g_resultsGoalOneFormatLocalized, g_languageIndex))),
                                 preset->targetCount);
            } else {
                (void)snprintf(goal, size, ((char *)(RW_LOCALIZED_TEXT(g_resultsGoalTwoFormat, g_resultsGoalTwoFormatLocalized, g_resultsGoalTwoFormatLocalized, g_languageIndex))),
                                 preset->targetCount);
            }
            break;
        }
        break;
    default:
        break;
    }
}

void Scene_ShowResultsGoal(void) {
    char name[40] = "";
    char goal[40] = "";
    u8 mode;
    u8 minutes;
    s32 seconds;
    s32 players;
    LevelChallenge *challenge;
    struct ResultsHeadingCharacter *character;

    Cinema_ClearMessageCount();
    /* The copy fills its whole limit, so the limit leaves the last byte of the buffer as the terminator. */
    Scene_CopyLevelName(&g_world, g_selectedLevelId, name, (s32)sizeof name - 1);
    Cinema_AddMessage(name);
    if (currentGame()->controllerMode == 0) {
        char modeLine[NATIVE_QUICK_INTRO_LINE_CAPACITY];
        char descLine[NATIVE_QUICK_INTRO_LINE_CAPACITY];
        char limitLine[NATIVE_QUICK_INTRO_LINE_CAPACITY];
        if (CL_QuickMatch_FormatIntroOverlay(modeLine, descLine, limitLine, NATIVE_QUICK_INTRO_LINE_CAPACITY)) {
            Cinema_AddMessage(modeLine);
            Cinema_AddMessage(descLine);
            Cinema_AddMessage(limitLine);
        }
        return;
    }
    Scene_GoalLine(&g_currentResultMode, g_currentStagePreset, currentGame()->controllerMode, goal, sizeof goal);
    mode = currentGame()->controllerMode;
    switch (mode) {
    case 1:
        Cinema_AddMessage(goal);
        players = (s32)((u32)Player_GetLevelProgress(g_localPlayerProfiles, g_localPlayerProfiles[0].slot) >> 1u) + 1;
        if (players < 2) {
            (void)snprintf(name, sizeof name, RESULTS_TEXT(g_resultsPlayerOrLivesOneFormat, g_resultsPlayerOrLivesOneFormatLocalized), players);
        } else {
            (void)snprintf(name, sizeof name, RESULTS_TEXT(g_pakDialogTextReferenceShared1, g_resultsPlayerOrLivesTwoFormatLocalized), players);
        }
        Cinema_AddMessage(name);
        break;
    case 3:
        Cinema_AddMessage(goal);
        if (g_currentStagePreset->timeLimit <= 60) {
            (void)snprintf(name, sizeof name, RESULTS_TEXT(g_resultsTimeLimitFormat, g_resultsTimeLimitFormatLocalized), g_currentStagePreset->timeLimit);
        } else {
            minutes = g_currentStagePreset->timeLimit / 60;
            if (minutes < 2) {
                seconds = g_currentStagePreset->timeLimit % 60;
                if (seconds == 0) {
                    (void)snprintf(name, sizeof name, RESULTS_TEXT(g_resultsMinutesOneFormat, g_resultsMinutesOneFormatLocalized), minutes);
                } else {
                    (void)snprintf(name, sizeof name, RESULTS_TEXT(g_resultsMinutesSecondsOneFormat, g_resultsMinutesSecondsOneFormatLocalized), minutes, seconds);
                }
            } else {
                seconds = g_currentStagePreset->timeLimit % 60;
                if (seconds == 0) {
                    (void)snprintf(name, sizeof name, RESULTS_TEXT(g_resultsMinutesTwoFormat, g_resultsMinutesTwoFormatLocalized), minutes);
                } else {
                    (void)snprintf(name, sizeof name, RESULTS_TEXT(g_resultsMinutesSecondsTwoFormat, g_resultsMinutesSecondsTwoFormatLocalized), minutes, seconds);
                }
            }
        }
        Cinema_AddMessage(name);
        break;
    case 4:
        challenge = findLevelChallenge(&g_world, g_selectedLevelId);
        /* A level with no challenge row names no opponent. */
        if (challenge != 0) {
            character = &RESULTS_CHARACTERS[Key_FindKeyIndex(challenge->character)];
            (void)snprintf(name, sizeof name, RESULTS_NAME_FORMAT, ((char *)(((struct ResultsHeadingName *)(character->name))[RESULTS_LANGUAGE].text)));
#line 712
            Cinema_AddMessage(name);
        }
        Cinema_AddMessage(goal);
        addLives();
        break;
    case PLAY_MODE_TRIALS_GRAPH:
        addRoom(goal);
        break;
    case 2:
        Cinema_AddMessage(goal);
        switch (g_currentResultMode.kind) {
        case 1:
        case 2:
            Cinema_AddMessage(RESULTS_TEXT(g_slotSelectionTextReferenceShared4, g_slotSelectionTextReferenceEu7));
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
