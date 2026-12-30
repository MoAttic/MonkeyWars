/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The line "new cheat enabled" shows after a level load only when the menu option bits changed since the round started. A
 * bot demo changes none, so its match start shows nothing, whatever the option bits and the settings flags hold. The real
 * round preview and the real level transition run. The level load and the message are recorded. */
#include <string.h>

#include "TYPES.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "test_check.h"

int Runner_BotPilot(void);
int Runner_BotPilot(void) { return 0; }

extern void Scene_InitPreview(Shared_World *world, s32 level);
extern void Scene_UpdateSelectionTransition(Shared_World *scene);

enum { LEVEL = 8, SETTINGS_FLAGS = 0x08004001, OPTION_BIT = 0x40 };

struct Shared_Game g_gameSettings;
GameSession g_gameSession;
float g_frameElapsedTime = 1000.0f;

/* The crowd units name this world, the floor and its height. No match here is crowded. */
Shared_World g_world;
void *Scene_FindFloorPolygon(Shared_World *scene, CVector3 *position) {
    (void)scene, (void)position;
    return nullptr;
}
/* A level without a navigation graph. */
struct CNavData_t g_navigationGraph;

static Shared_World world;
static int loads, notices, in_match;
static s32 unlock_on_load;

/** A replay is up, so the round preview reads no saved data. The pack calls below are linked and never made. */
s32 Control_IsSnapshotActive(void) {
    return 1;
}
const char g_loadSavePersistentData[26];
u64 g_worldSnapshotNoteData[22528 / 8];
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}
const CacheSectionSet *Cache_RootSections(void) {
    G_Fatal("the preview read the pack");
}
s32 Cache_SectionKey(const CacheSectionSet *set, s32 index) {
    (void)set;
    (void)index;
    G_Fatal("the preview read the pack");
}
s32 Cache_SectionSize(const CacheSectionSet *set, s32 index) {
    (void)set;
    (void)index;
    G_Fatal("the preview read the pack");
}
void *Cache_RequestResource(s32, u32, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    G_Fatal("the preview read the pack");
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
    G_Fatal("the preview read the pack");
}
void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *request) {
    (void)argument;
    (void)request;
    G_Fatal("the preview read the pack");
}
void Scene_LoadPreviewBufferB(Shared_World *scene) {
    (void)scene;
}
s32 IsModeThirteen(void) {
    return in_match;
}
s32 Scene_FindPlacedObjectsByKey(void *scene, s32 kind, s32 key, Shared_Placed *out, s32 max) {
    (void)scene;
    (void)kind;
    (void)key;
    (void)out;
    (void)max;
    return 0;
}
void Scene_LoadLevelResources(void *scene, s32 target, s32 allowTransition) {
    (void)allowTransition;
    Test_Check(scene == &world && target == LEVEL, "the chosen level loads");
    g_gameSettings.unlockedLevels = (s32)((u32)g_gameSettings.unlockedLevels | (u32)unlock_on_load);
    ++loads;
}
struct CCameraText_t *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size) {
    (void)owner;
    (void)pool;
    (void)size;
    Test_Check(!strcmp((const char *)text, "new cheat enabled"), "the notice is the cheat line");
    ++notices;
    return NULL;
}
void Track_RequestCameraRefresh(void) {
}
void Track_RequestTrackByKey(s32 key) {
    (void)key;
}

/** Loads the level of the round: the transition runs its timer to the end and loads on the next frame. */
static void load_level(void) {
    const int before = loads;
    world.frozen = 1;
    world.selectionValues[1] = LEVEL;
    for (int frame = 0; frame < 3 && loads == before; ++frame)
        Scene_UpdateSelectionTransition(&world);
    Test_Check(loads == before + 1, "the round loads its level once");
}

/** Starts a round and gives the notices its level load posts. */
static int start_round(u32 flags, s32 options, s32 unlocked) {
    memset(&world, 0, sizeof world);
    g_gameSettings.flags = flags;
    g_gameSettings.unlockedLevels = options;
    unlock_on_load = unlocked;
    notices = 0;
    Scene_InitPreview(&world, 0);
    load_level();
    return notices;
}

int main(void) {
    in_match = 1;
    Test_Check(start_round(0, 0, 0) == 0, "a fresh game starts its demo with no notice");
    Test_Check(start_round(SETTINGS_FLAGS, 0, 0) == 0, "the settings flags are no cheat");
    Test_Check(start_round(SETTINGS_FLAGS, -1, 0) == 0, "options opened before the round show no notice");
    Test_Check(start_round(SETTINGS_FLAGS, 0, OPTION_BIT) == 1, "an option opened by the load shows the notice");
    unlock_on_load = 0;
    load_level();
    Test_Check(notices == 1, "the next load of the round does not repeat it");
    in_match = 0;
    Test_Check(start_round(SETTINGS_FLAGS, 0, OPTION_BIT) == 0, "no notice shows outside a match");
    puts("option_notice: ok");
    return 0;
}
