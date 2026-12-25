/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Static events. The real scene update advances the event phase and the real prop dispatch places
 * each attached event. The cache hands out the models and tables laid out here, and the delivery is
 * recorded. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/SCENE_FINDTRACKEDACTORS.H"
#include "harness.h"

/* Owners 1 and 2 have events, 3 has no model, 4 no table and 5 an empty table. */
enum { OWNERS = 5, TABLE_KEY = 1000, ALWAYS = 8, ON_PHASE = 2, SECONDS = 4 };

typedef struct EventTable {
    s32 pad;
    s32 count;
    struct Attachment entries[2];
} EventTable;

static EventTable s_tables[OWNERS + 1];
static void *s_tableSlots[OWNERS + 1];
static void *s_modelSlot;
static PlacedProp *s_props;
static Digest s_delivered;
static int s_always, s_phased, s_held;

void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner,
                            void *tag, const char *spare, u32 direct) {
    (void)unused, (void)source, (void)size, (void)owner, (void)tag, (void)spare, (void)direct;
    if (mode == 4) {
        if (key == 3) {
            return NULL;
        }
        s_held++;
        return (void *)&s_modelSlot;
    }
    if (key == TABLE_KEY + 4) {
        return NULL;
    }
    s_held++;
    return (void *)&s_tableSlots[key - TABLE_KEY];
}

s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut) {
    (void)directory, (void)sectionIndex;
    *sectionSizeOut = (s32)sizeof(EventTable);
    return TABLE_KEY + bankOffset;
}

void Cache_UnlockResource(void *heap, struct CacheResourceNode *resource) {
    (void)heap, (void)resource;
    s_held--;
}

void Events_DeliverContactEffect(void *source, void *target, s32 effect, s32 delay,
                                 CVector3 position, ContactEffectStyle payload) {
    PlacedProp *prop = source;
    Test_Check(source == target && delay == -1, "a prop delivers its event to itself");
    Test_Check(position.x == (float)(10 * prop->owner + effect) && position.y == 2.0f &&
                   position.z == 0.0f,
               "the event stands at its offset from the prop");
    if (effect == ALWAYS) {
        s_always++;
    } else {
        s_phased++;
    }
    Digest_Int(&s_delivered, prop->owner);
    Digest_Int(&s_delivered, effect);
    Digest_Float(&s_delivered, position.x);
    Digest_Int(&s_delivered, payload.kind);
}

static void build_scene(unsigned char poison) {
    Harness_FreshWorld(poison);
    s_props = Harness_Poisoned(OWNERS * sizeof *s_props, poison);
    s_always = s_phased = s_held = 0;
    Digest_Start(&s_delivered);
    for (int owner = 1; owner <= OWNERS; owner++) {
        EventTable *table = &s_tables[owner];
        memset(table, 0, sizeof *table);
        table->count = owner == 5 ? 0 : 2;
        static const u16 types[2] = {ALWAYS, ON_PHASE};
        for (int i = 0; i < 2; i++) {
            const float x = (float)types[i];
            table->entries[i].type = types[i];
            memcpy(&table->entries[i].offset, &(CVector3){x, 2.0f, 0.0f},
                   sizeof table->entries[i].offset);
        }
        s_tableSlots[owner] = table;

        PlacedProp *prop = &s_props[owner - 1];
        prop->owner = owner;
        float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, (float)(10 * owner), 0, 0, 1};
        memcpy(prop->matrix, matrix, sizeof matrix);
        g_world.queued[g_world.queuedCount++] = prop;
    }
}

static uint64_t finish_scene(void) {
    Digest digest = s_delivered;
    Digest_Float(&digest, g_world.eventPhase);
    Digest_Int(&digest, s_always);
    Digest_Int(&digest, s_phased);
    free(s_props);
    s_props = NULL;
    return digest.value;
}

static void frame(float step) {
    g_frameElapsedTime = step;
    Scene_UpdateStaticEventInstances(&g_world);
    Test_Check(s_held == 0, "every held resource is released, with or without a target");
    Test_Check(g_world.eventPhase <= 0.0f && g_world.eventPhase >= -1.0f, "the phase wraps");
}

/* Props 1 and 2 have events. A full dispatch comes about once per game time unit at every tick
 * rate. */
static uint64_t run_rate(int rate, unsigned char poison) {
    build_scene(poison);
    const int frames = SECONDS * g_tickRates[rate] / 2;
    for (int i = 0; i < frames; i++) {
        frame(Harness_FrameStep(g_tickRates[rate]));
    }
    const int units = SECONDS * 15;
    Test_Check(s_always == 2 * frames, "the every frame event fires every frame");
    Test_Check(s_phased >= 2 * (units - 1) && s_phased <= 2 * (units + 1),
               "the phased event follows game time");
    return finish_scene();
}

/* A zero step fires no phased event, a huge one fires it once, and a scene load empties the queue.
 */
static uint64_t run_extremes(int stalled, unsigned char poison) {
    build_scene(poison);
    for (int i = 0; i < stalled; i++) {
        frame(0.0f);
    }
    Test_Check(s_phased == 0 && s_always == 2 * stalled,
               "a zero step fires the every frame event alone");
    frame(1.0e6f);
    Test_Check(s_phased == 2, "a huge step fires each phased event once");
    const uint64_t played = finish_scene();

    Harness_ReloadScene();
    Test_Check(g_world.queuedCount == 0 && g_world.eventPhase == 0.0f,
               "a scene load clears the static events");
    const int before = s_always;
    frame(0.5f);
    Test_Check(s_always == before, "a cleared scene delivers nothing");
    return played;
}

void Suite_Events(void) {
    uint64_t rates[RATE_COUNT];
    for (int rate = 0; rate < RATE_COUNT; rate++) {
        rates[rate] =
            Harness_Deterministic(run_rate, rate, "static events do not depend on the fill");
        for (int earlier = 0; earlier < rate; earlier++) {
            Test_Check(rates[rate] != rates[earlier], "each tick rate gives its own digest");
        }
    }
    const uint64_t brief =
        Harness_Deterministic(run_extremes, 1, "extreme steps do not depend on the fill");
    const uint64_t longer =
        Harness_Deterministic(run_extremes, 5, "extreme steps do not depend on the fill");
    Test_Check(brief != longer, "another stall gives another digest");
}
