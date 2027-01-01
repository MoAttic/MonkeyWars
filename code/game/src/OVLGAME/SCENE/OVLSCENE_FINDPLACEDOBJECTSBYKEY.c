#include <string.h>
#include <stddef.h>
#include "OVLGAME/SCENE/OVLSCENE_FINDPLACEDOBJECTSBYKEY.H"
extern void Cache_ReleaseResource(void *, void *);
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/WORLD.H"
#include "COMMON/OBJB.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "MENU/ITEMS/SCENE/SELECTION_PREVIEW_OPERATIONS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "PORT/GAME_FAIL.H"
#include "SYSTEM/DEFS.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/LEVEL_SECTIONS.H"

/* Loads the preview resource into the sound buffer when idle. */


extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern char g_gamePersistentData[];
extern u64 g_sceneCollisionStorage[0x5000 / 8];
extern int Control_IsSnapshotActive(void);

void Scene_LoadPreviewBufferB(Shared_World *state) {
    (void)state;
 void **resource;
 s32 size;
 if(Control_IsSnapshotActive()==0) {
  resource=(void **)Cache_RequestResource(0,(u32)Cache_SectionKey(Cache_RootSections(), 7),(u32)Cache_SectionKey(Cache_RootSections(), 7),(u32)Cache_SectionSize(Cache_RootSections(), 7),0,0,(void *)CResource_UnpackRequest,g_gamePersistentData,1);
  if(resource==0)G_Fatal("the persistent data at %#x of %d bytes did not load",(unsigned)Cache_SectionKey(Cache_RootSections(), 7),(int)Cache_SectionSize(Cache_RootSections(), 7));
  /* The section may be shorter than the buffer: the rest of the buffer is zero. */
  size=Cache_SectionSize(Cache_RootSections(), 7);
  if(size<0 || (size_t)size>sizeof g_sceneCollisionStorage)size=(s32)sizeof g_sceneCollisionStorage;
  memcpy(g_sceneCollisionStorage,((const void *)(*resource)),(size_t)size);
  memset((u8 *)g_sceneCollisionStorage+size,0,sizeof g_sceneCollisionStorage-(size_t)size);
#line 30
  Cache_ReleaseResource(0,(void *)resource);
 }
}

/* Resets part of a large state block: sets its word at offset 0x1B410 to 2 and clears the words
   at 0x1B414 to 0x1B41C and 0x1B434 to 0x1B440. */
void Scene_ResetSelectionState(char *state) {
    ((Shared_World *)(void *)state)->selectionState = 2;
    ((Shared_World *)(void *)state)->frozen = 0;
    ((Shared_World *)(void *)state)->selectionTimer = 0;
    ((Shared_World *)(void *)state)->selectionFlags = 0;
    ((Shared_World *)(void *)state)->selectionValues[0] = 0;
    ((Shared_World *)(void *)state)->selectionValues[1] = 0;
    ((Shared_World *)(void *)state)->selectionValues[2] = 0;
    ((Shared_World *)(void *)state)->selectionValues[3] = 0;
}

/* Copies up to max of a track's placed objects whose key matches into out: finds the key's index range in the track's sorted key table through Defs_FindSortedGroupRange, queues each object in that range of the given kind (any kind for -1) on a local list through List_InitializeIntrusive and List_PrependIntrusive, then takes them back off through List_CountIntrusiveNodes and List_RemoveIntrusive, copying each 20-byte object, and returns how many were copied. */









/* One key matches at most this many candidates. Later ones in the key's range are not considered. */
enum { PLACED_MATCH_LIMIT = 64 };

/* The stored count of a placed object table, cut to what its key section (0) and its object section (1) both hold.
   A pack table is the section count N, N offsets from the table start and the total size. */
static s32 placed_count(const void *table, const s32 *keys) {
    const u32 *words = table;
    u32 keyBytes;
    u32 objectBytes;
    s32 count;

    if (words == NULL) {
        return keys[1];
    }
    keyBytes = words[2] > words[1] ? words[2] - words[1] : 0;
    objectBytes = words[3] > words[2] ? words[3] - words[2] : 0;
    if (keyBytes < 8 || objectBytes < 8) {
        return 0;
    }
    count = keys[1];
    if (count < 0) {
        return 0;
    }
    if ((u32)count > (keyBytes - 8) / sizeof(s32)) {
        count = (s32)((keyBytes - 8) / sizeof(s32));
    }
    if ((u32)count > (objectBytes - 8) / sizeof(Shared_Placed)) {
        count = (s32)((objectBytes - 8) / sizeof(Shared_Placed));
    }
    return count;
}

s32 Scene_FindPlacedObjectsByKey(void *world, s32 kind, s32 key, Shared_Placed *out, s32 max) {
    Shared_World *track = world;
    ListRec list;
    Node_Items_FindPlacedObjectsByKey nodes[PLACED_MATCH_LIMIT];
    s32 first;
    s32 last;
    s32 found;
    s32 *keys;
    s32 *objectTable;
    Shared_Placed *objects;
    Node_Items_FindPlacedObjectsByKey *node;
    s32 i;
    s32 match;
    s32 count;

    found = 0;
    keys = GetPackSection(((void *)(track->placedObjectTable)), 0);
    count = placed_count((const void *)(track->placedObjectTable), keys);
#line 87
    keys += 2;
    objectTable = GetPackSection(((void *)(track->placedObjectTable)), 1);
#line 89
    objects = (Shared_Placed *)(objectTable + 2);
    if (Defs_FindSortedGroupRange((u32 *)keys, count, (u32)key, &first, &last) != 0) {
        List_InitializeIntrusive(&list, offsetof(Node_Items_FindPlacedObjectsByKey, previous),
                                 offsetof(Node_Items_FindPlacedObjectsByKey, next));
        node = nodes;
        for (i = first; i <= last && node < nodes + PLACED_MATCH_LIMIT; i++) {
            match = 1;
            if (kind != -1) {
                match = objects[i].kind == kind;
            }
            if (match) {
                node->index = i;
                List_PrependIntrusive(&list, node);
                node++;
            }
        }
        for (; max > 0; max--) {
            if (list.count == 0) {
                return found;
            }
            node = (Node_Items_FindPlacedObjectsByKey *)List_CountIntrusiveNodes(&list);
            out[found++] = objects[node->index];
            List_RemoveIntrusive(&list, node);
        }
    }
    return found;
}

/* GetPackSection sections of Shared_World.placedObjectTable: 0 holds one key per placed object,
   1 the placed objects in the same order. */
typedef struct PlacedObjectKeys {
    s32 tag;
    s32 count;
    s32 keys[];
} PlacedObjectKeys;
typedef struct PlacedObjectList {
    s32 tag;
    s32 count;
    Shared_Placed objects[];
} PlacedObjectList;
/* PlacedObjectKeys is tag (4) + count (4), then s32 keys. PlacedObjectList is tag (4) + count (4), then
   Shared_Placed records (pos 12 + heading 4 + kind 2 + pad 2 = 20). */
_Static_assert(sizeof(PlacedObjectKeys) == 8, "placed object key section record");
_Static_assert(__builtin_offsetof(PlacedObjectKeys, keys) == 8, "placed object key section record");
_Static_assert(sizeof(PlacedObjectList) == 8, "placed object section record");
_Static_assert(__builtin_offsetof(PlacedObjectList, objects) == 8, "placed object section record");
extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);
/* Finds the placed object of the given kind nearest to position, copies it to out and returns its key; returns 0
   when none is found or the nearest is object 0 (index 0 doubles as "none"). */
s32 Scene_FindNearestPlacedObject(Shared_World *world, f32 *position, s32 kind, Shared_Placed *out) {
    s32 i;
    s32 nearest;
    PlacedObjectKeys *keys;
    PlacedObjectList *list;
    s32 *key;
    Shared_Placed *objects;
    s32 count;
    f32 distance;
    f32 nearestDistance;
    keys = GetPackSection(((void *)(world->placedObjectTable)), 0);
#line 142
    count = placed_count((const void *)(world->placedObjectTable), (const s32 *)keys);
    key = keys->keys;
    list = GetPackSection(((void *)(world->placedObjectTable)), 1);
#line 145
    nearestDistance = 3.4028235e+38f;
    objects = list->objects;
    nearest = 0;
    for (i = 0; i < count; i++) {
        if (objects[i].kind == kind) {
            distance = Graphu64_GetPointDistance(&objects[i].pos.x, position);
            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearest = i;
            }
        }
    }
    if (nearest != 0) {
        *out = objects[nearest];
    }
    if (nearest != 0) {
        return key[nearest];
    }
    return 0;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
