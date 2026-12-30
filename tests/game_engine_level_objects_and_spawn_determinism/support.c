/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fixtures and the wrapped calls. The world, the settings and the session are the game
 * library's own. */
#include "support.h"

Recorder g_recorder;
SharedPlayer g_players[MAX_PLAYERS];
Shared_PlayerSettingsRecord g_records[MAX_PLAYERS];
AiController g_controllers[MAX_PLAYERS];
LevelActor *g_triggerActors;
PropGeometry g_geometry;
void *g_attachmentTable;
void *g_attachmentModel;

static char s_floors[16];
static char s_section[8];
static unsigned char s_controllerProfile[256];

typedef struct PlacedPack {
    u32 sections;
    u32 offsets[2];
    u32 size;
    struct {
        s32 tag, count;
        s32 keys[MAX_PLACED];
    } keys;
    struct {
        s32 tag, count;
        Shared_Placed objects[MAX_PLACED];
    } list;
} PlacedPack;

static PlacedPack s_placed;

void World_Reset(void) {
    memset(&g_recorder, 0, sizeof g_recorder);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(g_players, 0, sizeof g_players);
    memset(g_records, 0, sizeof g_records);
    memset(g_controllers, 0, sizeof g_controllers);
    g_triggerActors = NULL;
    Com_RngReseed(1);
}

void World_SetPlayers(int count) {
    for (int i = 0; i < count; i++) {
        g_players[i].playerIndex = i;
        g_players[i].record = &g_records[i];
        g_players[i].controller = (struct ControllerProfile *)s_controllerProfile;
        g_players[i].aiController = &g_controllers[i];
        g_players[i].next = i + 1 < count ? &g_players[i + 1] : NULL;
    }
    g_gameSession.menu[0].count = count;
    g_gameSession.menu[0].m_ActiveList.head = count > 0 ? &g_players[0] : NULL;
    g_gameSession.menu[0].m_ActiveList.count = count;
}

void World_SetPlaced(const s32 *keys, const Shared_Placed *objects, int count) {
    Test_Check(count <= MAX_PLACED, "placed fixture fits");
    memset(&s_placed, 0, sizeof s_placed);
    s_placed.sections = 2;
    s_placed.offsets[0] = (u32)offsetof(PlacedPack, keys);
    s_placed.offsets[1] = (u32)offsetof(PlacedPack, list);
    s_placed.size = sizeof s_placed;
    s_placed.keys.count = count;
    s_placed.list.count = count;
    memcpy(s_placed.keys.keys, keys, (size_t)count * sizeof *keys);
    memcpy(s_placed.list.objects, objects, (size_t)count * sizeof *objects);
    g_world.placedObjectTable = &s_placed;
}

void *Floor_Of(const CVector3 *position) {
    return &s_floors[position->x < 0.0f ? 0 : 1];
}

uint64_t Digest_Bytes(uint64_t digest, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++) {
        digest = (digest ^ bytes[i]) * UINT64_C(0x100000001b3);
    }
    return digest;
}

/* The linker's --wrap sends the game's calls of a symbol to __wrap_ plus its name. The label gives
 * each function that name without declaring a reserved identifier. */
#define WRAPS(symbol) __asm__("__wrap_" #symbol)

void releaseHandles(SharedPlayer *player) WRAPS(Player_ReleaseObjectHandles);
void releaseHandles(SharedPlayer *) {
    g_recorder.released++;
}

/* No wall stands in this level. */
s32 sweep(void *actor, CVector3 from, CVector3 to, void *settings) WRAPS(CCollision_SweepPoint);
s32 sweep(void *, CVector3, CVector3, void *) {
    return 0;
}

void setProfileMode(void *profile, s32 mode) WRAPS(Control_SetProfileMode);
void setProfileMode(void *, s32) {}

void *findFloor(Shared_World *world, CVector3 *position) WRAPS(Scene_FindFloorPolygon);
void *findFloor(Shared_World *, CVector3 *position) {
    return Floor_Of(position);
}

void *sectionRecord(void *world, s32 id) WRAPS(Scene_GetModelSectionTwoRecord);
void *sectionRecord(void *, s32 id) {
    return &s_section[(u32)id & 7U];
}

void startHud(SharedPlayer *player) WRAPS(Player_InitActorHudState);
void startHud(SharedPlayer *) {
    g_recorder.hudStarted++;
}

s32 nearestPoint(void *graph, CVector3 *point) WRAPS(Portal_FindNearestPointIndex);
s32 nearestPoint(void *, CVector3 *point) {
    return (s32)point->x;
}

void loadLevel(void *world, s32 level, s32 allow) WRAPS(Scene_LoadLevelResources);
void loadLevel(void *, s32 level, s32 allow) {
    g_recorder.loads++;
    g_recorder.loadLevel = level;
    g_recorder.loadAllow = allow;
}

uint32_t soundFlat(uint32_t cue) WRAPS(G_SoundFlat);
uint32_t soundFlat(uint32_t cue) {
    g_recorder.sounds++;
    g_recorder.lastSound = (int)cue;
    return 1;
}

void refreshCamera(void) WRAPS(Track_RequestCameraRefresh);
void refreshCamera(void) {
    g_recorder.cameraRefreshes++;
}

s32 requestTrack(s32 key) WRAPS(Track_RequestTrackByKey);
s32 requestTrack(s32 key) {
    g_recorder.trackKey = key;
    return 0;
}

s32 requestState(LevelActor *actor, void *controller, s32 action) WRAPS(Actor_RequestActorState);
s32 requestState(LevelActor *actor, void *, s32 action) {
    Test_Check(g_recorder.states < LOG_LIMIT, "state log fits");
    g_recorder.stateTrigger[g_recorder.states] =
        g_triggerActors != NULL ? (int)(actor - g_triggerActors) : -1;
    g_recorder.stateMode[g_recorder.states] = action;
    g_recorder.states++;
    return 1;
}

f32 baseOffset(void *actor) WRAPS(InstHdr_GetActorBaseOffset);
f32 baseOffset(void *) {
    return 0.0f;
}

f32 actorHeight(LevelActor *actor) WRAPS(Gobjinst_GetActorHeight);
f32 actorHeight(LevelActor *) {
    return 10.0f;
}

void *actorDefinition(void *world, s32 index) WRAPS(Scene_GetActorDefinition);
void *actorDefinition(void *, s32) {
    return &g_geometry;
}

/* The first request of an attachment dispatch is the model block, the second its attachment table.
 */
void *requestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner,
                      void *tag, const char *spare, u32 direct) WRAPS(Cache_RequestResource);
void *requestResource(s32, u32, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    static void *block;
    block = (g_recorder.requests++ % 2) == 0 ? g_attachmentModel : g_attachmentTable;
    return (void *)&block;
}

void unlockResource(void *context, void *resource) WRAPS(Cache_UnlockResource);
void unlockResource(void *, void *) {
    g_recorder.unlocks++;
}

/* The style is a record of two s32 words, passed in one register. */
void contactEffect(void *target, void *source, s32 effect, s32 delay, CVector3 position, u64 style)
    WRAPS(Events_DeliverContactEffect);
void contactEffect(void *, void *, s32 effect, s32, CVector3 position, u64) {
    Test_Check(g_recorder.effects < LOG_LIMIT, "effect log fits");
    g_recorder.effectType[g_recorder.effects] = effect;
    g_recorder.effectX[g_recorder.effects] = position.x;
    g_recorder.effects++;
}

void initHealth(SharedPlayer *player) WRAPS(Playerai_InitializePlayerHealth);
void initHealth(SharedPlayer *player) {
    g_recorder.healthInits++;
    player->health = 25600;
}

void resetWeapons(SharedPlayer *player) WRAPS(Player_ResetPlayerWeapons);
void resetWeapons(SharedPlayer *) {
    g_recorder.weaponResets++;
}

void resetNavigation(AiController *controller) WRAPS(Nav_ResetPlayerState);
void resetNavigation(AiController *controller) {
    g_recorder.navResets++;
    controller->current = -1;
}

void initPad(void *input, void *attributes) WRAPS(ContPad_InitControllerInput);
void initPad(void *, void *) {}

f32 ownerHeight(SharedPlayer *player) WRAPS(Playerai_GetObjectOwnerHeight);
f32 ownerHeight(SharedPlayer *) {
    return 64.0f;
}

s32 setPlayerState(SharedPlayer *player, void *context, s32 state) WRAPS(Player_SetPlayerState);
s32 setPlayerState(SharedPlayer *, void *, s32) {
    return 1;
}
