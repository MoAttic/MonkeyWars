#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PAK/SAVE_SNAPSHOT.H"
#include "COMMON/LONE/g_pakDialogPromptScannedChannel.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
#include "TYPES.H"
#include "MENU/PAK/SNAPSHOT_CLOSENOTEBROWSER.H"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Releases temporary profile buffers and opens the controller-pak prompt for the selected player and channel, labelling the port prompt by channel. */







extern char g_playerMenuDialogTable[];
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])




extern s32 g_pakUseScannedChannel;



extern GUEST_FIELD(void *) g_controllerPakSnapshotPayload;

extern SharedPlayer *Playerai_FindPlayerByController(void *profiles, PakMenuSlot *slot);
extern void Cache_DrainAndCompactResources(s32 heap);
extern void Menu_OpenDialog(void *buffer, char *message, int player, int title, s32 channel);

static inline void get_channel(PakNoteBrowserContext *menu, s32 *channel) {
    if (g_pakUseScannedChannel != 0) {
        *channel = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        *channel = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 43
        *channel = menu->slot->controllerPort;
#endif
#line 44
    }
}

s32 Snapshot_CloseNoteBrowser(void *unused, PakNoteBrowserContext *menu) {
    s32 channel;
    char *label;
    s8 port;
    SharedPlayer *target;
    SharedPlayer *player;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0 || GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) {
#else
#line 54
    if (g_pakSnapshotResourceHandle != 0 || g_pakLoadedNoteResourceHandle != 0) {
#endif
        Cache_DrainAndCompactResources(0);
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakSnapshotResourceHandle, void *) != 0) {
#else
#line 57
    if (g_pakSnapshotResourceHandle != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(0, GUEST_GET(g_pakSnapshotResourceHandle, void *));
#else
#line 58
        Cache_ReleaseResource(0, g_pakSnapshotResourceHandle);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *) != 0) {
#else
#line 60
    if (g_pakLoadedNoteResourceHandle != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(0, GUEST_GET(g_pakLoadedNoteResourceHandle, struct CacheResourceBlockView *));
#else
#line 61
        Cache_ReleaseResource(0, g_pakLoadedNoteResourceHandle);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSnapshotResourceHandle, 0);
#else
#line 63
    g_pakSnapshotResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakLoadedNoteResourceHandle, 0);
#else
#line 64
    g_pakLoadedNoteResourceHandle = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pakSaveSnapshot, 0);
#else
#line 65
    g_pakSaveSnapshot = 0;
#endif
    g_controllerPakSnapshotPayload = 0;
    g_pakCancelStateWord = 0;
    get_channel(menu, &channel);
    if (g_pakUseScannedChannel != 0) {
        g_pakRecheckRequested = 0;
        g_pakRequestLatched = 0;
        g_pakUsable = 1;
        g_pakProbeRequested = 0;
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogPromptScannedChannel, 0, GUEST_GET_WORD(menu->slot), 0);
#else
#line 74
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogPromptScannedChannel, 0, GUEST_WORD(int, (char *)menu->slot), 0);
#endif
#line 75
        return 1;
    }
    if (g_pakProfileLoadMode_de != 0) {
        if (g_pakProfileLoadActive != 0) {
            g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
            target = Playerai_FindPlayerByController(g_playerViewRenderContext, GUEST_GET(menu->slot, PakMenuSlot *));
#else
#line 80
            target = Playerai_FindPlayerByController(g_playerViewRenderContext, menu->slot);
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog((char *)&(GUEST_GET_CB(target->views5DC.view5DC_6.storage, GameplayCamera *))->messageList, g_playerMenuDialogTable, GUEST_WORD(int, target), GUEST_GET_WORD(target->views5E8.view698_38.title), channel);
#else
#line 81
            Menu_OpenDialog((char *)&((GameplayCamera *)target->views5DC.view5DC_6.storage)->messageList, g_playerMenuDialogTable, GUEST_WORD(int, target), GUEST_WORD(int, target->views5E8.view698_38.title), channel);
#endif
#line 82
            return 1;
        }
        if (g_pakSaveMenuActiveDe != 0) {
            g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
            port = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 86
            port = menu->slot->controllerPort;
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
            player = GUEST_GET(menu->player, SharedPlayer *);
#else
#line 87
            player = menu->player;
#endif
#line 88
            channel = port;
            target = player;
            switch (channel) {
            default:
            case 0:
                label = g_pakPortZeroPrompt_de;
                break;
            case 1:
                label = g_pakPortOnePrompt_de;
                break;
            case 2:
                label = g_pakPortTwoPrompt_de;
                break;
            case 3:
                label = g_pakPortThreePrompt_de;
                break;
            }
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog((char *)&(GUEST_GET_CB(target->views5DC.view5DC_6.storage, GameplayCamera *))->messageList, label, GUEST_WORD(int, target), GUEST_GET_WORD(target->views5E8.view698_38.title), channel);
#else
#line 105
            Menu_OpenDialog((char *)&((GameplayCamera *)target->views5DC.view5DC_6.storage)->messageList, label, GUEST_WORD(int, target), GUEST_WORD(int, target->views5E8.view698_38.title), channel);
#endif
#line 106
            return 1;
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        target = Playerai_FindPlayerByController(g_playerViewRenderContext, GUEST_GET(menu->slot, PakMenuSlot *));
#else
#line 109
        target = Playerai_FindPlayerByController(g_playerViewRenderContext, menu->slot);
#endif
#line 110
        if (g_pakProfileLoadActive != 0) {
            g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(&((Shared_MenuData *)g_playerViewRenderContext)->dialogOwner, g_controllerPakNotReadyDialogResource, GUEST_WORD(int, target), GUEST_GET_WORD(target->views5E8.view698_38.title), channel);
#else
#line 112
            Menu_OpenDialog(&((Shared_MenuData *)g_playerViewRenderContext)->dialogOwner, g_controllerPakNotReadyDialogResource, GUEST_WORD(int, target), GUEST_WORD(int, target->views5E8.view698_38.title), channel);
#endif
#line 113
            return 1;
        }
        if (g_pakSaveMenuActiveDe != 0) {
            g_pakMenuPromptAccepted = 1;
            return 1;
        }
    }
    return 0;
}
