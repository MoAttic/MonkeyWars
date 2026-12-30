/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The preview buffers of a scene: both loads copy their whole buffer and let the resource go, a
 * running snapshot loads nothing, and a resource that did not load stops the game. The real units
 * run. */
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "hostile_pack.h"

#include <limits.h>

extern void Scene_InitPreview(Shared_World *world, s32 level);
extern void Scene_ResetSelectionState(char *state);
extern char g_worldSnapshotNoteData[];
extern char g_sceneCollisionStorage[];

enum { NOTE_BYTES = 22528, COLLISION_BYTES = 0x5000 };

Shared_Game g_gameSettings;

/* The crowd units name this world, the floor and its height. No match here is crowded. */
Shared_World g_world;
void *Scene_FindFloorPolygon(Shared_World *scene, CVector3 *position) {
    (void)scene;
    (void)position;
    return NULL;
}
f32 Region_GetPolygonHeight(void *polygon, f32 x, f32 z) {
    (void)polygon;
    (void)x;
    (void)z;
    return 0.0f;
}

static Shared_World world;
static unsigned char note[NOTE_BYTES], collision[COLLISION_BYTES];
static void *held;
static int snapshot, missing, requests, releases;

int Control_IsSnapshotActive(void) {
    return snapshot;
}
const void *Cache_RootSections(void) {
    return NULL;
}
s32 Cache_SectionKey(const void *set, s32 index) {
    (void)set;
    return index;
}
s32 Cache_SectionSize(const void *set, s32 index) {
    (void)set;
    return index == 6 ? NOTE_BYTES : COLLISION_BYTES;
}
void *Cache_RequestResource(s32, u32 key, u32, u32 size, u32, uintptr_t, void *, const char *,
                            u32) {
    Test_Check(size == (key == 6 ? NOTE_BYTES : COLLISION_BYTES), "the section size is asked for");
    requests++;
    if (missing == (int)key) {
        return NULL;
    }
    held = key == 6 ? (void *)note : (void *)collision;
    return (void *)&held;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    Test_Check(resource == (void *)&held, "the loaded resource is released");
    releases++;
}
void CResource_UnpackRequest(uintptr_t argument, void *request) {
    (void)argument;
    (void)request;
}

int main(void) {
    static const s32 unlocked[] = {0, -1, INT_MAX, INT_MIN};
    for (int i = 0; i < 37; i++) {
        memset(note, i + 1, sizeof note);
        memset(collision, i + 2, sizeof collision);
        g_gameSettings.unlockedLevels = unlocked[i % 4];
        Scene_InitPreview(&world, INT_MIN);
        Test_Check(memcmp(g_worldSnapshotNoteData, note, sizeof note) == 0 &&
                       memcmp(g_sceneCollisionStorage, collision, sizeof collision) == 0,
                   "each load copies its whole buffer");
        Test_Check(world.previewState == 0 && world.previewTimer == 21 &&
                       world.previewStart == unlocked[i % 4],
                   "the preview starts over");
    }
    Test_Check(requests == 74 && releases == 74, "every resource is released");

    snapshot = 1;
    Scene_InitPreview(&world, 0);
    Test_Check(requests == 74, "a snapshot loads nothing");
    snapshot = 0;

    missing = 6;
    HOSTILE_EXPECT_FATAL(Scene_InitPreview(&world, 0), "missing note data stops the game");
    missing = 7;
    HOSTILE_EXPECT_FATAL(Scene_InitPreview(&world, 0), "missing collision data stops the game");

    memset(&world, 0xFF, sizeof world);
    Scene_ResetSelectionState((char *)&world);
    Test_Check(world.selectionState == 2 && world.frozen == 0 && world.selectionTimer == 0 &&
                   world.selectionFlags == 0 && world.selectionValues[0] == 0 &&
                   world.selectionValues[3] == 0,
               "the selection state is cleared");
    (void)puts("preview: ok");
    return 0;
}
