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
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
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
#if __SIZEOF_POINTER__ > 4
        ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 132
        ch = menu->slot->controllerPort;
#endif
#line 133
    }
    if (Snapshot_CheckStatusPrompt(menu, ch, 0) != 0) {
        g_pakMenuPromptAccepted = 1;
        return 1;
    }
    if (g_pakProfileLoaded != 0) {
#if __SIZEOF_POINTER__ > 4
        player = Playerai_FindPlayerByController(&g_playerViewRenderContext, GUEST_GET(menu->slot, PakMenuSlot *));
#else
#line 139
        player = Playerai_FindPlayerByController(&g_playerViewRenderContext, menu->slot);
#endif
#line 140
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(menu->player, player);
#else
#line 140
        menu->player = player;
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
        profile = GUEST_GET(player->views5D8.view5D8_6.profile, PakStatusProfile *);
#else
#line 141
        profile = player->views5D8.view5D8_6.profile;
#endif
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
#if __SIZEOF_POINTER__ > 4
        Menu_AllocateMenu((char *)&(GUEST_GET(player->views5DC.view5DC_7.messages, GameplayCamera *))->messageList, menu, g_characterPreviewMenuRomResource);
#else
#line 151
        Menu_AllocateMenu((char *)&((GameplayCamera *)player->views5DC.view5DC_7.messages)->messageList, menu, g_characterPreviewMenuRomResource);
#endif
#line 152
        return 1;
    }
    if (Note_DeleteNote(ch, g_controllerPakOverwriteNoteIndex) == 0) {
#if __SIZEOF_POINTER__ > 4
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
    } else {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
#else
#line 155
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
    } else {
        Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
#endif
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
#if __SIZEOF_POINTER__ > 4
        Control_ResetControllerPak(GUEST_GET(menu->slot, struct ControllerProfile *));
#else
#line 172
        Control_ResetControllerPak(menu->slot);
#endif
#line 173
#if __SIZEOF_POINTER__ > 4
        Control_SetProfileMode(GUEST_GET(menu->slot, PakMenuSlot *), 1);
#else
#line 173
        Control_SetProfileMode(menu->slot, 1);
#endif
#line 174
    }
    if (g_controllerPakPromptKind == 9) {
        if (g_pakProfileLoadActive != 0 && g_pakProfileLoadMode_de == 0 && g_pakPromptKindNinePending == 0) {
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
#if __SIZEOF_POINTER__ > 4
                ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 180
                ch = menu->slot->controllerPort;
#endif
#line 181
            }
            Control_DisableControllerPak(ch);
#if __SIZEOF_POINTER__ > 4
            Scene_SetSelection(&g_world, GUEST_GET(menu->player, struct PlayerMessageMenuView *)->menu, 2);
#else
#line 183
            Scene_SetSelection(&g_world, menu->player->menu, 2);
#endif
#line 184
            return 1;
        }
        Match_ResetGameClockAndSelectSpawn(&g_gameSession);
        return 1;
    }
    if (g_pakUseScannedChannel != 0) {
        ch = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 192
        ch = menu->slot->controllerPort;
#endif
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
#if __SIZEOF_POINTER__ > 4
        if ((status == 0 || connected != 0) && status != -2 && GUEST_GET(menu->prompt, char *)== (char *)1) {
#else
#line 205
        if ((status == 0 || connected != 0) && status != -2 && menu->prompt == (char *)1) {
#endif
#line 206
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakReadyDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
        } else {
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakNotReadyDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 206
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakReadyDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
        } else {
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_controllerPakNotReadyDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 209
        }
    } else if (g_controllerPakPromptKind == 3 && g_pakAlternatePromptEnabled != 0) {
        Note_ProbeStatus(ch);
        status = Note_GetStatus(ch);
        connected = Control_TakePakChange(ch);
#if __SIZEOF_POINTER__ > 4
        if ((status == 0 || connected != 0) && status != -2 && GUEST_GET(menu->prompt, char *)== (char *)1) {
#else
#line 214
        if ((status == 0 || connected != 0) && status != -2 && menu->prompt == (char *)1) {
#endif
#line 215
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakAlternateReadyDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 215
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakAlternateReadyDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 216
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(menu->prompt, char *)== (char *)1) {
#else
#line 218
        if (menu->prompt == (char *)1) {
#endif
#line 219
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(menu->prompt, 0);
#else
#line 219
            menu->prompt = 0;
#endif
#line 220
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(menu->prompt)!= 0) {
#else
#line 221
        if (menu->prompt != 0) {
#endif
#line 222
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(GUEST_GET(menu->prompt, char *)!= g_playerMenuDialogRomResource && GUEST_GET_WORD(menu->player)!= 0 ?
#else
#line 222
            Menu_OpenDialog(menu->prompt != g_playerMenuDialogRomResource && menu->player != 0 ?
#endif
#line 223
#if __SIZEOF_POINTER__ > 4
                              GUEST_GET(GUEST_GET(menu->player, struct PlayerMessageMenuView *)->messages, struct Messages *)->text : g_matchEndingTeamWheelClose,
#else
#line 223
                              menu->player->messages->text : g_matchEndingTeamWheelClose,
#endif
#line 224
#if __SIZEOF_POINTER__ > 4
                          GUEST_GET(menu->prompt, struct Dialog *), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ch);
#else
#line 224
                          menu->prompt, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), ch);
#endif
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
#if __SIZEOF_POINTER__ > 4
                ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 239
                ch = menu->slot->controllerPort;
#endif
#line 240
            }
            if (Snapshot_CheckStatusPrompt(menu, ch, 1) != 0) {
                g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(g_matchEndingTeamWheelClose, GUEST_GET(menu->prompt, struct Dialog *), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 243
                Menu_OpenDialog(g_matchEndingTeamWheelClose, menu->prompt, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 244
                break;
            }
            Note_ProbeStatus(ch);
            if (Note_DeleteNote(ch, g_controllerPakSelectedNoteIndex) == 0) {
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
            } else {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
#else
#line 248
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteSucceededDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
            } else {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
#endif
#line 251
            }
            break;
        case 3:
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
#if __SIZEOF_POINTER__ > 4
                ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 257
                ch = menu->slot->controllerPort;
#endif
#line 258
            }
            if (Snapshot_CheckStatusPrompt(menu, ch, 1) != 0) {
                g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(g_matchEndingTeamWheelClose, GUEST_GET(menu->prompt, struct Dialog *), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 261
                Menu_OpenDialog(g_matchEndingTeamWheelClose, menu->prompt, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 262
                break;
            }
            Note_ProbeStatus(ch);
            if (Note_DeleteNote(ch, g_controllerPakOverwriteNoteIndex) == 0) {
                Snapshot_SaveSnapshotAndClose(owner, (struct Shared_PakMenu *)menu);
                return 1;
            }
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
#else
#line 269
            Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteDeleteFailedDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
#endif
#line 270
            break;
        case 0:
            if (g_pakUseScannedChannel != 0) {
                ch = g_introSelectedItem;
            } else {
#if __SIZEOF_POINTER__ > 4
                ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 275
                ch = menu->slot->controllerPort;
#endif
#line 276
            }
            if (Snapshot_CheckStatusPrompt(menu, ch, 1) != 0) {
                g_pakMenuPromptAccepted = 1;
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(g_matchEndingTeamWheelClose, GUEST_GET(menu->prompt, struct Dialog *), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 279
                Menu_OpenDialog(g_matchEndingTeamWheelClose, menu->prompt, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 280
                break;
            }
            Note_ProbeStatus(ch);
            if (Note_RepairIdIfNeeded(ch) == 0) {
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteIdRepairSucceededDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
            } else {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteIdRepairFailedDialogResource, ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), ((s32)GUEST_GET_WORD(menu->prompt)));
#else
#line 284
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteIdRepairSucceededDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
            } else {
                Menu_OpenDialog(g_matchEndingTeamWheelClose, g_pakNoteIdRepairFailedDialogResource, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), GUEST_WORD(int, menu->prompt));
#endif
#line 287
            }
            break;
        case 1:
        case 2:
            if (g_pakUseScannedChannel != 0) {
                g_pakProbeRequested = 1;
            }
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, GUEST_GET(menu->prompt, struct Dialog *), ((s32)GUEST_GET_WORD(menu->player)), ((s32)GUEST_GET_WORD(menu->slot)), 0);
#else
#line 294
            Menu_OpenDialog(g_matchEndingTeamWheelClose, menu->prompt, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->slot), 0);
#endif
#line 295
            break;
    }
    return 1;
}
