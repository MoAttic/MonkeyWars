#include "PORT/STORAGE_VIEW.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "TYPES.H"

/* Handles a player's death: stops the body's motion at 0x1C to 0x24 and runs Player_ReleaseObjectHandles_PlayeraiResetplayerafterdeath; in a
   single player game (g_motionVisibilitySettings) a player with limited lives at 0x1450 gets the death menu for its
   profile slot 0 to 3 on its view, and when g_selectedProfileHealthOptionEnabled asks and the player is out of a team game, once
   every active player among the first eight is out the team is revived through Player_PlacePlayerForRound (every
   active player in mode 2 when the mode 14 leader is down, and the leader in modes below 3); in
   multiplayer the view shows the respawn menu, g_playerRespawnCountDialog when the player has a respawn count at 0x5EA
   or g_playerRespawnDialog otherwise. */









extern char g_playerRespawnCountDialog_de;
extern char g_playerRespawnDialog;
extern char g_playerDeathDialogSlotFirst;
extern char g_playerDeathDialogSlotSecond;
extern char g_playerDeathDialogSlotThird;
extern char g_playerDeathDialogSlotFourth;
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char)

extern void Player_ReleaseObjectHandles(void *);
extern void Menu_OpenDialog(char *, char *, int, int, s32);
extern SharedPlayer *Playerai_GetPlayerByIndex(char *, s32);
extern void Player_PlacePlayerForRound(SharedPlayer *);

void Playerai_ResetPlayerAfterDeath(SharedPlayer *player, PlayerRespawnBodyView *body) {
    SharedPlayer *other;
    SharedPlayer *leader;
    s32 i;
    s32 active;
    s32 out;

    body->motion[0] = 0;
    body->motion[1] = 0;
    body->motion[2] = 0;
    Player_ReleaseObjectHandles(player);
    if (g_gameSettings.local != 0) {
        if (player->views1450.view1450_2.infinite == 0) {
            switch (player->views1C.view5D4_46.slot) {
            case 0:
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->menu, &g_playerDeathDialogSlotFirst, GUEST_WORD(int, player), GUEST_GET_WORD(player->views5E8.view698_36.controller), 0);
#else
#line 51
                Menu_OpenDialog(player->views5DC.view5DC_2.view->menu, &g_playerDeathDialogSlotFirst, GUEST_WORD(int, player), GUEST_WORD(int, player->views5E8.view698_36.controller), 0);
#endif
#line 52
                break;
            case 1:
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->menu, &g_playerDeathDialogSlotSecond, GUEST_WORD(int, player), GUEST_GET_WORD(player->views5E8.view698_36.controller), 0);
#else
#line 54
                Menu_OpenDialog(player->views5DC.view5DC_2.view->menu, &g_playerDeathDialogSlotSecond, GUEST_WORD(int, player), GUEST_WORD(int, player->views5E8.view698_36.controller), 0);
#endif
#line 55
                break;
            case 2:
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->menu, &g_playerDeathDialogSlotThird, GUEST_WORD(int, player), GUEST_GET_WORD(player->views5E8.view698_36.controller), 0);
#else
#line 57
                Menu_OpenDialog(player->views5DC.view5DC_2.view->menu, &g_playerDeathDialogSlotThird, GUEST_WORD(int, player), GUEST_WORD(int, player->views5E8.view698_36.controller), 0);
#endif
#line 58
                break;
            case 3:
#if __SIZEOF_POINTER__ > 4
                Menu_OpenDialog(GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->menu, &g_playerDeathDialogSlotFourth, GUEST_WORD(int, player), GUEST_GET_WORD(player->views5E8.view698_36.controller), 0);
#else
#line 60
                Menu_OpenDialog(player->views5DC.view5DC_2.view->menu, &g_playerDeathDialogSlotFourth, GUEST_WORD(int, player), GUEST_WORD(int, player->views5E8.view698_36.controller), 0);
#endif
#line 61
                break;
            }
        }
#if __SIZEOF_POINTER__ > 4
        if (g_gameSettings.counters.enabled != 0 && GUEST_GET(player->views5D8.view5D8_2.controls, struct Controls *)->team == 0 && GUEST_GET(player->views5D8.view5D8_2.controls, struct Controls *)->active != 0) {
#else
#line 64
        if (g_gameSettings.counters.enabled != 0 && player->views5D8.view5D8_2.controls->team == 0 && player->views5D8.view5D8_2.controls->active != 0) {
#endif
#line 65
            active = 0;
            out = 0;
            leader = 0;
            for (i = 0; i < 8; i++) {
                other = Playerai_GetPlayerByIndex(&g_playerViewRenderContext, i);
                if (other != 0) {
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(other->views5D8.view5D8_2.controls, struct Controls *)->active != 0) {
#else
#line 71
                    if (other->views5D8.view5D8_2.controls->active != 0) {
#endif
#line 72
                        active++;
                        if (other->views5E4.view5E4_3.alive == 0) {
                            out++;
                        }
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(other->views5D8.view5D8_2.controls, struct Controls *)->mode == 14) {
#else
#line 77
                    if (other->views5D8.view5D8_2.controls->mode == 14) {
#endif
#line 78
                        leader = other;
                    }
                }
            }
            if (out == active) {
                if (g_gameSettings.counters.m_nTalsetLives == 2 && leader->views5E4.view5E4_3.alive == 0) {
                    for (i = 0; i < 8; i++) {
                        other = Playerai_GetPlayerByIndex(&g_playerViewRenderContext, i);
#if __SIZEOF_POINTER__ > 4
                        if (other != 0 && GUEST_GET(other->views5D8.view5D8_2.controls, struct Controls *)->active != 0) {
#else
#line 86
                        if (other != 0 && other->views5D8.view5D8_2.controls->active != 0) {
#endif
#line 87
                            Player_PlacePlayerForRound(other);
                        }
                    }
                }
                if (g_gameSettings.counters.m_nTalsetLives < 3) {
                    Player_PlacePlayerForRound(leader);
                }
            }
        }
#if __SIZEOF_POINTER__ > 4
    } else if (GUEST_GET_WORD(player->views5DC.view5DC_2.view)!= 0) {
#else
#line 96
    } else if (player->views5DC.view5DC_2.view != 0) {
#endif
#line 97
        if (player->views5E8.view5EA_3.respawns != 0) {
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->menu, &g_playerRespawnCountDialog_de, GUEST_WORD(int, player), GUEST_GET_WORD(player->views5E8.view698_36.controller), 0);
#else
#line 98
            Menu_OpenDialog(player->views5DC.view5DC_2.view->menu, &g_playerRespawnCountDialog_de, GUEST_WORD(int, player), GUEST_WORD(int, player->views5E8.view698_36.controller), 0);
#endif
#line 99
        } else {
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(GUEST_GET(player->views5DC.view5DC_2.view, struct View *)->menu, &g_playerRespawnDialog, GUEST_WORD(int, player), GUEST_GET_WORD(player->views5E8.view698_36.controller), 0);
#else
#line 100
            Menu_OpenDialog(player->views5DC.view5DC_2.view->menu, &g_playerRespawnDialog, GUEST_WORD(int, player), GUEST_WORD(int, player->views5E8.view698_36.controller), 0);
#endif
#line 101
        }
    }
}

extern s32 g_playerSequenceCompletionPending;
extern s32 g_playerSequenceWindowEnabled;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerSequenceActor;
#else
#line 173
extern void *g_playerSequenceActor;
#endif
extern u8 g_playerSequenceSavedViewBytes[];


extern char g_playerSequenceCallbacks;

extern void *Scene_GetModelRecordByIndexPointer(Shared_World *, u16 *);
extern s32 CCinema_RequestTrackWithCallbacks(s32 requestId, void *requestContextCallback, VoidCallback completionCallback);
extern void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind);






void Playerai_TryStartPlayerSequence(PlayerSequenceActorView *playerActor, void *bodyActor, s32 sequenceType)
{
    s32 enabled;
    u32 resource_flags;
    void *resource;
    s32 i;

    enabled = 1;
    resource_flags = 0;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(playerActor->modelRecordIndexPointer)!= 0) {
#else
#line 132
    if (playerActor->modelRecordIndexPointer != 0) {
#endif
#line 133
#if __SIZEOF_POINTER__ > 4
        resource = Scene_GetModelRecordByIndexPointer(&g_world, GUEST_GET(playerActor->modelRecordIndexPointer, u16 *));
#else
#line 133
        resource = Scene_GetModelRecordByIndexPointer(&g_world, playerActor->modelRecordIndexPointer);
#endif
#line 134
        if (resource != 0) {
            resource_flags = ((PlayerSequenceResourceView *)(resource))->resourceFlagBits;
        }
    }

    if (g_world.visibilityEnabled != 0) {
        enabled = 0;
    }
    if (playerActor->stateFlags & 0x8000) {
        enabled = 0;
    }
    if (g_world.visibilityEnabled != 0) {
        enabled = 0;
    }
    if (g_playerCount >= 2) {
        enabled = 0;
    }
    if (sequenceType == 12) {
        enabled = 0;
    }
    if (playerActor->stateFlags & 0x8000) {
        enabled = 0;
    }
    if (resource_flags & 0x1000000) {
        enabled = 0;
    }
    if ((resource_flags & 0x80000) &&
        (sequenceType != 20) && (sequenceType != 40) && (sequenceType != 30)) {
        enabled = 0;
    }

    playerActor->sequenceEnabled = enabled;
    if (enabled != 0) {
        if (sequenceType == 50) {
            void *data;

#if __SIZEOF_POINTER__ > 4
            data = GUEST_GET(playerActor->view, void *);
#else
#line 170
            data = playerActor->view;
#endif
#line 171
            g_playerSequenceCompletionPending = 1;
            if (data != 0) {
                for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
                    g_playerSequenceSavedViewBytes[i] = ((struct PlayerViewSavedBytes *) ((GUEST_GET(playerActor->view, u8 *)) + i))->savedByte;
#else
#line 174
                    g_playerSequenceSavedViewBytes[i] = ((struct PlayerViewSavedBytes *) (((u8 *) playerActor->view) + i))->savedByte;
#endif
#line 175
                }
            }
        }
        g_playerSequenceWindowEnabled = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_playerSequenceActor, playerActor);
#else
#line 179
        g_playerSequenceActor = playerActor;
#endif
        CCinema_RequestTrackWithCallbacks(sequenceType, 0, (VoidCallback)&g_playerSequenceCallbacks);
    }

    resource = Scene_FindActorDefinition(&g_world, -1, 3141);
    if (resource != 0) {
        playerActor->scaleX = ((PlayerSequenceResourceView *)(resource))->scaleX;
        playerActor->scaleY = ((PlayerSequenceResourceView *)(resource))->scaleY;
        playerActor->scaleZ = ((PlayerSequenceResourceView *)(resource))->scaleZ;
    }
}
