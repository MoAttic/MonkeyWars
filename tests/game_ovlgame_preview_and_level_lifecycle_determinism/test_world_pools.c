/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pools a level load builds in the world record and what places its objects, over the real
 * units: scene actors, effect slots, dynamic lights, HUD nodes, the render direction and the placed
 * object queries. Every run starts over memory filled with a byte of its own. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/LEVEL.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/RENDERSETTINGS.H"
#include "COMMON/RENDER_DIRECTION.H"
#include "COMMON/RESULTS.H"
#include "COMMON/WORLD.H"
#include "OVLGAME/OVLGAME_INITIALIZEDYNAMICLIGHTPOOL.H"
#include "RENDER/EFFECT_POOL_OPERATIONS.H"
#include "digest.h"

#include <math.h>

extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern s32 Animpool_ReleaseSceneEffect(SceneActor *node);
extern void Effect_InitEffectPool(EffectSlotPool *pool);
extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern int Match_InitParticleQuad(void);
extern s32 Scene_FindNearestPlacedObject(Shared_World *world, f32 *position, s32 kind,
                                         Shared_Placed *out);
extern void Scene_ResetSelectionState(char *state);
extern void Scene_SetSelection(void *state, int selection, int mode);
extern void Scene_UpdatePendingObjects(Shared_World *world);

Shared_World g_world;
Vtx g_particleQuadVertices[4];
EffectDefinitionBounds g_defaultEffectDefinition, g_boundedEffectDefinition;
float g_effectDefinitionDefaultBounds = 12.5f;
const f32 g_defaultEffectDirectionX = 1.0f, g_defaultEffectDirectionY = 2.0f,
          g_defaultEffectDirectionZ = 2.0f;

enum {
    ACTORS = 32,
    LIGHTS = 8,
    HUD_SEGMENTS = 96,
    HUD_RECORDS = 100,
    PLACED = 40,
    ITEMS = 6,
    FOUND = 8
};

static Digest s_digest;
static uint32_t s_random;
static int s_barriers;
static s32 s_spawned;
static EffectSlotPool s_effects;
static struct CGameDynamicLight_t s_lights;
static RibbonWorld s_ribbons;
static LevelItem s_items[ITEMS], s_alternates[ITEMS];
static struct {
    s32 tag, count, keys[PLACED];
} s_keys;
static struct {
    s32 tag, count;
    Shared_Placed objects[PLACED];
} s_placed;

/* The pack table around both sections: their count, their offsets and the total size. */
static const u32 s_placedTable[4] = {2, 16, 16 + sizeof s_keys, 16 + sizeof s_keys + sizeof s_placed};

u32 Graphu64_NextRandom(void) {
    s_random = s_random * 1664525u + 1013904223u;
    return s_random >> 8u;
}

void *GetPackSection(void *table, s32 section) {
    (void)table;
    return section == 0 ? (void *)&s_keys : (void *)&s_placed;
}

f32 Graphu64_GetPointDistance(f32 *a, f32 *b) {
    const f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];

    return x * x + y * y + z * z;
}

void Graphu64_NormalizeVec3(f32 *vector) {
    const f32 length = sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]);

    for (int i = 0; i < 3; i++) {
        vector[i] /= length;
    }
}

void Playerai_InitializeCompactAnimationState(ActorDefinitionHeader *definition) {
    memset(definition, 0, sizeof *definition);
}

void InitializeEffectSlot(struct EffectSlot *slot) {
    slot->definition = &g_defaultEffectDefinition.header;
    slot->active = 3;
    slot->state = 0;
}

void Fx_UpdateEffectLists(void *owner) {
    digest_int(&s_digest, owner == &s_ribbons);
}

void G_SoundFlat(s32 cue) {
    digest_int(&s_digest, cue);
}

void Cinema_ClearPlaybackFlag(void) {
    s_barriers++;
}

void Cinema_SetPlaybackFlag(void) {
    s_barriers--;
}

void Scene_DispatchEnabledEntityTrigger(Shared_World *world, LevelItem *item) {
    Test_Check(world == &g_world && s_barriers == 1, "a pending object runs inside the barriers");
    digest_int(&s_digest, item->index);
}

static void digest_slots(const IntrusiveList *list) {
    const SceneActor *slots = g_world.effectPool[0].DynAnims;
    int walked = 0;

    for (const SceneActor *at = list->head; at != nullptr && walked <= ACTORS; at = at->next) {
        digest_int(&s_digest, at - slots);
        walked++;
    }
    Test_Check(walked == list->count, "a slot list counts what it links");
}

/* One second of spawns and releases at the tick rate, then the level is left. */
static void churn_actors(const Case *input) {
    struct CAnimPool *pool = &g_world.effectPool[0];
    const int room = g_world.visibilityEnabled ? ACTORS : 3;
    int refused = 0;

    Ovlgame_InitializeSceneEffectPool(pool);
    Test_Check(pool->FreeList.count == ACTORS && pool->UsedList.count == 0,
               "a new actor pool is free");
    s_spawned = 0;
    for (int tick = 0; tick < input->rate; tick++) {
        if (Graphu64_NextRandom() % 3u != 0) {
            SceneActor *slot = Animpool_AcquireSceneEffect(pool, &s_spawned);

            if (slot == nullptr) {
                refused++;
            }
        } else if (pool->UsedList.count > 0) {
            Animpool_ReleaseSceneEffect(pool->UsedList.tail);
        }
        Test_Check(s_spawned == pool->UsedList.count && s_spawned <= room &&
                       pool->FreeList.count + pool->UsedList.count == ACTORS,
                   "no slot is lost or taken twice");
    }
    digest_int(&s_digest, refused);
    digest_slots(&pool->UsedList);
    digest_slots(&pool->FreeList);
    while (pool->UsedList.count > 0) {
        Animpool_ReleaseSceneEffect(pool->UsedList.head);
    }
    Test_Check(s_spawned == 0 && pool->FreeList.count == ACTORS && pool->UsedList.head == nullptr,
               "a left level gives every slot back");
    digest_slots(&pool->FreeList);
}

static void load_effects(void) {
    Effect_InitEffectPool(&s_effects);
    Test_Check((void *)s_effects.free == (void *)s_effects.slots && s_effects.head == nullptr &&
                   s_effects.tail == nullptr,
               "every effect slot starts free");
    for (int i = 0; i < EFFECT_SLOTS; i++) {
        const struct EffectSlot *slot = &s_effects.slots[i];

        Test_Check(slot->prev == (i == 0 ? nullptr : &s_effects.slots[i - 1]) &&
                       slot->next == (i == EFFECT_SLOTS - 1 ? nullptr : &s_effects.slots[i + 1]),
                   "the free slots chain in order");
        digest_int(&s_digest, slot->active);
        digest_int(&s_digest, slot->state);
    }
    digest_int(&s_digest, g_defaultEffectDefinition.header.kind);
    digest_int(&s_digest, g_defaultEffectDefinition.header.flags);
    digest_int(&s_digest, g_boundedEffectDefinition.header.flags);
    digest_float(&s_digest, g_boundedEffectDefinition.radius);
    digest_float(&s_digest, g_boundedEffectDefinition.height);
}

static void load_lights(void) {
    int walked = 0;

    Ovlgame_InitializeDynamicLightPool(&s_lights);
    Test_Check(s_lights.m_FreeList.count == LIGHTS && s_lights.m_ActiveList.count == 0,
               "every light starts free");
    for (const struct CDLight_t *light = s_lights.m_FreeList.head;
         light != nullptr && walked <= LIGHTS; light = light->m_pNext) {
        Test_Check(light->m_pROMLight == nullptr, "a free light copies no level light");
        digest_int(&s_digest, light - s_lights.m_DLights);
        digest_float(&s_digest, light->m_ColorFade);
        digest_int(&s_digest, light->m_bEnabled);
        walked++;
    }
    Test_Check(walked == LIGHTS, "the free lights are all linked");
}

static void load_hud(void) {
    const ListHeader *lists = (const ListHeader *)&s_ribbons.lists;
    const ListHeader *timers = (const ListHeader *)&s_ribbons.timerLists;
    const ListHeader *segments = (const ListHeader *)&s_ribbons.actorList;

    Hud_InitializeWorldActorPools(&s_ribbons);
    Test_Check(lists[0].count == 32 && lists[1].count == 0 && timers[0].count == 3 &&
                   timers[1].count == 0,
               "the node pools start full with nothing live");
    Test_Check(segments->count == HUD_SEGMENTS && s_ribbons.recordList.count == HUD_RECORDS,
               "the HUD lists are full");
    for (int i = 0; i < 10; i++) {
        Test_Check(s_ribbons.cells[i].count == 0, "a cell starts empty");
    }
    digest_int(&s_digest, s_ribbons.vertexPool.state);
    digest_int(&s_digest, s_ribbons.vertexPool.remaining);
    digest_int(&s_digest,
               lists[0].count + timers[0].count + segments->count + s_ribbons.recordList.count);
}

static void load_scene_state(const Case *input) {
    RenderSettings settings;

    memset(&settings, 0x33, sizeof settings);
    settings.lockFlag = input->index;
    Ovlgame_InitializeRenderDirection(&settings);
    Test_Check(settings.ready == 1 && settings.lockFlag == input->index,
               "the direction is set and the lock kept");
    digest_bytes(&s_digest, &settings.direction, sizeof settings.direction);

    Test_Check(Match_InitParticleQuad() == 0, "the quad is written");
    for (int i = 0; i < 4; i++) {
        const Vtx *vertex = &g_particleQuadVertices[i];

        digest_int(&s_digest, vertex->x);
        digest_int(&s_digest, vertex->y);
        digest_int(&s_digest, vertex->z);
        digest_int(&s_digest, vertex->s);
        digest_int(&s_digest, vertex->t);
        digest_int(&s_digest, vertex->r);
        digest_int(&s_digest, vertex->g);
        digest_int(&s_digest, vertex->b);
        digest_int(&s_digest, vertex->a);
    }

    Scene_ResetSelectionState((char *)&g_world);
    Test_Check(g_world.selectionState == 2 && g_world.frozen == 0 &&
                   g_world.selectionTimer == 0.0f && g_world.selectionFlags == 0 &&
                   g_world.selectionValues[1] == 0,
               "a new level has no selection running");
    Scene_SetSelection(&g_world, input->width, 2);
    Test_Check(g_world.frozen == 1 && g_world.selectionValues[1] == input->width,
               "a selection freezes the world");
    digest_int(&s_digest, g_world.selectionValues[1]);
    Scene_ResetSelectionState((char *)&g_world);
    for (int i = 0; i < 4; i++) {
        digest_int(&s_digest, g_world.selectionValues[i]);
    }

    for (int i = 0; i < ITEMS; i++) {
        s_items[i].index = (u8)((input->width + i) % 251);
        s_alternates[i].index = (u8)((input->height + i) % 241);
    }
    g_world.recordArray = s_items;
    g_world.alternateRecordArray = s_alternates;
    g_world.recordCount = 1 + input->index % ITEMS;
    g_world.alternateRecordCount = ITEMS - input->index % ITEMS;
    Scene_UpdatePendingObjects(&g_world);
    Test_Check(s_barriers == 0, "the barriers close");
}

static void place_objects(const Case *input) {
    Shared_Placed found[FOUND], nearest;
    f32 at[3] = {(f32)input->width, 0.0f, (f32)input->height};

    s_keys.count = s_placed.count = PLACED;
    for (int i = 0; i < PLACED; i++) {
        s_keys.keys[i] = i / 10;
        memset(&s_placed.objects[i], 0, sizeof s_placed.objects[i]);
        s_placed.objects[i].pos = (CVector3){(f32)((i * 911 + input->rate) % input->width), (f32)i,
                                             (f32)((i * 577) % input->height)};
        s_placed.objects[i].heading = (f32)i * 0.5f;
        s_placed.objects[i].kind = (s16)(i % 3);
    }
    g_world.placedObjectTable = (void *)s_placedTable;
    for (s32 key = 0; key < 5; key++) {
        const s32 count = Scene_FindPlacedObjectsByKey(&g_world, key % 3 - 1, key, found, FOUND);

        Test_Check(count >= 0 && count <= FOUND && (key < 4 || count == 0),
                   "a query stays inside its room");
        digest_int(&s_digest, count);
        for (int i = 0; i < count; i++) {
            digest_bytes(&s_digest, &found[i].pos, sizeof found[i].pos);
            digest_float(&s_digest, found[i].heading);
            digest_int(&s_digest, found[i].kind);
        }
    }
    memset(&nearest, 0, sizeof nearest);
    digest_int(&s_digest, Scene_FindNearestPlacedObject(&g_world, at, 1, &nearest));
    digest_bytes(&s_digest, &nearest.pos, sizeof nearest.pos);
}

static uint64_t run(const Case *input, unsigned char fill) {
    s_digest = digest_start();
    s_random = (uint32_t)(input->index * 7919 + input->rate);
    memset(&g_world, fill, sizeof g_world);
    memset(&s_effects, fill, sizeof s_effects);
    memset(&s_lights, fill, sizeof s_lights);
    memset(&s_ribbons, fill, sizeof s_ribbons);
    memset(g_particleQuadVertices, fill, sizeof g_particleQuadVertices);
    memset(&g_defaultEffectDefinition, fill, sizeof g_defaultEffectDefinition);
    memset(&g_boundedEffectDefinition, fill, sizeof g_boundedEffectDefinition);
    g_world.visibilityEnabled = input->index % 2;
    /* Two loads of the same level over each other: the second starts from the marks of the first.
     */
    for (int load = 0; load < 2; load++) {
        churn_actors(input);
        load_effects();
        load_lights();
        load_hud();
        load_scene_state(input);
        place_objects(input);
    }
    return s_digest.value;
}

int main(void) {
    digest_matrix(run, "world_pools");
    return 0;
}
