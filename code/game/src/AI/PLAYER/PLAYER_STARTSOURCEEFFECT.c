#include <stdio.h>
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "PORT/GAME_AUDIO.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/KILL_LINE.H"
#include "PORT/FIGHTER_SEAT.H"

/** Start the actor effect and attach optional source-specific resources; the European cartridges pick
    each resource from a per-language table. */

extern void *g_playerSourceEffectStartMessage;
extern void *g_playerSourceEffectOwnerFormat;
extern void *g_playerSourceEffectFinalMessage;







void Player_StartSourceEffect(void *actor, void *effectSource) {
    SharedPlayer *state = actor;
    SharedPlayer *source = effectSource;
    void *owner;
    void *payload;

    if (state->pendingTime != 0.0f) {
        return;
    }

    G_SoundFlat(2885);
    state->pendingTime = g_playerSourceEffectDuration;
    ((state->parent) = (source));
#line 68
    owner = ((void *)(state->view));
#line 69
    if (owner == 0) {
        return;
    }

    Camera_PostScreenMessage(g_gameSession.players, owner, ((void *)(g_playerSourceEffectStartMessage)));
    if (source == 0) {
        return;
    }
    if (((LevelActor *)source)->kind != 1) {
        return;
    }
    if (((u32)((LevelActor *)source)->flags & 0x300000u) == 0) {
        return;
    }

    payload = state->effectPayload;
    (void)snprintf((char *)payload, sizeof state->effectPayload, ((void *)(g_playerSourceEffectOwnerFormat)),
                  Fighter_Label((Shared_PlayerSettingsRecord *)(source->record)));
    Player_CollapseKillSpaces((char *)payload);
#line 107
    Camera_PostScreenMessage(g_gameSession.players, ((struct GameplayCamera *)(state->view)), payload);
#line 111
    Camera_PostScreenMessage(g_gameSession.players, ((struct GameplayCamera *)(state->view)), ((void *)(g_playerSourceEffectFinalMessage)));
#line 123
}
