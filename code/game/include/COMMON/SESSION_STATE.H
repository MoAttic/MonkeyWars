#include "PORT/PTR_OPS.H"
#ifndef COMMON_SESSION_STATE_H
#define COMMON_SESSION_STATE_H
#include "TYPES.H"

struct CMenu_t;
typedef struct MessageList {
    void *head;
    s32 flag;
    s16 rotation;
} MessageList;

typedef struct RosterEntry {
    u8 active;
    u8 team;
} RosterEntry;

/* The match settings of the session. localInputFlag is the local-player input flag
   (Match_StartMatchTransition_Initial), roundArena is set by Session_StartRound. */
typedef struct Settings580 {
    u8 trialKind;
    u8 localInputFlag;
    u8 roundArena;
    RosterEntry roster[8];
} Settings580;

/* Rules and running match state inside the owning GameSession. */
struct GameRules;
typedef struct GameRules GameRules;
struct GameRules {
    f32 timeLimit;
    s32 scoreLimit;
    s32 locked;
    s32 teams;
    s32 teamPoints[5];
    s32 sudden;
    s32 totalScoreTarget;
    s32 teamRule;
    s32 pointTarget;
    s32 rounds;
    s32 humanWon;
};
struct GameSessionState;
typedef struct GameSessionState GameSessionState;
struct GameSessionState {
    MessageList messages;
    Settings580 settings;
    GameRules rules[1];
};
#if defined(__has_include)
#endif
#endif
