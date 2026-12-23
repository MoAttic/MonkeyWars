#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "TYPES.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"

/* 8022AE90_10.CPP */
void Playerai_BeginHeldAlternateFire(struct SharedPlayer *actor) {
    if (actor->marker == 0) {
        Player_SetPlayerState(actor, actor, 39);
        actor->marker = 1;
        actor->markerState = 0;
    }
}

/* 8022AE90_11.CPP */
void Playerai_EndHeldAlternateFire(void *actorState) {
    SharedPlayer *actor = actorState;
    if (actor->marker != 0) {
        if (actor->health != 0) {
            Player_SetPlayerState(actor, actor, 2);
        }
        actor->marker = 0;
        actor->markerState = 0;
    }
}

/** Return the linked record with the greatest eight-slot score excluding itself. */
void *Playerai_FindHighestScoringOtherPlayer(Context *context) {
    SharedPlayer *node;
    SharedPlayer *base;
    SharedPlayer *bestNode = 0;
    int best = -1;

    node = ((SharedPlayer *)(context->head));
#line 36
    if (node != 0) {
        base = ((SharedPlayer *)(context->base));
#line 38
        do {
            unsigned int own = (unsigned int)(node - base);
            int score = 0;
            int i;
            for (i = 0; i < 8; i++) {
                if (i == own) {
                    continue;
                }
                score += ((Shared_PlayerSettingsRecord *)(node->record))->deathsNormal[i];
#line 47
                if (best < score) {
                    best = score;
                    bestNode = node;
                }
            }
            node = ((SharedPlayer *)(node->next));
#line 53
        } while (node != 0);
    }
    return bestNode;
}

/** Read the global word at VRAM 0x80145048. */

int Playerai_GetPlayerCount(void) {
    return g_gameSession.menu[0].count;
}
