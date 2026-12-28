#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GAME_SESSION_H
#define COMMON_GAME_SESSION_H
#include "TYPES.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/RENDERSETTINGS.H"
#include "COMMON/SESSION_STATE.H"
typedef struct GameSession GameSession;
/* The game session. g_world is the one world: the session holds none. */
struct GameSession {
    Display ring; /* ring.current is g_currentRenderFrame */
    s32 resource;
    Hud hud;
    CPlayerPool menu[1]; /* Player_ResetMenuPool_GameSession */
    struct ScreenMessageOwner players[1]; /* Pools_ResetPlayers_Channel */
    RenderSettings settings;
    f32 transitionTime;
    s32 previousMode;
    s32 mode;
    s32 target;
    u8 fastFade; /* UpdateFadeTransition steps the fade by 0.5 instead of 0.1 */
    u8 phase; /* fade phase: 0 idle, 1 fading in, 2 fading out */
    f32 timer;
    s32 enabled;
    s32 transitionBlocked;
    s32 simFrozen;   /* the match clock stands. Only the pause writes these three */
    s32 matchPaused; /* the pause bay stands behind the menu */
    s32 rumbleHeld;  /* no motor may run */
    s32 selector;
    s32 selectionActive;
    GameSessionState match; /* match.messages is the in-game menu list */
};
extern GameSession g_gameSession;
#if defined(__has_include)
#endif
#endif
