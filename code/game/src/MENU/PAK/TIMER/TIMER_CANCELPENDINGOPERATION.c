#include <stdint.h>
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "COMMON/MENURECAT24.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/RECORDRECAT1C.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
#include "COMMON/FRONTEND_RESOURCE_LOAD_STATE.H"
#include "stddef.h"
#include "TYPES.H"
#include "MENU/PAK/TIMER_CANCELPENDINGOPERATION.H"

extern s32 g_pakUseScannedChannel;

extern s32 Snapshot_CheckStatusPrompt(MenuPakBeginProfileLoad *, s32, s32);

extern void *Menu_OpenDialog(struct MenuCreationOwnerView *, struct Dialog *, intptr_t, intptr_t, intptr_t);

static __inline__ void pakShow(MenuPakBeginProfileLoad *menu) {
    s32 channel;
    if (g_pakUseScannedChannel) channel = g_introSelectedItem;
    else channel = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 25
    if (Snapshot_CheckStatusPrompt(menu, channel, 1)) {
        g_pakMenuPromptAccepted = 1;
        Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, ((struct Dialog *)(menu->prompt)), ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
    } else {
        Menu_OpenDialog(&g_playerViewRenderContext.dialogOwner, ((struct Dialog *)(menu->prompt)), ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 30
    }
}

static __inline__ void *pakPrompt(s32 *channel) {
    char *result;
    switch (*channel) {
    case 0:
    default: result = g_pakPortZeroPrompt_de; break;
    case 1: result = g_pakPortOnePrompt_de; break;
    case 2: result = g_pakPortTwoPrompt_de; break;
    case 3: result = g_pakPortThreePrompt_de; break;
    }
    return result;
}

static __inline__ void *menuPrompt(MenuPakBeginProfileLoad *menu) {
    s32 channel;
    void *prompt;
        prompt = 0;
        if (g_pakSaveMenuActiveDe) {
            if (g_pakProfileLoadMode_de) {
                channel = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 52
                prompt = pakPrompt(&channel);
            }
        } else if (g_pakProfileLoadActive) {
            prompt = g_controllerPakNotReadyDialogResource;
            if (g_pakProfileLoadMode_de) prompt = g_pakStatusPromptAlternate;
        }
    return prompt;
}

/* Finds the first available controller slot and caches its index. */
void Note_ProbeStatus(s32);

 /* extern */
s32 Note_GetStatus(s32);

/* Clears the word held in g_pakPlayerMessagePending. */
extern s32 g_pakPlayerMessagePending;

/* Dialog resources are opaque ROM addresses. The list-builder ABI carries
 * player, slot, and optional formatting data as three raw 32-bit words. */
s32 Timer_CancelPendingOperation(void *unused, MenuPakBeginProfileLoad *menu) {
    s32 channel;
    void *prompt;
    void *owner;
    ActorOwnerView *player;
    PakMenuSlot *slot;
    switch (g_frontendResourceLoadStage) {
    case 4: pakShow(menu); return 1;
    case 3: pakShow(menu); return 1;
    case 0: pakShow(menu); return 1;
    case 1:
    case 2:
        g_pakMenuPromptAccepted = 1;
        g_pakCancelStateWord = 0;
        if (g_pakUseScannedChannel) {
            g_pakRecheckRequested = 1;
            return 1;
        }
        prompt = menuPrompt(menu);
        if (!prompt) prompt = ((void *)(menu->prompt));
#line 92
        if (((uintptr_t)(menu->player))) owner = (char *)&(((GameplayCamera *)(((ActorOwnerView *)(menu->player))->owner)))->messageList;
#line 93
        else owner = &g_playerViewRenderContext.dialogOwner;
        Menu_OpenDialog(owner, prompt, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 95
        return 1;
    default: return 1;
    }
    Menu_OpenDialog(owner, prompt, ((intptr_t)(player)), ((intptr_t)(slot)), 0);
#line 99
    return 1;
}

 /* extern */
void Timer_SelectAvailableChannel(void) {
    s32 channel;
    s32 attempts;
    s32 unavailable;
    if (g_introSelectedItem == -1) {
        channel = 0;
        attempts = 0;
    unavailable = -2;
loop_2:
        Note_ProbeStatus(channel);
        if (Note_GetStatus(channel) == unavailable) {
            channel += 1;
            if (channel >= 4) {
                channel = 0;
            }
            attempts += 1;
            if (attempts < 4) {
                goto loop_2;
            }
        }
        if (attempts == 4) {
            channel = -1;
        }
        g_introSelectedItem = channel;
    }
}

/* Returns whether g_introSelectedItem holds anything other than -1. */
s32 Timer_HasSelectedChannel(void) {
    return g_introSelectedItem != -1;
}

void Timer_ClearTimerFlag(void) {
    g_pakPlayerMessagePending = 0;
}

#if defined(VERSION_US)
const unsigned int k_TimerCancelpendingoperationEncodedWords[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_EU)
const unsigned int k_TimerCancelpendingoperationEncodedWordsBlock1[1] = {
    0x00000000,
};
#endif
