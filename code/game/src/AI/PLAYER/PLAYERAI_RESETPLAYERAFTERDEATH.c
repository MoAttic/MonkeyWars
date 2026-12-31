#include <stdint.h>
#include "COMMON/GAME_SESSION.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "MENU/BUILD/DIALOGS.H"
#include "MENU/PAK/MENU_CREATEMENUFROMTEMPLATE.H"
#include "TYPES.H"
#include "COMMON/INTEGERSTATE244.H"
#include "AI/PLAYER/PLAYERAI_RESETPLAYERAFTERDEATH.H"

/* Handles a player's death: stops the body's motion at 0x1C to 0x24 and runs Player_ReleaseObjectHandles_PlayeraiResetplayerafterdeath; in a
   single player game (g_gameSettings.local) a player with limited lives at 0x1450 gets the death menu for its
   profile slot 0 to 3 on its view, and when g_gameSettings.counters.enabled asks and the player is out of a team game, once
   every active player among the first eight is out the team is revived through Player_PlacePlayerForRound (every
   active player in mode 2 when the mode 14 leader is down, and the leader in modes below 3); in
   multiplayer the view shows the respawn menu, g_playerRespawnCountDialog when the player has a respawn count at 0x5EA
   or g_playerRespawnDialog otherwise. */









extern void Player_ReleaseObjectHandles(void *);
extern void *Playerai_GetPlayerByIndex(void *world, u32 playerIndex);
extern void Player_PlacePlayerForRound(SharedPlayer *);

/* The death menu of a profile slot, or null past the fourth. */
static typeof(&g_playerDeathDialogSlotFirst) death_dialog(s32 slot) {
    switch (slot) {
    case 0:
        return &g_playerDeathDialogSlotFirst;
    case 1:
        return &g_playerDeathDialogSlotSecond;
    case 2:
        return &g_playerDeathDialogSlotThird;
    case 3:
        return &g_playerDeathDialogSlotFourth;
    default:
        return 0;
    }
}

static void place_active_players(void) {
    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        SharedPlayer *other = Playerai_GetPlayerByIndex(g_gameSession.menu, (u32)i);
        if (other != 0 && ((Shared_PlayerSettingsRecord *)(other->record))->active != 0) {
            Player_PlacePlayerForRound(other);
        }
    }
}

/* Once every active player is out, the team comes back while the leader of the other side still has lives. */
static void revive_team_when_out(void) {
    SharedPlayer *leader = 0;
    s32 active = 0;
    s32 out = 0;

    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        SharedPlayer *other = Playerai_GetPlayerByIndex(g_gameSession.menu, (u32)i);
        if (other == 0) {
            continue;
        }
        if (((Shared_PlayerSettingsRecord *)(other->record))->active != 0) {
            active++;
            if (other->health == 0) {
                out++;
            }
        }
        if (((Shared_PlayerSettingsRecord *)(other->record))->character == 14) {
            leader = other;
        }
    }
    if (out != active || leader == 0) {
        return;
    }
    if (g_gameSettings.counters.m_nTalsetLives == 2 && leader->health == 0) {
        place_active_players();
    }
    if (g_gameSettings.counters.m_nTalsetLives < 3) {
        Player_PlacePlayerForRound(leader);
    }
}

static void end_single_player_life(SharedPlayer *player) {
    /* a person elsewhere has no dialog here */
    if (Player_IsHumanSeat(player) && player->view != NULL && death_dialog(player->playerIndex) != 0) {
        Menu_OpenDialog(&((struct GameplayCamera *)(player->view))->messageList, death_dialog(player->playerIndex),
                        ((intptr_t)(player)), ((intptr_t)(player->controller)), 0);
    }
    const Shared_PlayerSettingsRecord *record = player->record;
    const bool teammate = record->controlMode == 0 && record->active != 0;
    if (g_gameSettings.counters.enabled != 0 && teammate) {
        revive_team_when_out();
    }
}

void Playerai_ResetPlayerAfterDeath(SharedPlayer *player, LevelActor *body) {
    body->position1.x = 0.0f;
    body->position1.y = 0.0f;
    body->position1.z = 0.0f;
    Player_ReleaseObjectHandles(player);
    if (g_gameSettings.local != 0) {
        end_single_player_life(player);
    } else if (((uintptr_t)(player->view))!= 0) {
        if (player->runType != 0) {
            Menu_OpenDialog(&((struct GameplayCamera *)(player->view))->messageList, &g_playerRespawnCountDialog_de, ((intptr_t)(player)), ((intptr_t)(player->controller)), 0);
        } else {
            Menu_OpenDialog(&((struct GameplayCamera *)(player->view))->messageList, &g_playerRespawnDialog, ((intptr_t)(player)), ((intptr_t)(player->controller)), 0);
        }
    }
}

extern s32 g_playerSequenceCompletionPending;
extern s32 g_playerSequenceWindowEnabled;
extern void *g_playerSequenceActor;
extern u8 g_playerSequenceSavedViewBytes[];


extern void Playerai_AdvanceCurrentRunEndState(void);

extern s32 CCinema_RequestTrackWithCallbacks(s32 requestId, void *requestContextCallback, VoidCallback completionCallback);
extern void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind);






/* Whether the state of the world and of a player lets a sequence of this type start. */
static bool Playerai_SequenceAllowed(const SharedPlayer *playerActor, s32 sequenceType, u32 resourceFlags)
{
    if (g_world.visibilityEnabled != 0 || ((u32)playerActor->stateTimer & 0x8000u) != 0) {
        return false;
    }
    if (g_gameSession.menu[0].count >= 2 || sequenceType == 12) {
        return false;
    }
    if ((resourceFlags & 0x1000000u) != 0) {
        return false;
    }
    const bool scripted = sequenceType == 20 || sequenceType == 40 || sequenceType == 30;
    return (resourceFlags & 0x80000u) == 0 || scripted;
}

void Playerai_TryStartPlayerSequence(SharedPlayer *playerActor, void *bodyActor, s32 sequenceType)
{
    (void)bodyActor;
    s32 enabled;
    u32 resource_flags;
    void *resource;
    const Shared_Surface *modelRecord;
    s32 i;

    resource_flags = 0;

    if (((uintptr_t)(playerActor->actor.model))!= 0) {
#line 133
        modelRecord = Scene_GetModelRecordByIndexPointer(&g_world, ((u16 *)(playerActor->actor.model)));
#line 134
        if (modelRecord != 0) {
            resource_flags = (u32)modelRecord->flags;
        }
    }

    enabled = Playerai_SequenceAllowed(playerActor, sequenceType, resource_flags) ? 1 : 0;

    playerActor->sequenceBusy = enabled;
    if (enabled != 0) {
        if (sequenceType == 50) {
            void *data;

            data = ((void *)(playerActor->view));
#line 171
            g_playerSequenceCompletionPending = 1;
            if (data != 0) {
                for (i = 0; i < 4; i++) {
                    g_playerSequenceSavedViewBytes[i] = ((GameplayCamera *)(playerActor->view))->color[i];
#line 175
                }
            }
        }
        g_playerSequenceWindowEnabled = 0;
        ((g_playerSequenceActor) = (playerActor));
        CCinema_RequestTrackWithCallbacks(sequenceType, 0, (VoidCallback)&Playerai_AdvanceCurrentRunEndState);
    }

    resource = Scene_FindActorDefinition(&g_world, -1, 3141);
    if (resource != 0) {
        playerActor->actor.scale.x = ((PlayerSequenceResourceView *)(resource))->scaleX;
        playerActor->actor.scale.y = ((PlayerSequenceResourceView *)(resource))->scaleY;
        playerActor->actor.scale.z = ((PlayerSequenceResourceView *)(resource))->scaleZ;
    }
}
