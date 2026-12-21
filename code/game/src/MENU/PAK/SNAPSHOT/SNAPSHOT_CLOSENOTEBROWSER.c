#include <stdint.h>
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

/* Releases the temporary profile buffers and opens the Controller Pak prompt for the selected player and channel. The
   German port prompts are chosen by the channel. Returns 1 when a prompt was opened or accepted, else 0. */

extern char g_playerMenuDialogTable[];
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#undef g_matchEndingTeamWheelClose
extern void * g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])

extern s32 g_pakUseScannedChannel;

extern void * g_controllerPakSnapshotPayload;

extern SharedPlayer *Playerai_FindPlayerByController(void *profiles, PakMenuSlot *slot);
extern void Cache_DrainAndCompactResources(s32 heap);
extern void Menu_OpenDialog(void *buffer, char *message, intptr_t player, intptr_t title, intptr_t channel);

static s32 controller_port(PakNoteBrowserContext *menu) {
    return (s32)((PakMenuSlot *)(menu->slot))->controllerPort;
}

/* Opens text for a player in the message list of its camera. */
static void open_player_dialog(SharedPlayer *target, char *text, s32 channel) {
    GameplayCamera *camera = (GameplayCamera *)((GameplayCamera *)(target->views5DC.view5DC_6.storage));
    Menu_OpenDialog((char *)&camera->messageList, text, ((intptr_t)(target)),
                    (intptr_t)((uintptr_t)(target->views5E8.view698_38.title)), channel);
}

static char *port_prompt(s32 channel) {
    switch (channel) {
    case 1:
        return g_pakPortOnePrompt_de;
    case 2:
        return g_pakPortTwoPrompt_de;
    case 3:
        return g_pakPortThreePrompt_de;
    default:
        return g_pakPortZeroPrompt_de;
    }
}

s32 Snapshot_CloseNoteBrowser(void *unused, PakNoteBrowserContext *menu) {
    void *snapshotHandle = ((void *)(g_pakSnapshotResourceHandle));
    void *noteHandle = ((void *)(g_pakLoadedNoteResourceHandle));
    s32 channel;
    SharedPlayer *target;

    (void)unused;
    if (snapshotHandle != 0 || noteHandle != 0) {
        Cache_DrainAndCompactResources(0);
    }
    if (snapshotHandle != 0) {
        Cache_ReleaseResource(0, snapshotHandle);
    }
    if (noteHandle != 0) {
        Cache_ReleaseResource(0, noteHandle);
    }
    ((g_pakSnapshotResourceHandle) = (0));
    ((g_pakLoadedNoteResourceHandle) = (0));
    ((g_pakSaveSnapshot) = (0));
    g_controllerPakSnapshotPayload = 0;
    g_pakCancelStateWord = 0;
    channel = g_pakUseScannedChannel != 0 ? g_introSelectedItem : controller_port(menu);
    if (g_pakUseScannedChannel != 0) {
        g_pakRecheckRequested = 0;
        g_pakRequestLatched = 0;
        g_pakUsable = 1;
        g_pakProbeRequested = 0;
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakDialogPromptScannedChannel, 0, (intptr_t)((uintptr_t)(menu->slot)), 0);
        return 1;
    }
    if (g_pakProfileLoadMode_de != 0) {
        if (g_pakProfileLoadActive != 0) {
            g_pakMenuPromptAccepted = 1;
            target = Playerai_FindPlayerByController(g_playerViewRenderContext, ((PakMenuSlot *)(menu->slot)));
            open_player_dialog(target, g_playerMenuDialogTable, channel);
            return 1;
        }
        if (g_pakSaveMenuActiveDe != 0) {
            g_pakMenuPromptAccepted = 1;
            channel = controller_port(menu);
            open_player_dialog(((SharedPlayer *)(menu->player)), port_prompt(channel), channel);
            return 1;
        }
    } else {
        target = Playerai_FindPlayerByController(g_playerViewRenderContext, ((PakMenuSlot *)(menu->slot)));
        if (g_pakProfileLoadActive != 0) {
            g_pakMenuPromptAccepted = 1;
            Menu_OpenDialog(&((Shared_MenuData *)g_playerViewRenderContext)->dialogOwner,
                            g_controllerPakNotReadyDialogResource, ((intptr_t)(target)),
                            (intptr_t)((uintptr_t)(target->views5E8.view698_38.title)), channel);
            return 1;
        }
        if (g_pakSaveMenuActiveDe != 0) {
            g_pakMenuPromptAccepted = 1;
            return 1;
        }
    }
    return 0;
}
