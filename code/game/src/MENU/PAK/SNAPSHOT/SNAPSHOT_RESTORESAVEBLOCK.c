#include "PORT/STORAGE_VIEW.H"
#include "COMMON/WORLD.H"
#include "include_asm.h"
#include "COMMON/MENURECAT24.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"

#include "COMMON/MENURECAT24.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"

/* Reloads a saved controller-pak block when Snapshot_CheckStatusPrompt reports no problem for the selected
   channel: with g_pakAlternateOptionEnabled set it loads the block g_controllerPakSnapshotPayload points to onto the player found at
   g_playerViewRenderContext - the 0x18 Block70 into the player's 0x5E0 block, the 352 words at 0x88 into the option
   block g_gameSettings plus the word at its 0x580 (keeping the byte g_frontendSavedVideoModeIndex there), the four floats at
   0x8 (the game clock) into g_matchRoundCounters, g_controllerPakPreviewSeconds, g_controllerPakPreviewMinutes and g_controllerPakPreviewHours, the word at g_world_AchieveUpdateresultsscreen+0x44 as a byte
   count for the block at 0x60C copied into g_worldSnapshotNoteData - then shows the g_pakRestoreBlockPromptText prompt through
   Menu_OpenDialog; otherwise it retries Note_DeleteNote on note g_controllerPakOverwriteNoteIndex and shows the
   g_pakNoteDeleteSucceededDialogResource/g_pakNoteDeleteFailedDialogResource result. Pak_ConfirmPendingOperation's state 4 flow with the load path added; returns 1. */

/* The persistent options block: the first 0x584 bytes of Shared_Game (g_gameSettings). */
typedef struct PakSavedOptions {
    s32 words[353];
} PakSavedOptions;

struct PakSaveBlock {
    char pad0[0x8];
    f32 ticks; /* the saved game clock, restored into g_gameSettings.counters */
    f32 seconds;
    f32 minutes;
    f32 hours;
    Block70 block18;
    PakSavedOptions options;
    u8 notes[4096];
};

#if __SIZEOF_POINTER__ > 4
struct PakSaveOwner {
    char pad0[0x5E0];
    Block70 block;
    char pad650[0x698 - 0x650];
    N64cGuestPtr slot698;
};
#else
#line 36
struct PakSaveOwner {
    char pad0[0x5E0];
    Block70 block;
    char pad650[0x698 - 0x650];
    void *slot698;
};
#endif

extern s32 g_pakUseScannedChannel;
extern s32 g_pakAlternateOptionEnabled;
extern char g_pakRestoreBlockPromptText[];
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])
extern struct GameState g_gameStateBlock;
#define g_gameStateBlock STORAGE_VIEW(g_gameStateBlock, s32 [])
extern s32 g_persistedOptionUnlockFlags;
extern u8 g_frontendSavedVideoModeIndex[]; /* g_gameSettings+0x580, kept across the options reload */
/* The ROM stores the clock's seconds/minutes/hours through three separate objects (no shared base
   register, each store ordered after the block load), not through g_gameSettings.counters. */
extern f32 g_controllerPakPreviewSeconds[];
extern f32 g_controllerPakPreviewMinutes[];
extern f32 g_controllerPakPreviewHours[];
extern u8 g_worldSnapshotNoteData[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_controllerPakSnapshotPayload;
#else
#line 57
extern struct PakSaveBlock *g_controllerPakSnapshotPayload;
#endif

extern s32 Snapshot_CheckStatusPrompt(PakPromptContext *menu, s32 ch, s32 quiet);
extern s32 Note_DeleteNote(s32 ch, s32 index);
extern struct PakSaveOwner *Playerai_FindPlayerByController(char *profiles, PakMenuSlot *slot);
extern void Menu_OpenDialog(void *owner, char *message, int player, int slot, int title);

extern unsigned char g_menuOptionAvailabilityFlags[];
#define g_menuOptionAvailabilityFlags STORAGE_VIEW(g_menuOptionAvailabilityFlags, s32) /* MIXED Snapshot_RestoreSaveBlock */
s32 Snapshot_RestoreSaveBlock(void *unused, PakPromptContext *menu) {
    struct PakSaveOwner *owner;
    s32 channel;
    Shared_World *world;
    u8 kept;
    u8 *src;
    u8 *dst;
    s32 i;

    if (g_pakUseScannedChannel != 0) {
        channel = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        channel = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 77
        channel = menu->slot->controllerPort;
#endif
#line 78
    }
    if (Snapshot_CheckStatusPrompt(menu, channel, 0) != 0) {
        g_pakMenuPromptAccepted = 1;
        return 1;
    }
    if (g_pakAlternateOptionEnabled != 0) {
#if __SIZEOF_POINTER__ > 4
        owner = Playerai_FindPlayerByController(g_playerViewRenderContext, GUEST_GET(menu->slot, PakMenuSlot *));
#else
#line 84
        owner = Playerai_FindPlayerByController(g_playerViewRenderContext, menu->slot);
#endif
#line 85
        world = &g_world;
        kept = g_frontendSavedVideoModeIndex[0];
#if __SIZEOF_POINTER__ > 4
        owner->block = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->block18;
#else
#line 87
        owner->block = g_controllerPakSnapshotPayload->block18;
#endif
#if __SIZEOF_POINTER__ > 4
        *(PakSavedOptions *)&g_gameSettings = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->options;
#else
#line 88
        *(PakSavedOptions *)&g_gameSettings = g_controllerPakSnapshotPayload->options;
#endif
#if __SIZEOF_POINTER__ > 4
        g_gameSettings.counters.m_GameTimeFifteenth = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->ticks;
#else
#line 89
        g_gameSettings.counters.m_GameTimeFifteenth = g_controllerPakSnapshotPayload->ticks;
#endif
#if __SIZEOF_POINTER__ > 4
        g_controllerPakPreviewSeconds[0] = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->seconds;
#else
#line 90
        g_controllerPakPreviewSeconds[0] = g_controllerPakSnapshotPayload->seconds;
#endif
#if __SIZEOF_POINTER__ > 4
        g_controllerPakPreviewMinutes[0] = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->minutes;
#else
#line 91
        g_controllerPakPreviewMinutes[0] = g_controllerPakSnapshotPayload->minutes;
#endif
#if __SIZEOF_POINTER__ > 4
        g_controllerPakPreviewHours[0] = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->hours;
#else
#line 92
        g_controllerPakPreviewHours[0] = g_controllerPakSnapshotPayload->hours;
#endif
        g_persistedOptionUnlockFlags = g_menuOptionAvailabilityFlags;
        g_frontendSavedVideoModeIndex[0] = kept;
#if __SIZEOF_POINTER__ > 4
        src = GUEST_GET(g_controllerPakSnapshotPayload, struct PakSaveBlock *)->notes;
#else
#line 95
        src = g_controllerPakSnapshotPayload->notes;
#endif
        dst = g_worldSnapshotNoteData;
        for (i = 0; i < world->noteCount; i++) {
            *dst++ = *src++;
        }
        g_gameStateBlock[0] = 0;
        g_gameStateBlock[1] = 0;
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(&g_gameStateBlock[362], g_pakRestoreBlockPromptText, GUEST_WORD(int, owner), GUEST_GET_WORD(owner->slot698), 0);
#else
#line 102
        Menu_OpenDialog(&g_gameStateBlock[362], g_pakRestoreBlockPromptText, GUEST_WORD(int, owner), GUEST_WORD(int, owner->slot698), 0);
#endif
    } else if (Note_DeleteNote(channel, g_controllerPakOverwriteNoteIndex) == 0) {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_GET_WORD(menu->prompt));
#else
#line 104
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
#endif
#line 105
    } else {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->slot), GUEST_GET_WORD(menu->prompt));
#else
#line 106
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
#endif
#line 107
    }
    return 1;
}

#if defined(VERSION_US) || defined(VERSION_US_REV1)
/* Writes the 11-character rank title for the score g_pakProfileRankScore into the end of the item's text:
   the title comes from the band the score falls in (below 50, 150, 300, 500, 800, 1300, 2000,
   3000, 4500, 6500 and 9999 and above), and the text position is the text length from
   Menu_CountLineChars minus 11; returns 0. */
#include "TYPES.H"



extern u16 g_pakProfileRankScore;

























struct LayeredText;
extern s32 Menu_CountLineChars(struct LayeredText *item);

s32 Snapshot_UpdateScoreTitle(PakNoteTextEntry *item) {
    char *title;
    u8 *dest;
    s32 i;
    s32 score;

    title = 0;
    score = g_pakProfileRankScore;
    if (g_pakProfileRankScore < 50) {
#if __SIZEOF_POINTER__ > 4
        title = GUEST_PTR(g_pakScoreBelow50Title, char *);
    } else if (score >= 50 && score < 150) {
        title = GUEST_PTR(g_pakScoreBelow150Title, char *);
    } else if (score >= 150 && score < 300) {
        title = GUEST_PTR(g_pakScoreBelow300Title, char *);
    } else if (score >= 300 && score < 500) {
        title = GUEST_PTR(g_pakScoreBelow500Title, char *);
    } else if (score >= 500 && score < 800) {
        title = GUEST_PTR(g_pakScoreBelow800Title, char *);
    } else if (score >= 800 && score < 1300) {
        title = GUEST_PTR(g_pakScoreBelow1300Title, char *);
    } else if (score >= 1300 && score < 2000) {
        title = GUEST_PTR(g_pakScoreBelow2000Title, char *);
    } else if (score >= 2000 && score < 3000) {
        title = GUEST_PTR(g_pakScoreBelow3000Title, char *);
    } else if (score >= 3000 && score < 4500) {
        title = GUEST_PTR(g_pakScoreBelow4500Title, char *);
    } else if (score >= 4500 && score < 6500) {
        title = GUEST_PTR(g_pakScoreBelow6500Title, char *);
    } else if (score >= 6500 && score < 9999) {
        title = GUEST_PTR(g_pakScoreBelow9999Title, char *);
    } else if (score >= 9999) {
        title = GUEST_PTR(g_pakScoreAtLeast9999Title, char *);
#else
#line 158
        title = GUEST_PTR(g_pakScoreBelow50Title, void *);
    } else if (score >= 50 && score < 150) {
        title = GUEST_PTR(g_pakScoreBelow150Title, void *);
    } else if (score >= 150 && score < 300) {
        title = GUEST_PTR(g_pakScoreBelow300Title, void *);
    } else if (score >= 300 && score < 500) {
        title = GUEST_PTR(g_pakScoreBelow500Title, void *);
    } else if (score >= 500 && score < 800) {
        title = GUEST_PTR(g_pakScoreBelow800Title, void *);
    } else if (score >= 800 && score < 1300) {
        title = GUEST_PTR(g_pakScoreBelow1300Title, void *);
    } else if (score >= 1300 && score < 2000) {
        title = GUEST_PTR(g_pakScoreBelow2000Title, void *);
    } else if (score >= 2000 && score < 3000) {
        title = GUEST_PTR(g_pakScoreBelow3000Title, void *);
    } else if (score >= 3000 && score < 4500) {
        title = GUEST_PTR(g_pakScoreBelow4500Title, void *);
    } else if (score >= 4500 && score < 6500) {
        title = GUEST_PTR(g_pakScoreBelow6500Title, void *);
    } else if (score >= 6500 && score < 9999) {
        title = GUEST_PTR(g_pakScoreBelow9999Title, void *);
    } else if (score >= 9999) {
        title = GUEST_PTR(g_pakScoreAtLeast9999Title, void *);
#endif
#line 181
    }
#if __SIZEOF_POINTER__ > 4
    dest = GUEST_GET(*GUEST_GET(item->text, N64cGuestPtr *), char *);
#else
#line 182
    dest = *item->text;
#endif
#line 183
    dest += Menu_CountLineChars((struct LayeredText *)item) - 11;
    if (title != 0) {
        for (i = 0; i < 11; i++) {
            *dest++ = *title++;
        }
    }
    return 0;
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_SNAPSHOT_SNAPSHOT_RESTORESAVEBLOCK_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_MENU_PAK_SNAPSHOT_SNAPSHOT_RESTORESAVEBLOCK_C.H"
#endif
#endif
/* end of guest layout checks */
