/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Placed props (registration, visibility, attachments), the placed object lookup and the round
 * reset. */
#include "support.h"

#include "COMMON/GAMEPLAY_CAMERA.H"
extern u32 g_gameFrameCounter;
extern double g_tickSeconds;

static void lookup_filters_and_caps(void) {
    s32 keys[MAX_PLACED];
    Shared_Placed objects[MAX_PLACED];
    Shared_Placed out[MAX_PLACED];
    for (int i = 0; i < MAX_PLACED; i++) {
        keys[i] = i < 70 ? 1 : 2;
        objects[i] = PLACED((f32)i, 0.0f, 0.0f, (s16)(i % 2));
    }
    World_Reset();
    World_SetPlaced(keys, objects, MAX_PLACED);
    Test_Check(Scene_FindPlacedObjectsByKey(&g_world, -1, 2, out, MAX_PLACED) == 10, "key range");
    Test_Check(Scene_FindPlacedObjectsByKey(&g_world, 1, 2, out, MAX_PLACED) == 5, "kind filter");
    Test_Check(Scene_FindPlacedObjectsByKey(&g_world, -1, 2, out, 3) == 3, "caller's cap");
    Test_Check(Scene_FindPlacedObjectsByKey(&g_world, -1, 3, out, MAX_PLACED) == 0, "no key");
    Test_Check(Scene_FindPlacedObjectsByKey(&g_world, -1, 1, out, MAX_PLACED) == 64,
               "one key matches at most 64");
    u64 seen = 0;
    for (int i = 0; i < 64; i++) {
        seen |= UINT64_C(1) << (unsigned)out[i].pos.x;
    }
    Test_Check(seen == ~UINT64_C(0), "each candidate is returned once");
}

static void register_props(PlacedProp *full, PlacedProp *packed, unsigned char fill) {
    static PlacedPropRecord record;
    static PackedPlacedPropDefinition small;
    static char segments[4096];
    memset(&record, 0, sizeof record);
    memset(&small, 0, sizeof small);
    record.id = 41;
    record.position.x = 100.0f;
    record.scale.x = record.scale.y = record.scale.z = 1.0f;
    record.flags = 0x40;
    record.segment = 0xFFFF;
    record.rotation[3] = 127;
    small.id = 42;
    small.scale = 1.0f;
    small.cellX = 3;
    small.cellZ = 4;
    small.height = 100;
    small.placement = 0x10U | 0x20U;
    small.segment = 2;
    small.extents[1] = small.extents[3] = small.extents[5] = 10;
    memset(full, fill, sizeof *full);
    memset(packed, fill, sizeof *packed);
    g_geometry.radius = 3.0f;
    Statinst_InitPlacedProp(full, &record, 7, segments);
    Statinst_InitializePlacedProp(packed, &small, 8, segments, 16.0f);
    Test_Check(full->segment == NULL, "no segment");
    Test_Check(packed->segment != NULL && (char *)packed->segment > segments,
               "segment is linked into the level's table");
}

static void registration(void) {
    PlacedProp full, packed;
    World_Reset();
    register_props(&full, &packed, 0xA5);
    Test_Check(full.id == 41 && full.owner == 7 && packed.id == 42 && packed.owner == 8,
               "identity");
    Test_Check(full.state == 0 && full.index == -1 && full.selected == 0 && full.size == 0 &&
                   full.loadedResource == NULL && full.litModel == 0 && full.animationTimer == 0,
               "a fresh prop holds no geometry");
    Test_Check(full.min.x < 0.0f && full.max.x > 200.0f && full.min.y < -102.0f, "fixed cube");
    Test_Check(packed.position.x == -48.0f && packed.position.z == -64.0f, "mirrored cell");
    Test_Check(packed.min.x == -48.5f && packed.max.x > 53.8f && packed.max.x < 55.0f, "extents");
    Test_Check(g_geometry.radiusSquared == 9, "squared radius cached on the model");
    Test_Check((u32)packed.key - (u32)full.key == 1U << 10U, "each prop takes the next light key");
}

static s32 fade_at(PlacedProp *prop, GameplayCamera *camera, f32 x) {
    camera->position.x = x;
    g_tickSeconds = 1.0 / 30.0;
    ++g_gameFrameCounter; /* a prop fades once a built frame */
    return Statinst_UpdateDistanceFade(prop, camera);
}

static void visibility(void) {
    StaticModelAnimationDescriptor model = {.key = 1, .key2 = -1, .period = 5000};
    PlacedProp prop = {0};
    GameplayCamera camera = {0};
    prop.model = &model;
    for (int tick = 1; tick <= 8; tick++) {
        Test_Check(fade_at(&prop, &camera, 10.0f) == 1 && prop.fade == tick, "fades in by one");
    }
    Test_Check(fade_at(&prop, &camera, 10.0f) == 1 && prop.fade == 8, "full");
    /* Squared distance at twice the period takes the far key, and -1 fades out. */
    for (int tick = 7; tick >= 0; tick--) {
        Test_Check(fade_at(&prop, &camera, 100.0f) == 1 && prop.fade == tick, "fades out by one");
        Test_Check((prop.flags & 4U) != 0, "marked while fading");
    }
    Test_Check(fade_at(&prop, &camera, 100.0f) == 0 && prop.fade == 0, "gone");
    prop.flags = 0x200;
    Test_Check(fade_at(&prop, &camera, 10.0f) == 1 && prop.fade == 8, "snap in");
    Test_Check(fade_at(&prop, &camera, 100.0f) == 0 && prop.fade == 0, "snap out");
    Test_Check(prop.animationTimer == 10000, "the squared distance is kept for the draw");
}

typedef struct AttachmentRecord {
    u16 pad0, type;
    u32 pad4;
    f32 offset[3];
    s32 params[2];
} AttachmentRecord;

static void attachments(void) {
    static struct {
        s32 tag, count;
        AttachmentRecord entries[3];
    } table = {0, 3, {{0, 8, 0, {1, 0, 0}}, {0, 3, 0, {2, 0, 0}}, {0, 8, 0, {3, 0, 0}}}};
    static struct {
        u32 sections, offsets[4], size;
    } model = {4, {24, 24, 24, 24}, 24 + sizeof table};
    PlacedProp prop = {0};
    f32 matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 500, 0, 0, 1};
    World_Reset();
    memcpy(prop.matrix, matrix, sizeof matrix);
    g_attachmentModel = &model;
    g_attachmentTable = &table;
    Statinst_DispatchAttachmentEvents(&prop, 0);
    Test_Check(g_recorder.effects == 2 && g_recorder.effectType[0] == 8 &&
                   g_recorder.effectType[1] == 8,
               "only type 8 unless all are asked for");
    Test_Check(g_recorder.effectX[0] == 501.0f && g_recorder.effectX[1] == 503.0f,
               "offsets follow the prop's transform");
    Statinst_DispatchAttachmentEvents(&prop, 1);
    Test_Check(g_recorder.effects == 5 && g_recorder.effectType[3] == 3, "all attachments");
    Test_Check(g_recorder.unlocks == g_recorder.requests && g_recorder.requests == 4,
               "every resource is unlocked");
}

/* Fills the fields a new life must overwrite, then gives the ones it reads plain values. */
static void dirty_player(SharedPlayer *p, unsigned char fill) {
#define POISON(field) memset((void *)&p->field, fill, sizeof p->field)
    POISON(health);
    POISON(shield);
    POISON(reserve);
    POISON(actor.motionState);
    POISON(jumpCooldown);
    POISON(zoom);
    POISON(parent);
    POISON(marker);
    POISON(glowDuration);
    POISON(pendingTime);
    POISON(held);
    POISON(toggleState);
    POISON(locked);
    POISON(frozen);
    POISON(roundResetWordA);
    POISON(roundResetWordB);
    POISON(movementSpeed);
    POISON(sideSpeed);
    POISON(verticalSpeed);
    POISON(velocity);
    POISON(crouch);
    POISON(swim);
    POISON(zoomed);
    POISON(carried);
    POISON(target);
    POISON(damageTimers);
#undef POISON
    p->slots[2].kind = 1;
    p->slots[2].category = 3;
    p->slots[5].kind = 1;
    p->slots[5].category = 2;
}

static void check_new_life(const SharedPlayer *p) {
    Test_Check(p->health == 25600 && p->actor.motionState == 0, "health and motion");
    Test_Check(p->jumpCooldown == 0 && p->zoom == 0 && p->parent == NULL && p->marker == 0 &&
                   p->glowDuration == 0 && p->pendingTime == 0 && p->held == NULL &&
                   p->toggleState == 0,
               "carried state");
    Test_Check(p->locked == 0 && p->frozen == 0 && p->roundResetWordB == 0, "locks and round word");
    Test_Check(p->movementSpeed == 0 && p->sideSpeed == 0 && p->verticalSpeed == 0 &&
                   p->velocity.x == 0 && p->velocity.y == 0 && p->velocity.z == 0,
               "motion is at rest");
    Test_Check(p->crouch == 0 && p->swim == 0 && p->zoomed == 0 && p->carried == -1 &&
                   p->target == -1,
               "pose and aim");
    for (int i = 0; i < 5; i++) {
        Test_Check(p->damageTimers[i].m_FramesRemaining == 0.0f, "damage over time stops");
    }
    Test_Check(p->slots[2].kind == 0 && p->slots[2].category == -1, "round weapons are taken back");
    Test_Check(p->slots[5].kind == 1 && p->slots[5].category == 2, "other weapons stay");
}

static void round_reset_is_isolated(void) {
    const s32 key = 1;
    /* Clear of the other player at the origin, so the only point is free. */
    const Shared_Placed point = PLACED(640.0f, 0.0f, 0.0f, 0);
    PlacedProp full, packed;
    World_Reset();
    World_SetPlaced(&key, &point, 1);
    World_SetPlayers(2);
    g_gameSettings.local = 1;
    register_props(&full, &packed, 0x5A);
    const uint64_t propBefore = Digest_Bytes(0, &full, sizeof full);
    g_players[0].computerControlled = 1;
    g_players[0].currentItem = key;
    dirty_player(&g_players[0], 0xA5);
    dirty_player(&g_players[1], 0x5A);
    const uint64_t otherBefore = Digest_Bytes(0, &g_players[1], sizeof g_players[1]);
    Player_PlacePlayerForRound(&g_players[0]);
    check_new_life(&g_players[0]);
    Test_Check(g_players[0].roundResetWordA == 0, "the round start word is cleared");
    Test_Check(Digest_Bytes(0, &g_players[1], sizeof g_players[1]) == otherBefore,
               "the other player is untouched");
    Test_Check(Digest_Bytes(0, &full, sizeof full) == propBefore, "placed props are untouched");
    Test_Check(g_recorder.healthInits == 1 && g_recorder.weaponResets == 1 &&
                   g_recorder.navResets == 1,
               "one reset of health, weapons and navigation");
    Test_Check(g_players[0].aiController->current == 640, "navigation restarts at the spawn");

    g_world.frozen = 2;
    g_world.selectionTimer = 3.0f;
    g_world.selectionFlags = 1;
    memset(g_world.selectionValues, 0xA5, sizeof g_world.selectionValues);
    g_world.level = 6;
    Scene_ResetSelectionState((char *)&g_world);
    Test_Check(g_world.selectionState == 2 && g_world.frozen == 0 && g_world.selectionTimer == 0 &&
                   g_world.selectionFlags == 0,
               "selection state");
    for (int i = 0; i < 4; i++) {
        Test_Check(g_world.selectionValues[i] == 0, "selection values");
    }
    Test_Check(g_world.level == 6 && g_world.placedObjectTable != NULL, "the level stays loaded");
}

static void single_player_reset_health(void) {
    World_Reset();
    World_SetPlayers(1);
    dirty_player(&g_players[0], 0xA5);
    g_players[0].computerControlled = 1;
    Player_ResetRespawnedPlayer(&g_players[0]);
    check_new_life(&g_players[0]);
    Test_Check(g_players[0].actor.behavior.health == 25600, "the body mirrors the health");
    Test_Check(g_recorder.weaponResets == 0, "single player keeps its weapon reset elsewhere");
}

void Test_Objects(void) {
    lookup_filters_and_caps();
    registration();
    visibility();
    attachments();
    round_reset_is_isolated();
    single_player_reset_health();
}
