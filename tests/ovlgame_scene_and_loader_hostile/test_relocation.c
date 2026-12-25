/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile data against the particle effect relocation, the definition scaling, the route count and
 * the level trigger walks. The real unit, pack reader and lists run. */
#include "COMMON/LEVEL.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "OVLGAME/SCENE_DISPATCHANDRECYCLEQUEUEDTRIGGERS.H"
#include "RENDER/GETPACKSECTION.H"
#include "SYSTEM/LIST.H"
#include "assets/particle_sounds.h"
#include "hostile_pack.h"

#include <limits.h>
#include <math.h>

extern void Scene_RelocateParticleEffectData(uintptr_t scene,
                                             struct ResourceLoadRequest *loadRequest);
extern void Scene_ScaleDefinitionFields(uintptr_t unused, struct ResourceLoadRequest *loadRequest);
extern void Scene_ResolveFrameItemReferences(uintptr_t argument,
                                             struct ResourceLoadRequest *loadRequest);
extern void Scene_DispatchSelectedEntityKinds(Shared_World *scene);
extern void Scene_DispatchAndRecycleQueuedTriggers(Shared_World *scene);

float k_sceneDefinitionFieldScale_de = 1.0f;

static Shared_World world;
static int unpack_result = 1, repair_result, repairs, resolved, fired, dispatched, playback;
static size_t repaired_size;

s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed) {
    (void)handle;
    (void)retainUncompressed;
    return unpack_result;
}

int pack_particle_sounds_repair(void *pack, size_t size, Pack_ParticleSoundReport *report,
                                const char **why) {
    (void)pack;
    (void)report;
    (void)why;
    repairs++;
    repaired_size = size;
    return repair_result;
}

s32 Scene_GetIndexedModelResource(void *scene, s32 index) {
    (void)scene;
    resolved++;
    return (s32)((u32)index ^ 0x1000U);
}

void Cinema_ClearPlaybackFlag(void) {
    playback++;
}
void Cinema_SetPlaybackFlag(void) {
    playback--;
}
void Scene_DispatchEnabledEntityTrigger(Shared_World *scene, LevelItem *item) {
    (void)scene;
    Test_Check(item->kind == 1 || item->kind == 2 || item->kind == 4 || item->kind == 10,
               "only pickup kinds are dispatched");
    dispatched++;
}
void Link_DispatchTrigger(struct Trigger *trigger) {
    (void)trigger;
    fired++;
}

typedef struct Stored {
    void *payload;
    s32 byteCount;
} Stored;

static void relocate(void *table, s32 size) {
    Stored stored = {table, size};
    void *resource = &stored;
    Scene_RelocateParticleEffectData((uintptr_t)&world, (struct ResourceLoadRequest *)&resource);
}

static void *effects(s32 claimed, const s32 *keys, int held) {
    const size_t size = 8U + (size_t)held * sizeof(EffectEntry);
    unsigned char *group = calloc(1, size);
    Test_Check(group != NULL, "effects are allocated");
    memcpy(group + 4, &claimed, 4);
    for (int i = 0; i < held; i++) {
        EffectEntry entry = {0};
        entry.rangeModeFlag = keys[i];
        memcpy(group + 8 + (size_t)i * sizeof entry, &entry, sizeof entry);
    }
    const Hostile_Section sections[3] = {{NULL, 0}, {NULL, 0}, {group, (uint32_t)size}};
    void *table = Hostile_Pack(3, sections);
    free(group);
    return table;
}

static s32 key_of(void *table, int i) {
    EffectEntry entry;
    memcpy(&entry, (unsigned char *)GetPackSection(table, 2) + 8 + (size_t)i * sizeof entry,
           sizeof entry);
    return entry.rangeModeFlag;
}

static void relocation(void) {
    static const s32 keys[4] = {-1, 0, 37, INT_MAX};
    void *table = effects(4, keys, 4);
    relocate(table, 1337);
    Test_Check(repairs == 1 && repaired_size == 1337U && resolved == 3, "each real key resolves");
    Test_Check(key_of(table, 0) == 0 && key_of(table, 1) == 0x1000 &&
                   key_of(table, 3) == (INT_MAX ^ 0x1000),
               "no model reads as zero");
    free(table);

    static const s32 counts[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        table = effects(counts[i], keys, 0);
        resolved = 0;
        relocate(table, 1);
        Test_Check(resolved == 0, "an empty or negative count resolves nothing");
        free(table);
    }

    table = effects(1, keys, 1);
    static const s32 sizes[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        repairs = 0;
        HOSTILE_EXPECT_FATAL(relocate(table, sizes[i]), "a pack with no size stops the game");
        Test_Check(repairs == 0, "no size is never handed to the repair");
    }
    repair_result = -1;
    HOSTILE_EXPECT_FATAL(relocate(table, 16), "a pack the repair refuses stops the game");
    repair_result = 0;
    unpack_result = 0;
    repairs = 0;
    relocate(table, 0);
    Test_Check(repairs == 0, "a failed unpack reads nothing");
    unpack_result = 1;
    free(table);

    const Hostile_Section two[2] = {{NULL, 0}, {NULL, 0}};
    table = Hostile_Pack(2, two);
    HOSTILE_EXPECT_FATAL(relocate(table, 32), "a truncated pack table stops the game");
    free(table);
}

static struct Ent make_entity(u32 kind, float value) {
    struct Ent entity = {0};
    entity.kind = kind;
    entity.scaledValueA = entity.scaledValueF = value;
    entity.scaledKind11ValueA = entity.scaledKind11ValueB = value;
    return entity;
}

static void scaling(void) {
    const struct Ent given[5] = {make_entity(1, 8.0f), make_entity(11, 8.0f), make_entity(0, 8.0f),
                                 make_entity(UINT32_MAX, 8.0f), make_entity(1, NAN)};
    Hostile_Section sections[5];
    for (int i = 0; i < 5; i++) {
        sections[i] = (Hostile_Section){&given[i], sizeof given[i]};
    }
    void *table = Hostile_Pack(5, sections);
    Stored stored = {table, (s32)Hostile_Nested(table).size};
    void *resource = &stored;
    static const float scales[] = {1.0f, 37.0f, 984.0f, INFINITY};
    for (size_t s = 0; s < sizeof scales / sizeof scales[0]; s++) {
        for (int i = 0; i < 5; i++) {
            memcpy(GetPackSection(table, i), &given[i], sizeof given[i]);
        }
        k_sceneDefinitionFieldScale_de = scales[s];
        Scene_ScaleDefinitionFields(0, (struct ResourceLoadRequest *)&resource);
        const struct Ent *one = GetPackSection(table, 0);
        const struct Ent *eleven = GetPackSection(table, 1);
        const struct Ent *zero = GetPackSection(table, 2);
        const struct Ent *past = GetPackSection(table, 3);
        const struct Ent *bad = GetPackSection(table, 4);
        Test_Check(one->scaledValueA == 8.0f * scales[s] && one->scaledKind11ValueA == 8.0f,
                   "kind one scales its own fields");
        Test_Check(eleven->scaledKind11ValueB == 8.0f * scales[s] && eleven->scaledValueA == 8.0f,
                   "kind eleven scales its own fields");
        Test_Check(zero->scaledValueA == 8.0f && past->scaledValueA == 8.0f,
                   "other kinds are left");
        Test_Check(isnan(bad->scaledValueA), "a value that is no number stays one");
    }
    k_sceneDefinitionFieldScale_de = 1.0f;

    static const s32 none[2] = {0, 8}, negative[2] = {-1337, 8};
    stored = (Stored){(void *)none, sizeof none};
    Scene_ScaleDefinitionFields(0, (struct ResourceLoadRequest *)&resource);
    stored = (Stored){(void *)negative, sizeof negative};
    HOSTILE_EXPECT_FATAL(
        Scene_ScaleDefinitionFields(0, (struct ResourceLoadRequest *)&resource),
        "a negative count of definitions stops the game");
    free(table);

    s32 route = INT_MIN;
    stored = (Stored){&route, sizeof route};
    Scene_ResolveFrameItemReferences((uintptr_t)&world, (struct ResourceLoadRequest *)&resource);
    Test_Check(world.routeCount == &route, "the route block is bound as given");
    unpack_result = 0;
    stored = (Stored){NULL, 0};
    Scene_ResolveFrameItemReferences((uintptr_t)&world, (struct ResourceLoadRequest *)&resource);
    Test_Check(world.routeCount == &route, "a failed unpack keeps the route block");
    unpack_result = 1;
}

static void pickup_kinds(void) {
    static LevelItem items[256];
    for (int i = 0; i < 256; i++) {
        items[i].kind = (u8)i;
    }
    world.recordArray = (void *)items;
    world.alternateRecordArray = (void *)items;
    world.recordCount = world.alternateRecordCount = 256;
    Scene_DispatchSelectedEntityKinds(&world);
    Test_Check(dispatched == 8 && playback == 0, "four kinds of each list are dispatched");
    static const s32 counts[] = {0, -1, INT_MIN};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        world.recordCount = world.alternateRecordCount = counts[i];
        world.recordArray = world.alternateRecordArray = NULL;
        Scene_DispatchSelectedEntityKinds(&world);
    }
    Test_Check(dispatched == 8 && playback == 0, "an empty or negative list is never read");
}

static void queued_triggers(void) {
    static CActiveLink links[48];
    static struct Trigger trigger;
    List_InitializeIntrusive(&world.activeLinks, offsetof(CActiveLink, prev),
                             offsetof(CActiveLink, next));
    List_InitializeIntrusive(&world.freeLinks, offsetof(CActiveLink, prev),
                             offsetof(CActiveLink, next));
    Scene_DispatchAndRecycleQueuedTriggers(&world);
    Test_Check(fired == 0, "an empty queue fires nothing");
    for (int i = 0; i < 48; i++) {
        links[i].object = &trigger;
        List_AppendIntrusive(&world.freeLinks, &links[i]);
    }
    for (int cycle = 0; cycle < 37; cycle++) {
        const int queued = cycle % 2 == 0 ? 48 : 1;
        for (int i = 0; i < queued; i++) {
            void *link = world.freeLinks.head;
            List_RemoveIntrusive(&world.freeLinks, link);
            List_AppendIntrusive(&world.activeLinks, link);
        }
        fired = 0;
        Scene_DispatchAndRecycleQueuedTriggers(&world);
        Test_Check(fired == queued && world.activeLinks.count == 0 && world.freeLinks.count == 48,
                   "every queued trigger fires once and frees its link");
    }
}

int main(void) {
    relocation();
    scaling();
    pickup_kinds();
    queued_triggers();
    (void)puts("relocation: ok");
    return 0;
}
