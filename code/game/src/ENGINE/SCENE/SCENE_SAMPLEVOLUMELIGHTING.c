#include <stdarg.h>
#include <math.h>
#include <stdio.h>
#include "PORT/GAME_FAIL.H"
#include "TYPES.H"
#include "client/cl_quick_match.h"
#include "ENGINE/SCENE/SCENE_SAMPLEVOLUMELIGHTING.H"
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

/* Writes a line of the results screen. A line that cannot be written stops the game, a cut one stays cut. */
[[gnu::format(printf, 3, 4)]] static void write_line(char *line, size_t size, const char *format, ...) {
    va_list args;
    va_start(args, format);
    const int written = vsnprintf(line, size, format, args);
    va_end(args);
    if (written < 0) {
        G_Fatal("the line \"%s\" cannot be written", format);
    }
}

static bool axis_holds(f32 low, f32 high, f32 value) {
    return high > value && low <= value;
}

/* The sector of the world whose x/z extent holds a point, NULL outside every one. */
static WorldSector *sector_of(Shared_World *world, const CVector3 *point) {
    for (s32 i = 0; i < world->sectorCount; i++) {
        const WorldSectorExtent *extent = ((const WorldSectorExtent *)(world->sectors[i].bounds));
        const bool outsideX = extent->maxX < point->x || point->x < extent->minX;
        const bool outsideZ = extent->maxZ < point->z || point->z < extent->minZ;
        if (!outsideX && !outsideZ) {
            return &world->sectors[i];
        }
    }
    return 0;
}

/* Lists up to 10 volumes of a sector that hold a point. */
static s32 volumes_holding(const WorldSector *sector, const CVector3 *point, SceneLightVolume **volumes) {
    /* The record block of section 2 is the stride, the count and count * stride bytes. A block that does not fit its
     * section stops the game. */
    void *pack = (void *)((WorldSectorModel *)(sector->resource))->pack;
    unsigned int *block = GetPackSection(pack, 2);
    const unsigned int blockStride = block[0];
    const unsigned int blockCount = block[1];
    s32 found = 0;

    if ((unsigned long long)blockCount * blockStride + 8u > (unsigned long long)GetPackSectionSize(pack, 2)) {
        G_Fatal("the light volume block of a sector holds %u records of %u bytes past its section", blockCount,
                blockStride);
    }
    if (blockCount != 0 && blockStride < sizeof(SceneLightVolume)) {
        G_Fatal("the light volume block of a sector holds records of %u bytes, too short for a volume", blockStride);
    }
    char *base = (char *)(block + 2);
    for (s32 i = 0; i < (s32)blockCount && found < 10; i++) {
        SceneLightVolume *volume = (SceneLightVolume *)(void *)(base + (size_t)i * blockStride);
        const Box *bounds = &volume->bounds;
        const bool across = axis_holds(bounds->min.x, bounds->max.x, point->x) && axis_holds(bounds->min.y, bounds->max.y, point->y);
        if (across && axis_holds(bounds->min.z, bounds->max.z, point->z)) {
            volumes[found++] = volume;
        }
    }
    return found;
}

/* Collects up to 10 light volumes holding a point from the world sector whose x/z extent holds it, returning their
 * count through total (0 outside every sector). */
void Scene_FindLightVolumes(Shared_World *world, CVector3 *point, SceneLightVolume **volumes, s32 *total) {
    const WorldSector *sector = sector_of(world, point);
    *total = sector == 0 ? 0 : volumes_holding(sector, point, volumes);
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
/* Sets the lighting of the cheat that blanks it. */
static void black_lighting(Shared_ParticleLighting *lighting) {
    for (s32 i = 0; i < 3; i++) {
        lighting->ambientCopy[i] = 0;
        lighting->ambient[i] = 0;
        lighting->diffuseCopy[i] = 0;
        lighting->diffuse[i] = 0;
    }
    lighting->direction[0] = 0x7F;
    lighting->direction[1] = 0;
    lighting->direction[2] = 0;
}

/* The totals that the volumes add to. */
typedef struct LightSums {
    CVector3 direction;
    CVector3 ambient;
    CVector3 back;
    CVector3 diffuse;
    SceneLightVolume *animated;
} LightSums;

/* The offset of an animated volume in all three channels. */
static CVector3 animation_color(SceneLightVolume *volume) {
    const f32 level = Link_GetLightAnimationOffset(volume);
    return (CVector3){level, level, level};
}

/* Scales a contribution and takes it away for a volume that darkens. */
static void scale_contribution(const SceneLightVolume *volume, CVector3 *contribution, CVector3 *color, f32 amount) {
    Graphu64_ScaleVector(contribution, color, amount);
    if (volume->flagB8 != 0) {
        Graphu64_ScaleVector(contribution, contribution, -1.0f);
    }
}

/* Adds what one volume gives a position to the ambient light and the direction, and keeps its weight and direction. */
static void sample_volume(SceneLightVolume *volume, CVector3 *position, f32 *weight, f32 *direction, LightSums *sums) {
    CVector3 transformed;
    CVector3 localDirection;
    CVector3 translated;
    CVector3 contribution;

    Graphu64_TransformPoint(volume->inverse, position, &transformed);
    if (Lighting_EvaluateLocalVolume(volume, transformed, &localDirection, weight) == 0) {
        direction[0] = 0.0f;
        direction[1] = 0.0f;
        direction[2] = 0.0f;
        *weight = 0.0f;
        return;
    }
    Graphu64_AddVec3(&translated, &localDirection, &transformed);
    Graphu64_ProjectPoint(volume->transform, &translated, &localDirection);
    Graphu64_SubtractVectors((CVector3 *)(void *)direction, position, &localDirection);
    Graphu64_NormalizeVec3(direction);
    CVector3 color = volume->direction;
    if (volume->animatedLight != 0) {
        CVector3 animation = animation_color(volume);
        sums->animated = volume;
        scale_contribution(volume, &contribution, &animation, *weight * volume->value);
        Graphu64_AddVec3(&sums->ambient, &sums->ambient, &contribution);
    }
    const f32 amount = volume->value * 0.5f;
    scale_contribution(volume, &contribution, &color, *weight * amount);
    Graphu64_AddVec3(&sums->ambient, &sums->ambient, &contribution);
    *weight *= 1.0f - amount;
    f32 strength = color.x;
    if (strength < 0.0f) strength = -strength;
    strength = color.y < 0.0f ? strength - color.y : strength + color.y;
    strength = color.z < 0.0f ? strength - color.z : strength + color.z;
    Graphu64_ScaleVector(&contribution, (CVector3 *)(void *)direction, *weight);
    Graphu64_ScaleVector(&contribution, &contribution, strength);
    Graphu64_AddVec3(&sums->direction, &sums->direction, &contribution);
    if (volume->flagB8 != 0) {
        *weight = -*weight;
    }
}

/* Splits the light of one volume between the diffuse and the back light by the way it faces. */
static void split_volume(SceneLightVolume *volume, f32 facing, f32 weight, LightSums *sums) {
    CVector3 contribution;
    CVector3 color = volume->direction;
    f32 backScale = 1.0f - facing;

    if (facing < 0.0f) backScale = 1.0f;
    backScale *= 0.5f;
    const f32 scale = 1.0f - backScale;
    if (volume == sums->animated) {
        CVector3 animation = animation_color(volume);
        Graphu64_ScaleVector(&contribution, &animation, scale * weight);
        Graphu64_AddVec3(&sums->diffuse, &sums->diffuse, &contribution);
        Graphu64_ScaleVector(&contribution, &animation, backScale * weight);
        Graphu64_AddVec3(&sums->back, &sums->back, &contribution);
    }
    Graphu64_ScaleVector(&contribution, &color, scale * weight);
    Graphu64_AddVec3(&sums->diffuse, &sums->diffuse, &contribution);
    Graphu64_ScaleVector(&contribution, &color, backScale * weight);
    Graphu64_AddVec3(&sums->back, &sums->back, &contribution);
}

/* A channel held from 5 to 255 and brought toward white by the brightness. */
static f32 lit_level(f32 value, f32 brightness) {
    if (!(value <= 255.0f)) value = 255.0f;
    if (!(5.0f <= value)) value = 5.0f;
    return value * (1.0f - brightness) + brightness * 255.0f;
}

static void store_lighting(Shared_ParticleLighting *lighting, const LightSums *sums, f32 brightness) {
    const f32 ambient[3] = {sums->ambient.x, sums->ambient.y, sums->ambient.z};
    const f32 diffuse[3] = {sums->diffuse.x, sums->diffuse.y, sums->diffuse.z};

    for (s32 i = 0; i < 3; i++) {
        const f32 ambientLevel = lit_level(ambient[i], brightness);
        lighting->ambient[i] = lighting->ambientCopy[i] = (u8)(u32)ambientLevel;
        const f32 diffuseLevel = lit_level(diffuse[i], brightness);
        lighting->diffuse[i] = lighting->diffuseCopy[i] = (u8)(u32)diffuseLevel;
    }
    lighting->direction[0] = directionByte(sums->direction.x);
    lighting->direction[1] = directionByte(sums->direction.y);
    lighting->direction[2] = directionByte(sums->direction.z);
}

void Scene_SampleVolumeLighting(SceneLightVolume **volumes, s32 count, CVector3 *position, Shared_ParticleLighting *lighting) {
    /* The first 128 floats are weights; the remaining 384 hold XYZ directions. */
    f32 samples[512];
    LightSums sums = {0};
    const f32 brightness = (f32)(u32)g_gameSettings.lightingGamma * 0.003921568859368563f;

    if ((u32)g_gameSettings.flags & 0x4000u) {
        black_lighting(lighting);
        return;
    }
    for (s32 i = 0; i < count; i++) {
        sample_volume(volumes[i], position, &samples[i], samples + 128 + (ptrdiff_t)i * 3, &sums);
    }
    Graphu64_NormalizeVec3(&sums.direction.x);
    for (s32 i = 0; i < count; i++) {
        split_volume(volumes[i], sampleDot(&sums.direction, samples, i * 3), samples[i], &sums);
    }
    Graphu64_ScaleVector(&sums.back, &sums.back, 0.5f);
    Graphu64_AddVec3(&sums.ambient, &sums.ambient, &sums.back);
    if (sums.ambient.x < 0.0f) {
        sums.diffuse.x += sums.ambient.x;
    }
    if (sums.ambient.y < 0.0f) {
        sums.diffuse.y += sums.ambient.y;
    }
    if (sums.ambient.z < 0.0f) {
        sums.diffuse.z += sums.ambient.z;
    }
    store_lighting(lighting, &sums, brightness);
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
/* What a trigger definition asks: the events of each way, the radii and who trips them. */
typedef struct TriggerRule {
    s32 enterMode;
    s32 exitMode;
    bool ring;
    bool checkHeight;
    f32 enterRadius;
    f32 exitRadius;
    bool enterOnB;
    bool enterOn1;
    bool exitOnB;
    bool exitOn1;
} TriggerRule;

static TriggerRule trigger_rule(const SceneTriggerDefinition *definition) {
    const u32 flags = (u32)definition->header.flags;
    TriggerRule rule = {0};

    switch (definition->header.kind) {
    case 6:
        rule.ring = true;
        rule.exitMode = 1;
        rule.enterRadius = definition->enterRadius;
        rule.exitRadius = definition->exitRadius;
        rule.enterOnB = (flags & 4u) != 0u;
        rule.enterOn1 = (flags & 8u) != 0u;
        rule.exitOnB = (flags & 0x10u) != 0u;
        rule.exitOn1 = (flags & 0x20u) != 0u;
        break;
    case 10:
        rule.enterMode = 1;
        rule.checkHeight = true;
        rule.enterRadius = definition->exitRadius;
        rule.enterOnB = (flags & 4u) != 0u;
        rule.enterOn1 = (flags & 8u) != 0u;
        break;
    case 7:
        rule.enterMode = 1;
        rule.checkHeight = true;
        rule.enterRadius = definition->touchRadius;
        rule.enterOnB = (flags & 8u) != 0u;
        rule.enterOn1 = (flags & 0x10u) != 0u;
        break;
    default:
        break;
    }
    return rule;
}

/* The height span of an actor. */
typedef struct HeightSpan {
    f32 bottom;
    f32 top;
} HeightSpan;

static HeightSpan height_span(LevelActor *actor) {
    HeightSpan span;
    span.bottom = actor->position0.y + InstHdr_GetActorBaseOffset(actor);
    span.top = span.bottom + Gobjinst_GetActorHeight(actor);
    return span;
}

static f32 planar_distance(const CVector3 *from, const LevelActor *trigger) {
    return (from->x - trigger->position0.x) * (from->x - trigger->position0.x) +
           (from->z - trigger->position0.z) * (from->z - trigger->position0.z);
}

static void trip_enter(LevelActor *actor, LevelActor *trigger, const TriggerRule *rule, f32 before, f32 after) {
    const f32 radius = rule->enterRadius * rule->enterRadius;
    const bool hit = rule->ring ? radius < before && after <= radius : after <= radius;

    if (!hit) {
        return;
    }
    if (((struct ActorDefinitionFlagsView *)(trigger->definition))->kind == 10 && rule->enterMode == 1 &&
        !Action_ShowTriggerMessage(trigger, &trigger->behavior.flags, actor)) {
        return;
    }
    Actor_RequestActorState(trigger, &trigger->behavior.flags, rule->enterMode);
}

static void trip_exit(LevelActor *trigger, const TriggerRule *rule, f32 before, f32 after) {
    const f32 radius = rule->exitRadius * rule->exitRadius;
    const bool hit = rule->ring ? before <= radius && radius < after : radius < after;

    if (hit) {
        Actor_RequestActorState(trigger, &trigger->behavior.flags, rule->exitMode);
    }
}

/* Tests one flagged actor against the path of the mover. */
static void cross_trigger(LevelActor *actor, LevelActor *trigger, HeightSpan span, const CVector3 *before,
                          const CVector3 *after) {
    const s32 kind = ((struct ActorDefinitionFlagsView *)(actor->definition))->kind;
    const HeightSpan triggerSpan = height_span(trigger);
    const TriggerRule rule = trigger_rule((const SceneTriggerDefinition *)(trigger->definition));
    const bool apart = span.top < triggerSpan.bottom || triggerSpan.top < span.bottom;

    if (rule.checkHeight && apart) {
        return;
    }
    const bool enterByB = kind == 11 && rule.enterOnB;
    const bool enterBy1 = kind == 1 && rule.enterOn1;
    const bool exitByB = kind == 11 && rule.exitOnB;
    const bool exitBy1 = kind == 1 && rule.exitOn1;
    const bool entering = enterByB || enterBy1;
    const bool exiting = exitByB || exitBy1;
    if (!entering && !exiting) {
        return;
    }
    const f32 beforeDistance = planar_distance(before, trigger);
    const f32 afterDistance = planar_distance(after, trigger);
    if (entering) {
        trip_enter(actor, trigger, &rule, beforeDistance, afterDistance);
    }
    if (exiting) {
        trip_exit(trigger, &rule, beforeDistance, afterDistance);
    }
}

/* Fires the movement triggers an actor crosses between two positions. Only kinds 0xB and 1 trip triggers. Kind 6
 * triggers are rings (enter when moving inside enterRadius from outside it, exit when moving outside exitRadius
 * from inside it); kinds 10 and 7 fire their enter event inside their radius while the two actors overlap in height,
 * and a kind 10 trigger first asks Action_ShowTriggerMessage_SceneSamplevolumelighting. Distances are measured in the xz plane. */
void Scene_UpdateMovementTriggers(Shared_World *world, LevelActor *actor, CVector3 *before, CVector3 *after) {
    const bool still = before->x == after->x && before->y == after->y && before->z == after->z;

    if (still) {
        return;
    }
    const HeightSpan span = height_span(actor);
    for (s32 i = 0; i < world->flaggedCount; i++) {
        LevelActor *trigger = ((LevelActor *)(world->flagged[i]));
        if (trigger != actor) {
            cross_trigger(actor, trigger, span, before, after);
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
#include "COMMON/SHARED_OPTIONSSCREEN.H"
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

extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern void *g_characterPreviewTextReferenceShared1, *g_characterPreviewTextReferenceShared2, *g_characterPreviewTextReferenceShared3, *g_characterPreviewTextReferenceShared4, *g_characterPreviewTextReferenceShared5, *g_slotSelectionTextReferenceShared4;
extern void Cinema_AddMessage(const char *);
#include "SCENE/CACHE_REQUESTRESOURCE.H"

extern int Player_GetLevelProgress(Profile *, s32);
extern void Scene_ReleaseCachedLevelData(Shared_World *);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
#include "PORT/FIGHTER_ROSTER.H"
extern void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes);
static inline LevelChallenge *findLevelChallenge(Shared_World *world, s32 level) {
    s32 size;
    void **index;
    u32 file;

    if (((uintptr_t)(world->resourceHandle))== 0 || world->resourceKey != level) {
#line 576
        Scene_ReleaseCachedLevelData(world);
        if (world->challengeFile != 0) {
            file = (u32)world->challengeFile;
            index = (void **)Cache_RequestResource(0, file, file, (u32)world->challengeFileSize, 16, 0, 0, g_sceneResourceRequestSpareDe, 1);
            if (index != 0) {
                file = (u32)LocatePackSection(*index, world->challengeFile, level, &size);
#line 584
                Cache_ReleaseResource(0, (void *)index);
                world->resourceHandle = Cache_RequestResource(0, file, file, (u32)size, 16, 0, (void *)CResource_UnpackRequest, g_sceneUnpackRequestSpare, 1);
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
/** The bytes of one line of the flythrough, with its terminator. */
enum { GOAL_LINE_BYTES = sizeof((Shared_MenuContext *)0)->messages[0] };

/**
 * Adds the line that counts lives.
 * @param lives The lives.
 */
static void addLives(int lives) {
    char line[GOAL_LINE_BYTES] = "";
    if (lives < 2) {
        write_line(line, sizeof line, "with %d life", lives);
    } else {
        write_line(line, sizeof line, "with %d lives", lives);
    }
    Cinema_AddMessage(line);
}

/** Adds the lines of the room in play of a Trials run: what it plays, how it is won, its minutes and its lives. */
static void addRoom(void) {
    char line[GOAL_LINE_BYTES] = "";
    const TrialsRoom *room = TrialsFlow_Room();
    if (room == nullptr) {
        /* invariant: a match of a run starts from a room alone, and menus and demos show no flythrough in this play mode */
        G_Fatal("trials: a flythrough started with no room");
    }
    Cinema_AddMessage(TrialsFlow_ModeTitle());
    if (TrialsKind_HasBoss(room->kind)) {
        write_line(line, sizeof line, "defeat %s", TrialsFlow_Name());
    } else {
        TrialsFlow_Goal(line, sizeof line);
    }
    Cinema_AddMessage(line);
    if (room->minutes > 0) {
        if (room->minutes < 2) {
            write_line(line, sizeof line, "in %d minute or less", room->minutes);
        } else {
            write_line(line, sizeof line, "in %d minutes or less", room->minutes);
        }
        Cinema_AddMessage(line);
    }
    if (room->respawns > 0) {
        addLives(room->respawns);
    }
}

/**
 * Writes how many frags of a team win.
 * @param preset The preset of the stage.
 * @param goal Receives the line.
 * @param size The bytes of the line.
 */
static void write_team_frags(const struct Preset *preset, char *goal, size_t size) {
    if (preset->targetCount < 2) {
        write_line(goal, size, "acquire %d team frag", preset->targetCount);
    } else {
        write_line(goal, size, "acquire %d team frags", preset->targetCount);
    }
}

/**
 * Writes the goal line of a stage as its match start shows it.
 * @param levelGoal Its kind (0 rounds, 1 laps, 2 single laps, 3 targets), then the target goal.
 * @param preset Its preset.
 * @param playMode The play mode, 2 for a trial for two. A room of a run asks for team frags in any arena, since only a stage of the
 *                 cartridge has a boss for its arena alone.
 * @param goal Receives the line, empty for a kind with no goal.
 * @param size The bytes of the line.
 */
void Scene_GoalLine(const LevelGoal *levelGoal, const struct Preset *preset, s32 playMode, char *goal, size_t size) {
    goal[0] = '\0';
    switch (levelGoal->kind) {
    case 0:
        if (playMode == 2) {
            write_line(goal, size, "acquire %d team captures", preset->rounds);
        } else if (preset->rounds < 2) {
            write_line(goal, size, "capture the flag %d time", preset->rounds);
        } else {
            write_line(goal, size, "capture the flag %d times", preset->rounds);
        }
        break;
    case 1:
        if (playMode == 2) {
            write_line(goal, size, "acquire %d creature tags", preset->laps);
        } else if (preset->laps < 2) {
            write_line(goal, size, "tag the monkey %d time", preset->laps);
        } else {
            write_line(goal, size, "tag the monkey %d times", preset->laps);
        }
        break;
    case 2:
        if (preset->laps < 2) {
            write_line(goal, size, "acquire %d frag", preset->laps);
        } else {
            write_line(goal, size, "acquire %d frags", preset->laps);
        }
        break;
    case 3:
        if (playMode == PLAY_MODE_TRIALS_GRAPH) {
            write_team_frags(preset, goal, size);
            break;
        }
        switch (levelGoal->goal) {
        case 4:
            write_line(goal, size, "defeat %s", RESULTS_TEXT(g_characterPreviewTextReferenceShared2, g_characterPreviewTextReferenceShared6));
            break;
        case 9:
            write_line(goal, size, "defeat both %s and %s", RESULTS_TEXT(g_characterPreviewTextReferenceShared3, g_characterPreviewTextReferenceEu3),
                             RESULTS_TEXT(g_characterPreviewTextReferenceShared1, g_characterPreviewTextReferenceEu1));
            break;
        case 22:
            write_line(goal, size, "defeat %s", RESULTS_TEXT(g_characterPreviewTextReferenceShared4, g_characterPreviewTextReferenceShared7));
            break;
        case 35:
            write_line(goal, size, "defeat %s", RESULTS_TEXT(g_characterPreviewTextReferenceShared5, g_characterPreviewTextReferenceShared8));
            break;
        default:
            write_team_frags(preset, goal, size);
            break;
        }
        break;
    default:
        break;
    }
}

/** Names the opponent of the level in force. A level with no challenge row, or one with nobody of the roster, names none. */
static void add_opponent(void) {
    const LevelChallenge *challenge = findLevelChallenge(&g_world, g_selectedLevelId);
    char name[40];
    if (challenge == 0 || !Fighter_OnRoster(challenge->character)) {
        return;
    }
    struct ResultsHeadingCharacter *character = &RESULTS_CHARACTERS[Fighter_RosterRow(challenge->character)];
    write_line(name, sizeof name, "%s", ((char *)(((struct ResultsHeadingName *)(character->name))[RESULTS_LANGUAGE].text)));
    Cinema_AddMessage(name);
}

void Scene_ShowResultsGoal(void) {
    char name[40] = "";
    char goal[40] = "";
    u8 mode;
    u8 minutes;
    s32 seconds;
    s32 players;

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
    if (currentGame()->controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        addRoom();
        return;
    }
    Scene_GoalLine(&g_currentResultMode, g_currentStagePreset, currentGame()->controllerMode, goal, sizeof goal);
    mode = currentGame()->controllerMode;
    switch (mode) {
    case 1:
        Cinema_AddMessage(goal);
        players = (s32)((u32)Player_GetLevelProgress(g_localPlayerProfiles, g_localPlayerProfiles[0].slot) >> 1u) + 1;
        if (players < 2) {
            write_line(name, sizeof name, "with %d life", players);
        } else {
            write_line(name, sizeof name, "with %d lives", players);
        }
        Cinema_AddMessage(name);
        break;
    case 3:
        Cinema_AddMessage(goal);
        if (g_currentStagePreset->timeLimit <= 60) {
            write_line(name, sizeof name, "in %02d seconds or less", g_currentStagePreset->timeLimit);
        } else {
            minutes = g_currentStagePreset->timeLimit / 60;
            if (minutes < 2) {
                seconds = g_currentStagePreset->timeLimit % 60;
                if (seconds == 0) {
                    write_line(name, sizeof name, "in %d minute or less", minutes);
                } else {
                    write_line(name, sizeof name, "in %d minute and %02d seconds or less", minutes, seconds);
                }
            } else {
                seconds = g_currentStagePreset->timeLimit % 60;
                if (seconds == 0) {
                    write_line(name, sizeof name, "in %d minutes or less", minutes);
                } else {
                    write_line(name, sizeof name, "in %d minutes and %02d seconds or less", minutes, seconds);
                }
            }
        }
        Cinema_AddMessage(name);
        break;
    case 4:
        add_opponent();
        Cinema_AddMessage(goal);
        addLives(g_currentStagePreset->lives);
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
