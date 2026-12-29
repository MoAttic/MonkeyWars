/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every pickup of the real tables offered to players in varied states, the
 * controller profile reset from poisoned records, and the session modes a match moves through. The
 * player records are cleared as the game's pool clears them: poison reaches only what the call
 * under test is meant to set. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "match_roles.h"
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "determinism.h"

#include <stdint.h>

extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern s32 Ovlgame_ResetControllerProfile(ControllerProfile *profile, s32 port);
extern void Rumble_InitPoolNodes(char *pool, char *nodes, s32 count);
extern void Match_ResetMatchControllerState(char *match);
extern void Match_ResetGameClockAndSelectSpawn(GameSession *session);
extern void Match_StartMatchTransition(GameSession *session, s32 key);

enum { PLAYERS = 3, CAPACITY = 200 };

static uint32_t cues;
static uint32_t draws;

/** Stands in for the shared random draw, which would carry over between runs. */
s32 Graphu64_NextEventRandom(void) {
    return (s32)(draws++ % 26u);
}

uint32_t G_SoundFlat(uint32_t cue) {
    cues = (cues * 31u) + cue;
    return 0;
}

uint32_t G_SoundAt(s32 cue, CVector3 position, s32 owner) {
    (void)position;
    (void)owner;
    cues = (cues * 37u) + (uint32_t)cue;
    return 0;
}

s32 Track_RequestTrackByKey(s32 key) {
    cues = (cues * 41u) + (uint32_t)key;
    return 0;
}

static union {
    ActorHealthDefinition health;
    struct Character record;
} character;

static struct {
    ActorDefinitionHeader header;
    void *payload;
} collected;

static _Alignas(8) u8 payload[36];
static SharedPlayer players[PLAYERS];
static Shared_PlayerSettingsRecord *const settings = g_gameSettings.playerSettings;

static void reset_players(const DetRun *run) {
    memset(players, 0, sizeof players);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    character.health.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i) {
        character.record.caps[i] = CAPACITY;
    }
    for (int p = 0; p < PLAYERS; ++p) {
        players[p].actor.kind = 1;
        players[p].actor.flags = 0x100000;
        players[p].actor.definition = &character;
        players[p].record = &settings[p];
        players[p].playerIndex = p;
        players[p].health = (s32)((run->width + (unsigned)p * run->height) % 25600u) + 1;
        players[p].fraction = (s16)((run->height + (unsigned)p) % 100u);
        for (int i = 0; i < 22; ++i) {
            players[p].slots[i].category = -1;
        }
    }
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].count = PLAYERS;
    g_gameSession.menu[0].m_ActiveList.head = 0;
    g_transientPlayerList = 0;
    const float amount = (float)run->width / (float)run->hz;
    memcpy(&payload[32], &amount, sizeof amount);
    collected.payload = payload;
    cues = 0;
    draws = run->height;
}

static int next_id(int index) {
    static const int ids[] = {
        2123, 2124, 2125, 2127, 3012, 3013, 3014, 3015, 3016,      3017, 1701,
        1702, 1703, 1704, 1720, 1721, 1722, 1723, 1705, 1706,      3033, 3048,
        1800, 1801, 1802, 1803, 4380, 4384, 4400, 4404, 4500,      1807, 3030,
        3031, 3032, 5001, 5016, 5023, 5024, 5057, 0,    INT16_MIN, -1,
    };
    const int count = (int)(sizeof ids / sizeof ids[0]);
    return index < count ? ids[index] : INT32_MIN;
}

static void pickups(const DetRun *run, Digest *digest) {
    static LevelActor prop;

    reset_players(run);
    memset(&prop, 0, sizeof prop);
    prop.kind = 1;
    if (run->hz % 2u != 0u) {
        Test_Roles(ROLES_FRAG_TAG);
        G_MonkeyMark(&settings[1]);
    } else {
        Test_Roles(ROLES_CAPTURE_THE_FLAG);
    }
    for (int pass = 0; pass < 3; ++pass) {
        for (int i = 0; next_id(i) != INT32_MIN; ++i) {
            const int seat = (i + pass) % PLAYERS;
            prop.type = (s16)next_id(i);
            Det_Int(digest, Pickup_CanCollect(&prop, &players[seat]));
            Det_Int(digest, Pickup_DispatchHandler(&players[seat], &collected, next_id(i)));
            Det_Bytes(digest, players, sizeof players);
            Det_Bytes(digest, settings, PLAYERS * sizeof *settings);
            Det_Int(digest, G_IsHunted(&settings[seat]));
            DET_ADD(digest, g_localPlayerProfiles);
            DET_ADD(digest, cues);
        }
    }
    DET_ADD(digest, g_gameSettings.counters.m_CTFMode);
    DET_ADD(digest, g_gameSettings.counters.m_FragTagMode);
}

static void controller_profile(const DetRun *run, Digest *digest) {
    static ControllerProfile profile;

    for (int i = 0; i < IN_PLAYERS; ++i) {
        const bool absent = (run->width / (1u << (unsigned)i)) % 2u != 0;
        g_controllerQueryStatus[i].errno_ = absent ? IN_CONT_NO_CONTROLLER : 0;
    }
    for (int port = 0; port <= IN_PLAYERS; ++port) {
        memset(&profile, run->poison, sizeof profile);
        Det_Int(digest, Ovlgame_ResetControllerProfile(&profile, port));
        DET_ADD(digest, profile.port);
        DET_ADD(digest, profile.connected);
        DET_ADD(digest, profile.pakActive);
        DET_ADD(digest, profile.mode);
        DET_ADD(digest, profile.reset);
        DET_ADD(digest, profile.position);
        DET_ADD(digest, profile.stickX);
        DET_ADD(digest, profile.stickY);
        DET_ADD(digest, profile.previousStickX);
        DET_ADD(digest, profile.previousStickY);
        DET_ADD(digest, profile.inputPreviousButtons);
        DET_ADD(digest, profile.inputButtons);
        DET_ADD(digest, profile.inputHistory);
        DET_ADD(digest, profile.pakAmount);
        DET_ADD(digest, profile.pakTimer);
        for (int i = 0; i < 32; ++i) {
            DET_ADD(digest, profile.buttonHistory[i].taps);
            DET_ADD(digest, profile.buttonHistory[i].age);
            DET_ADD(digest, profile.buttonHistory[i].repeat);
            DET_ADD(digest, profile.buttonHistory[i].held);
        }
    }
}

static void add_session(Digest *digest, const GameSession *session) {
    DET_ADD(digest, session->phase);
    DET_ADD(digest, session->target);
    DET_ADD(digest, g_gameSettings.counters.first);
    DET_ADD(digest, g_gameSettings.counters.transitionActive);
}

/** The match clock, which only a restart of the clock writes. */
static void add_clock(Digest *digest) {
    DET_ADD(digest, g_gameSettings.counters.m_GameTimeSeconds);
    DET_ADD(digest, g_gameSettings.counters.m_GameTimeMinutes);
}

static void session_modes(const DetRun *run, Digest *digest) {
    static GameSession session;
    /* A placed object table of two empty sections: no key finds a spawn. */
    static struct {
        u32 count, first, second, total;
        s32 keys[2], objects[2];
    } placed = {2, 16, 24, 32, {0, 0}, {0, 0}};

    memset(&session, run->poison, sizeof session);
    memset(&g_gameSettings, run->poison, sizeof g_gameSettings);
    g_world.placedObjectTable = &placed;
    g_gameSession.menu[0].m_ActiveList.head = 0;
    Rumble_InitPoolNodes((char *)&g_controllerRumblePool, g_controllerRumbleNodes, 8);

    Test_Roles(ROLES_FRAG_TAG);
    Match_ResetMatchControllerState((char *)&session);
    DET_ADD(digest, g_gameSettings.counters.teams);
    Test_Check(!G_FragTagRuns() && !G_CaptureRuns(), "the reset ends the roles");
    add_session(digest, &session);
    Match_ResetGameClockAndSelectSpawn(&session);
    DET_ADD(digest, session.selector);
    DET_ADD(digest, session.selectionActive);
    add_session(digest, &session);
    add_clock(digest);
    for (int i = 0; i < 4; ++i) {
        g_gameSettings.local = i % 2;
        g_gameSettings.counters.transitionActive = i / 2;
        Match_StartMatchTransition(&session, (s32)run->width);
        DET_ADD(digest, session.selector);
        DET_ADD(digest, session.selectionActive);
        add_session(digest, &session);
        add_clock(digest);
    }
    Det_Int(digest, run->height);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
}

int main(void) {
    Det_Check("pickups", pickups);
    Det_Check("controller profile", controller_profile);
    Det_Check("session modes", session_modes);
    puts("determinism pickups_overlay: ok");
    return 0;
}
