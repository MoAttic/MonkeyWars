#include <stdint.h>
#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "include_asm.h"
#include "COMMON/LONE/g_controllerPakReadyDialogResource.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/WORLD.H"
#include "COMMON/RECORDRECAT1C.H"
#include "TYPES.H"
#include "MENU/PAK/PROMPT_OPERATIONS.H"
#include "MENU/PAK/MENU_CREATEMENUFROMTEMPLATE.H"

/* Confirms the selected pak menu entry: marks the menu busy and returns when Snapshot_CheckStatusPrompt takes
   over the selected channel; with a profile loaded (g_pakProfileLoaded) it creates the player through
   Playerai_FindPlayerByController_PakClosepromptbykind, copies the loaded profile (flags, four words and eight name bytes) into the
   player's profile, applies the loaded team through Player_StartPlayerAnimation_CmenuprofileUpdateplayeranimationchoice and shows the player's message
   through Menu_AllocateMenu; otherwise it deletes the chosen note through Note_DeleteNote and shows the
   g_pakNoteDeleteSucceededDialogResource or g_pakNoteDeleteFailedDialogResource result prompt. Returns 1. */









extern s32 g_pakUseScannedChannel;

extern s32 g_pakProfileLoaded;

extern u8 g_controllerPakPreviewProfileFlags;

extern struct Saved g_pakControllerRecord;
#define g_pakControllerRecord STORAGE_VIEW(g_pakControllerRecord, struct { u16 value; })

extern struct { u16 value; } g_pakProfileSavedWordOne;

extern struct { u16 value; } g_pakProfileSavedWordTwo;

extern struct { u16 value; } g_pakProfileSavedWordThree;

extern u8 g_controllerPakPreviewProfileName[];

extern s8 g_pakPreviewNoteType;

#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char)

extern char g_characterPreviewMenuRomResource[];

#undef g_matchEndingTeamWheelClose
extern void * g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])

extern SharedPlayer *Playerai_FindPlayerByController(char *pool, PakMenuSlot *slot);

extern void Player_StartPlayerAnimation(SharedPlayer *player, s32 team);

extern void Menu_AllocateMenu(char *text, MenuPakConfirmProfileOrDeleteNote *menu, char *format);

extern s32 Note_DeleteNote(s32 ch, s32 index);

/* Closes the current pak menu prompt by its kind g_controllerPakPromptKind: kind 8 is refused (returns 0); kinds
   9 and 5 release the slot's controller through Control_ResetControllerPakDe and Control_SetProfileModeDe; kind 9 then either
   hands the channel back through Control_DisableControllerPakDe and reopens the player's menu 0x5EC (load menu
   without a pending save) or returns to the main menu g_gameSession; kind 5 hands the channel back and
   reopens menu g_worldSelectionValueThree; kind 6 in the pak manager sets g_pakRecheckRequested; kinds 4 and 3 recheck the pak
   and show g_controllerPakReadyDialogResource_PakClosepromptbykind or g_controllerPakNotReadyDialogResource, or g_pakAlternateReadyDialogResource, and any other kind shows the menu's pending prompt
   (clearing the placeholder 1) in the player's message box. Returns 1. */









extern s32 g_controllerPakPromptKind;

extern s32 g_pakPromptKindNinePending;

extern s32 g_pakRecheckRequested;


#include "COMMON/GAME_SESSION.H"

extern char g_playerMenuDialogRomResource[];


extern char g_pakAlternateReadyDialogResource[];

extern char g_controllerPakNotReadyDialogResource[];


extern void Control_SetProfileMode(PakMenuSlot *slot, s32 mode);

extern void Control_DisableControllerPak(s32 ch);

extern void Scene_SetSelection(char *, s32, s32);

struct GameSession;
extern void Match_ResetGameClockAndSelectSpawn(struct GameSession *);

extern void Note_ProbeStatus(s32 ch);

extern s32 Note_GetStatus(s32 ch);

extern s32 Control_TakePakChange(s32 ch);

extern s32 g_frontendResourceLoadStage;

extern s32 g_controllerPakSelectedNoteIndex;

extern char g_pakNoteIdRepairSucceededDialogResource[];

extern char g_pakNoteIdRepairFailedDialogResource[];

extern s32 Note_RepairIdIfNeeded(s32 ch);

struct Shared_PakMenu;
extern s32 Snapshot_SaveSnapshotAndClose(void *owner, struct Shared_PakMenu *menu);

s32 Pak_ConfirmProfileOrDeleteNote(void *unused, MenuPakConfirmProfileOrDeleteNote *menu) {

    s32 ch;
    SharedPlayer *player;
    PakStatusProfile *profile;
    s32 i;

    if (g_pakUseScannedChannel != 0) {
        ch = g_introSelectedItem;
    } else {
        ch = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 133
    }
    if (Snapshot_CheckStatusPrompt(menu, ch, 0) != 0) {
        g_pakMenuPromptAccepted = 1;
        return 1;
    }
    if (g_pakProfileLoaded != 0) {
        player = Playerai_FindPlayerByController(&g_playerViewRenderContext, ((PakMenuSlot *)(menu->slot)));
#line 140
        ((menu->player) = (player));
#line 141
        profile = ((PakStatusProfile *)(player->views5D8.view5D8_6.profile));
#line 142
        profile->flags = g_controllerPakPreviewProfileFlags;
        profile->words[0] = g_pakControllerRecord.value;
        profile->words[1] = g_pakProfileSavedWordOne.value;
        profile->words[2] = g_pakProfileSavedWordTwo.value;
        profile->words[3] = g_pakProfileSavedWordThree.value;
        for (i = 0; i < 8; i++) {
            profile->name[i] = g_controllerPakPreviewProfileName[i];
        }
        Player_StartPlayerAnimation(player, g_pakPreviewNoteType);
        Menu_AllocateMenu((char *)&(((GameplayCamera *)(player->views5DC.view5DC_7.messages)))->messageList, menu, g_characterPreviewMenuRomResource);
#line 152
        return 1;
    }
    if (Note_DeleteNote(ch, g_controllerPakOverwriteNoteIndex) == 0) {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
    } else {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
#line 158
    }
    return 1;
}

s32 Pak_ClosePromptByKind(void *owner, PakPromptContext *menu) {

    s32 ch;
    s32 status;
    s32 connected;

    if (g_controllerPakPromptKind == 8) {
        return 0;
    }
    if (g_controllerPakPromptKind == 9 || g_controllerPakPromptKind == 5) {
        Control_ResetControllerPak(((struct ControllerProfile *)(menu->slot)));
#line 173
        Control_SetProfileMode(((PakMenuSlot *)(menu->slot)), 1);
#line 174
    }
    if (g_controllerPakPromptKind == 9) {
        if (g_pakProfileLoadActive != 0 && g_pakProfileLoadMode_de == 0 && g_pakPromptKindNinePending == 0) {
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
                ch = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 181
            }
            Control_DisableControllerPak(ch);
            Scene_SetSelection(&g_world, ((struct PlayerMessageMenuView *)(menu->player))->menu, 2);
#line 184
            return 1;
        }
        Match_ResetGameClockAndSelectSpawn(&g_gameSession);
        return 1;
    }
    if (g_pakUseScannedChannel != 0) {
        ch = g_introSelectedItem;
    } else {
        ch = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 193
    }
    if (g_controllerPakPromptKind == 5) {
        Control_DisableControllerPak(ch);
        Scene_SetSelection(&g_world, g_world.selectionValues[3], 2);
    }
    if (g_pakUseScannedChannel != 0 && g_controllerPakPromptKind == 6) {
        g_pakRecheckRequested = 1;
    }
    if (g_controllerPakPromptKind == 4 && g_pakProfileLoadActive != 0 && g_pakProfileLoadMode_de == 0) {
        Note_ProbeStatus(ch);
        status = Note_GetStatus(ch);
        connected = Control_TakePakChange(ch);
        if ((status == 0 || connected != 0) && status != -2 && ((char *)(menu->prompt))== (char *)1) {
#line 206
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakReadyDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
        } else {
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakNotReadyDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 209
        }
    } else if (g_controllerPakPromptKind == 3 && g_pakAlternatePromptEnabled != 0) {
        Note_ProbeStatus(ch);
        status = Note_GetStatus(ch);
        connected = Control_TakePakChange(ch);
        if ((status == 0 || connected != 0) && status != -2 && ((char *)(menu->prompt))== (char *)1) {
#line 215
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakAlternateReadyDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 216
        }
    } else {
        if (((char *)(menu->prompt))== (char *)1) {
#line 219
            ((menu->prompt) = (void *)(0));
#line 220
        }
        if (((uintptr_t)(menu->prompt))!= 0) {
#line 222
            Menu_OpenDialog(((char *)(menu->prompt))!= g_playerMenuDialogRomResource && ((uintptr_t)(menu->player))!= 0 ?
#line 223
                              ((struct Messages *)(((struct PlayerMessageMenuView *)(menu->player))->messages))->text : g_matchEndingTeamWheelClose,
#line 224
                          ((struct Dialog *)(menu->prompt)), ((s32)((uintptr_t)(menu->player))), ((s32)((uintptr_t)(menu->slot))), ch);
#line 225
        }
    }
    return 1;
}

s32 Pak_ConfirmPendingOperation(void *owner, PakPromptContext *menu, void *arg) {

    s32 ch;

    switch (g_frontendResourceLoadStage) {
        case 4:
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
                ch = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 240
            }
            if (Snapshot_CheckStatusPrompt(menu, ch, 1) != 0) {
                g_pakMenuPromptAccepted = 1;
                Menu_OpenDialog(g_matchEndingTeamWheelClose, ((struct Dialog *)(menu->prompt)), ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 244
                break;
            }
            Note_ProbeStatus(ch);
            if (Note_DeleteNote(ch, g_controllerPakSelectedNoteIndex) == 0) {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
            } else {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
#line 251
            }
            break;
        case 3:
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
                ch = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 258
            }
            if (Snapshot_CheckStatusPrompt(menu, ch, 1) != 0) {
                g_pakMenuPromptAccepted = 1;
                Menu_OpenDialog(g_matchEndingTeamWheelClose, ((struct Dialog *)(menu->prompt)), ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 262
                break;
            }
            Note_ProbeStatus(ch);
            if (Note_DeleteNote(ch, g_controllerPakOverwriteNoteIndex) == 0) {
                Snapshot_SaveSnapshotAndClose(owner, (struct Shared_PakMenu *)menu);
                return 1;
            }
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
#line 270
            break;
        case 0:
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
                ch = ((PakMenuSlot *)(menu->slot))->controllerPort;
#line 276
            }
            if (Snapshot_CheckStatusPrompt(menu, ch, 1) != 0) {
                g_pakMenuPromptAccepted = 1;
                Menu_OpenDialog(g_matchEndingTeamWheelClose, ((struct Dialog *)(menu->prompt)), ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 280
                break;
            }
            Note_ProbeStatus(ch);
            if (Note_RepairIdIfNeeded(ch) == 0) {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteIdRepairSucceededDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
            } else {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteIdRepairFailedDialogResource, ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), ((intptr_t)((uintptr_t)(menu->prompt))));
#line 287
            }
            break;
        case 1:
        case 2:
            if (g_pakUseScannedChannel != 0) {
                g_pakProbeRequested = 1;
            }
            Menu_OpenDialog(g_matchEndingTeamWheelClose, ((struct Dialog *)(menu->prompt)), ((intptr_t)((uintptr_t)(menu->player))), ((intptr_t)((uintptr_t)(menu->slot))), 0);
#line 295
            break;
    }
    return 1;
}
