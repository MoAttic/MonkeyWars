#include "include_asm.h"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "TYPES.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "stddef.h"
#include "MENU/PAK/PROFILE_SAVE_BLOCKS.H"
#include "RESMGR/X_PLUS.H"

/* 80405DC0_15.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_GAMESLOT.H"
extern char *g_pakLegacySnapshotGameNames[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakCompanyCodes[];
#else
#line 18
extern char *g_pakCompanyCodes[];
#endif

s32 Timer_MatchesGameIdentity(char *code, char *name) {
    Shared_Game *settings;
    if (XPlus_StringLength((u8 *)name) == 4 && XPlus_StringLength((u8 *)code) == 2) {
        settings = &g_gameSettings;
        if (XPlus_CompareStrings(name, g_pakLegacySnapshotGameNames[settings->language]) == 0 &&
#if __SIZEOF_POINTER__ > 4
            XPlus_CompareStrings(code, GUEST_GET(g_pakCompanyCodes[settings->language], char *)) == 0) {
#else
#line 25
            XPlus_CompareStrings(code, g_pakCompanyCodes[settings->language]) == 0) {
#endif
            return 1;
        }
    }
    return 0;
}
#endif

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
/* Reports whether the two-character code code and the four-character name name are the pair g_pakCompanyCodeFixed and g_pakLegacySnapshotGameNameFixed, measuring them with XPlus_StringLength and comparing them with XPlus_CompareStrings; returns one on a match and zero otherwise. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakLegacySnapshotGameNameFixed;
#else
#line 36
extern char *g_pakLegacySnapshotGameNameFixed;
#endif

extern s32 XPlus_StringLength(u8 *);

s32 Timer_MatchesGameIdentity(char *code, char *name) {
    if (XPlus_StringLength((u8 *)name) == 4 && XPlus_StringLength((u8 *)code) == 2 &&
#if __SIZEOF_POINTER__ > 4
        XPlus_CompareStrings(name, GUEST_GET(g_pakLegacySnapshotGameNameFixed, char *)) == 0 && XPlus_CompareStrings(code, GUEST_GET(g_pakCompanyCodeFixed, unsigned char *)) == 0) {
#else
#line 42
        XPlus_CompareStrings(name, g_pakLegacySnapshotGameNameFixed) == 0 && XPlus_CompareStrings(code, g_pakCompanyCodeFixed) == 0) {
#endif
        return 1;
    }
    return 0;
}
#endif

/* 80405DC0_16.CPP */
extern void Cache_ReleaseResource(void *cache, void *resource);

extern s32 g_worldSnapshotNoteBytes;

extern void Cache_DrainAndCompactResources(s32 a);

extern void **Cache_AllocateResource(s32, s32, s32, char *);

/* Releases the two active resources and clears their associated state. */

 /* extern */

 /* extern */

extern GUEST_FIELD(void *) g_controllerPakSnapshotPayload;

/* Saves the settings the object at offset 0x5D8 of an owner holds into the block g_pakControllerRecord: the
   flag byte, the four halfwords, three cleared bytes after the flag and the eight bytes at 0x84. */

extern struct Saved g_pakControllerRecord;

s32 Timer_GetSaveBlockByteCount(s32 block) {
    return block ? block << 8 : g_worldSnapshotNoteBytes + sizeof(SaveSnapshot);
}

void Timer_SetSaveTrailerValue(s32 offset, s32 value) {
    GUEST_PTR(g_worldSnapshotNoteBytes + offset, struct PlayerPakTimerView *)->trailerValue = value;
}

/* Returns the last word of a self-sized block: the first word holds the block's byte length and
   the result is the word just before that many bytes from the start. */
s32 Timer_GetSaveTrailerValue(s32 *block) {
#if __SIZEOF_POINTER__ > 4
    return (GUEST_PTR((block[0] + GUEST_WORD(s32, block)), struct AnimationEventMaskView *))[-1].value;
#else
#line 87
    return ((struct AnimationEventMaskView *) (block[0] + (s32) block))[-1].value;
#endif
#line 88
}

void Timer_AllocateSaveBlock(void ***handle, void **data, s32 units) {
    void **block;
    void *first;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(*(N64cGuestPtr *)handle, void *) != 0) {
        Cache_DrainAndCompactResources(0);
        Cache_ReleaseResource(0, GUEST_GET(*(N64cGuestPtr *)handle, void *));
    }
#else
    if (*handle != 0) {
        Cache_DrainAndCompactResources(0);
        Cache_ReleaseResource(0, *handle);
    }
#endif
    if (units != 0) {
        units <<= 8;
    } else {
        units = g_worldSnapshotNoteBytes + sizeof(SaveSnapshot);
#line 102
    }
    block = Cache_AllocateResource(0, units, 51, g_pakSingleSaveBlockName);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(*(N64cGuestPtr *)handle, block);
    first = GUEST_GET(*(N64cGuestPtr *)block, void *);
    GUEST_SET(*(N64cGuestPtr *)data, first);
#else
    *handle = block;
    first = *block;
    *data = first;
#endif
    XPlus_FillMemory(first, 0, units);
}

void Timer_ReleaseSaveBlocks(void) {
#if __SIZEOF_POINTER__ > 4
    if ((GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) || (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0)) {
#else
#line 111
    if ((g_pakSnapshotResourceHandle != 0) || (g_pakLoadedNoteResourceHandle != 0)) {
#endif
        Cache_DrainAndCompactResources(0);
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) {
#else
#line 114
    if (g_pakSnapshotResourceHandle != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(0, GUEST_GET(g_pakSnapshotResourceHandle, void *));
#else
#line 115
        Cache_ReleaseResource(0, g_pakSnapshotResourceHandle);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) {
#else
#line 117
    if (g_pakLoadedNoteResourceHandle != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 118
        Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSnapshotResourceHandle, 0);
#else
#line 120
    g_pakSnapshotResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakLoadedNoteResourceHandle, 0);
#else
#line 121
    g_pakLoadedNoteResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSaveSnapshot, 0);
#else
#line 122
    g_pakSaveSnapshot = 0;
#endif
    g_controllerPakSnapshotPayload = 0;
}

void Timer_CapturePlayerProfile(struct PlayerSavedProfileOwner *owner) {
#if __SIZEOF_POINTER__ > 4
    struct PakStatusProfile *settings = GUEST_GET(owner->settings, struct PakStatusProfile *);
#else
#line 127
    struct PakStatusProfile *settings = owner->settings;
#endif
#line 128
    s32 i;

    g_pakControllerRecord.flag = settings->flags;
    g_pakControllerRecord.values[0] = settings->words[0];
    g_pakControllerRecord.values[1] = settings->words[1];
    g_pakControllerRecord.values[2] = settings->words[2];
    g_pakControllerRecord.values[3] = settings->words[3];
    g_pakControllerRecord.pad[0] = 0;
    g_pakControllerRecord.pad[1] = 0;
    g_pakControllerRecord.pad[2] = 0;
    for (i = 0; i < 8; i++) {
        g_pakControllerRecord.bytes[i] = settings->name[i];
    }
}
