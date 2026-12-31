#include "COMMON/INTEGERSTATEB0.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/LEVEL.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "OVLGAME/MATCH_INITPARTICLEQUAD.H"
#include "COMMON/LEVEL_TRACK.H"
#include "include_asm.h"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/WORLD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAME_SESSION.H"
#include "OVLGAME/MATCH/MATCH.H"

s32 Match_InitParticleQuad(void) {
    Vtx *vertices = (Vtx *)&g_particleQuadVertices;
    s32 i = 0;
    s32 more;

    vertices[0].x = -1;
    vertices[0].z = 1;
    vertices[0].s = 0;
    vertices[0].t = 0;
    vertices[1].x = 1;
    vertices[1].z = 1;
    vertices[1].s = 1024;
    vertices[1].t = 0;
    vertices[2].x = 1;
    vertices[2].z = -1;
    vertices[2].s = 1024;
    vertices[2].t = 1024;
    vertices[3].x = -1;
    vertices[3].z = -1;
    vertices[3].s = 0;
    vertices[3].t = 1024;
    do {
        vertices[i].y = 0;
        vertices[i].flag = 0;
        vertices[i].r = 255;
        vertices[i].g = 255;
        vertices[i].b = 255;
        vertices[i].a = 255;
        i++;
        more = i < 4;
    } while (more);
    return more;
}

/* Resets a match: calls Control_SetControllerMode_Optiontransition with zero, Rumble_FreeAllPoolNodes_Match on g_controllerRumblePool and Playerai_ResetPlayerControllers_Match on
   &g_gameSession.menu[0], clears three state words of g_matchRoundCounters and ends the roles, and sets the byte at offset 0x26DC1 of the
   match block to 2 and its word at 0x26DBC to one. */



extern void Rumble_FreeAllPoolNodes(void *);
extern void Playerai_ResetPlayerControllers(CPlayerPool *);




void Match_ResetMatchControllerState(char *match) {
    CGameStatus *state;

    Control_SetControllerMode(0);
    Rumble_FreeAllPoolNodes(&g_controllerRumblePool);
    Playerai_ResetPlayerControllers(&g_gameSession.menu[0]);
    state = &g_gameSettings.counters;
    state->teams = 0;
    G_RolesEnd();
    state->first = 0;
    state->transitionActive = 0;
    ((GameSession *)(void *)match)->phase = 2;
    ((GameSession *)(void *)match)->target = 1;
}

/* Asks Scene_FindPlacedObjectsByKey_Match about g_world_AchieveUpdateresultsscreen with a minus-one selector, clears the words of g_matchRoundCounters and puts the object at gameSession into state 0xC with byte 0x26DC1 set to two and the selector, or zero when the lookup failed, stored at 0x26DD8. Adapted from SelectSpawnAndStartSession with the selector fixed at minus one, the word at 0x26DDC cleared before the last word of g_matchRoundCounters instead of set after the selector, and the state 0xC instead of 0xD changed. */







void Match_ResetGameClockAndSelectSpawn(GameSession *gameSession) {
    Shared_Placed spawn;
    s32 spawnSelector;

    spawnSelector = -1;
    if (Scene_FindPlacedObjectsByKey(&g_world, spawnSelector, spawnSelector, &spawn, 1) == 0) {
        spawnSelector = 0;
    }
    g_gameSettings.counters.m_GameTimeFifteenth = 0;
    g_gameSettings.counters.m_GameTimeSeconds = 0;
    g_gameSettings.counters.m_GameTimeMinutes = 0;
    g_gameSettings.counters.m_GameTimeHours = 0;
    gameSession->selectionActive = 0;
    g_gameSettings.counters.first = 0;
    gameSession->phase = 2;
    gameSession->selector = spawnSelector;
    gameSession->target = 12;
}

#include "PORT/LEVEL_TOUR.H"
#include "PORT/NET_SEAM.H"

/* Starts the fade out of the session into the match: keeps key as the session selector when
   Scene_FindPlacedObjectsByKey finds a placed object for it (else 0), restarts the game clock and targets mode 13
   when the local player has a transition pending, otherwise the intro mode G_LevelIntroMode picks for the key. A network
   match plays no intro: a machine that joins late would watch it while the others fight. */
void Match_StartMatchTransition(GameSession *session, s32 key) {
    Shared_Placed spawn;
    if (Scene_FindPlacedObjectsByKey(&g_world, -1, key, &spawn, 1) == 0) {
        key = 0;
    }
    g_gameSettings.counters.m_GameTimeFifteenth = 0;
    g_gameSettings.counters.m_GameTimeSeconds = 0;
    g_gameSettings.counters.m_GameTimeMinutes = 0;
    g_gameSettings.counters.m_GameTimeHours = 0;
    g_gameSettings.counters.first = 0;
    session->selectionActive = 0;
    session->selector = key;
    session->phase = 2;
    const bool localTransition = g_gameSettings.local != 0 && g_gameSettings.counters.transitionActive != 0;
    if (g_netSeam != NULL || localTransition) {
        session->target = 13;
    } else {
        session->target = G_LevelIntroMode(key);
    }
}
