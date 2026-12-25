/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A level from load to teardown over the real units: the pad session, the cameras, the match
 * counters and clock, the transition into the match and the player pool. Every run starts over
 * memory filled with a byte of its own, and a level loaded after another equals the same level
 * loaded alone. */
#include "COMMON/CONTROLLER_SESSION_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "digest.h"
#include "level_seam.h"

typedef struct MatchRules {
    s32 mode;
    s32 fragTag;
    s32 teams;
    s32 captureTheFlag;
} MatchRules;

extern void Confirming_InitMatchCounters(f32 duration, const MatchRules *rules);
extern void Match_ResetMatchControllerState(char *match);
extern void Match_ResetGameClockAndSelectSpawn(GameSession *session);
extern void Match_StartMatchTransition(GameSession *session, s32 key);
extern void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active);
extern void Player_ResetMenuPool(void *record);
extern void Pools_ResetPlayers(void *owner);
extern void Pools_ResetActorPools(void *owner, s32 count);
extern void Gsky_ReleaseMessageBuffer(void *owner);
extern s32 g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
extern float g_confirmationDialogTimeScale;

Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
struct ControllerProfile g_controllerProfiles[4];
struct ControllerProfile g_combinedControllerProfile;
struct RumbleNodePoolView g_controllerRumblePool;
extern char g_botControllerProfile[];

enum { PLAYERS = 4, PLACED = 6, SCREEN_LINES = 16 };
/* SCREEN_LINES is the number of text lines Pools_ResetActorPools asks the screen storage for. */

static Digest s_digest;
static struct {
    s32 tag, count;
    s32 keys[PLACED];
} s_keys = {0, PLACED, {1, 2, 2, 5, 5, 9}};
static struct {
    s32 tag, count;
    Shared_Placed objects[PLACED];
} s_placed = {
    0, PLACED, {{.kind = 1}, {.kind = 2}, {.kind = 3}, {.kind = 4}, {.kind = 5}, {.kind = 6}}};

/* The pack table around both sections: their count, their offsets and the total size. */
static const u32 s_placedTable[4] = {2, 16, 16 + sizeof s_keys, 16 + sizeof s_keys + sizeof s_placed};

void Seam_NoteInt(int64_t value) {
    digest_int(&s_digest, value);
}

void *Test_PackSection(int32_t section) {
    return section == 0 ? (void *)&s_keys : (void *)&s_placed;
}

void Test_InitInput(void *tuning, const void *profile) {
    int which = -1;

    for (int i = 0; i < 4; i++) {
        which = profile == &g_controllerProfiles[i] ? i : which;
    }
    which = profile == (const void *)g_botControllerProfile ? 4 : which;
    Test_Check(tuning != nullptr && which >= 0, "a player reads a pad or the bot profile");
    digest_int(&s_digest, which);
}

void Test_ResetForRound(void *player, int32_t character) {
    (void)player;
    digest_int(&s_digest, character);
}

static void reset_memory(unsigned char fill) {
    memset(&g_gameSettings, fill, sizeof g_gameSettings);
    memset(&g_gameSession, fill, sizeof g_gameSession);
    memset(&g_world, fill, sizeof g_world);
    memset(g_controllerProfiles, fill, sizeof g_controllerProfiles);
    memset(&g_combinedControllerProfile, fill, sizeof g_combinedControllerProfile);
    /* The session is zeroed memory at boot, so its pool and camera owner hold no block yet. */
    memset(g_gameSession.menu, 0, sizeof g_gameSession.menu);
    g_gameSession.players->allocation = nullptr;
}

static void digest_profile(const struct ControllerProfile *profile) {
    digest_int(&s_digest, profile->port);
    digest_int(&s_digest, profile->connected);
    digest_int(&s_digest, profile->pakActive);
    digest_int(&s_digest, profile->mode);
    digest_int(&s_digest, profile->reset);
    digest_int(&s_digest, profile->stickX + profile->stickY + profile->previousStickX +
                              profile->previousStickY);
    digest_int(&s_digest, profile->inputButtons);
    digest_int(&s_digest, profile->inputPreviousButtons);
    digest_int(&s_digest, profile->inputPressedButtons);
    for (int i = 0; i < 32; i++) {
        digest_int(&s_digest, profile->buttonHistory[i].taps);
        digest_int(&s_digest, profile->buttonHistory[i].age);
        digest_int(&s_digest, profile->buttonHistory[i].repeat);
        digest_int(&s_digest, profile->buttonHistory[i].held);
    }
    digest_float(&s_digest, profile->pakAmount);
    digest_float(&s_digest, profile->pakTimer);
}

static void open_pad_session(int pads) {
    const s16 first = Ovlgame_InitializeControllerSession();
    int lowest = -1, count = 0;

    for (int i = 3; i >= 0; i--) {
        if (((unsigned)pads >> (unsigned)i) & 1u) {
            lowest = i;
            count++;
        }
        digest_profile(&g_controllerProfiles[i]);
    }
    Test_Check(first == lowest, "the session opens on the lowest plugged pad");
    digest_int(&s_digest, count);
    digest_profile(&g_combinedControllerProfile);
}

static void digest_camera(const GameplayCamera *camera) {
    digest_float(&s_digest, camera->viewWidth);
    digest_float(&s_digest, camera->viewHeight);
    for (int i = 0; i < 2; i++) {
        digest_bytes(&s_digest, camera->viewports[i].vscale, sizeof camera->viewports[i].vscale);
        digest_bytes(&s_digest, camera->viewports[i].vtrans, sizeof camera->viewports[i].vtrans);
    }
    digest_int(&s_digest, camera->lastKey);
    digest_int(&s_digest, camera->fogNear);
    digest_int(&s_digest, camera->kickStep);
    digest_float(&s_digest, camera->farPlane);
    digest_float(&s_digest, camera->verticalFieldOfView);
    digest_bytes(&s_digest, camera->viewProjection, sizeof camera->viewProjection);
}

static void load_cameras(const Case *input, int players) {
    struct ScreenMessageOwner *screen = g_gameSession.players;

    g_hudReferenceViewportWidth = input->width;
    g_hudReferenceViewportHeight = input->height;
    Pools_ResetActorPools(screen, players);
    Test_Check(screen->count == players && screen->available.count == players &&
                   screen->active.count == 0,
               "every player has a free camera");
    Test_Check(screen->entryList.count == 8 && screen->activeMessages.count == SCREEN_LINES,
               "the lists are full");
    digest_camera(&screen->rendering);
    for (int i = 0; i < players; i++) {
        digest_int(&s_digest, screen->actors[i].index);
    }
    for (int i = 0; i < 8; i++) {
        digest_float(&s_digest, screen->entries[i].m_Radius);
    }
}

static void digest_counters(void) {
    const CGameStatus *state = &g_gameSettings.counters;

    digest_float(&s_digest, state->m_GameTimeFifteenth);
    digest_float(&s_digest, state->m_GameTimeSeconds);
    digest_float(&s_digest, state->m_GameTimeMinutes);
    digest_float(&s_digest, state->m_GameTimeHours);
    digest_float(&s_digest, state->timeLimit);
    digest_int(&s_digest, state->mode);
    digest_int(&s_digest, state->elapsed);
    digest_int(&s_digest, state->state);
    digest_int(&s_digest, state->teams);
    digest_int(&s_digest, state->round);
    for (int i = 0; i < 5; i++) {
        digest_int(&s_digest, state->scores[i]);
        digest_int(&s_digest, state->counts[i]);
    }
    digest_int(&s_digest, state->m_bFragTagOn);
    digest_int(&s_digest, state->mask);
    digest_int(&s_digest, state->m_bCTFOn);
    digest_int(&s_digest, state->m_CTFPlayerWithFlag);
    digest_int(&s_digest, state->first);
    digest_int(&s_digest, state->transitionActive);
}

/* The fade a step of the load asked for. */
static void digest_fade(void) {
    digest_int(&s_digest, g_gameSession.phase);
    digest_int(&s_digest, g_gameSession.target);
}

/* The fade and the spawn choice, once the clock reset or the transition has written them. */
static void digest_session(void) {
    digest_fade();
    digest_int(&s_digest, g_gameSession.selector);
    digest_int(&s_digest, g_gameSession.selectionActive);
}

static void start_match(const Case *input, int level) {
    const MatchRules rules = {level % 4, level % 2, level / 2 % 2, level / 4 % 2};
    const f32 minutes = (f32)(1 + level);
    const s32 key = level % 2 ? 5 : 7;

    g_confirmationDialogTimeScale = (f32)input->rate;
    Confirming_InitMatchCounters(minutes, &rules);
    Test_Check(g_gameSettings.counters.timeLimit == minutes * (f32)input->rate &&
                   g_gameSettings.counters.round == 0,
               "new rules set the limit in ticks and clear the rounds");
    Match_ResetMatchControllerState((char *)&g_gameSession);
    Test_Check(g_gameSession.phase == 2 && g_gameSession.target == 1,
               "the reset session fades to the menu");
    digest_fade();
    g_world.placedObjectTable = (void *)s_placedTable;
    Match_ResetGameClockAndSelectSpawn(&g_gameSession);
    digest_session();
    g_gameSettings.local = 1;
    g_gameSettings.counters.transitionActive = level % 2;
    Match_StartMatchTransition(&g_gameSession, key);
    Test_Check(g_gameSession.selector == (key == 5 ? 5 : 0),
               "a key with no placed object selects none");
    Test_Check(g_gameSession.target == (level % 2 ? 13 : 12),
               "a pending transition picks the mode");
    digest_session();
    digest_counters();
}

static int list_of(const IntrusiveList *list, const SharedPlayer *players) {
    int walked = 0;

    for (const SharedPlayer *at = list->head; at != nullptr && walked <= PLAYERS; at = at->next) {
        digest_int(&s_digest, at - players);
        walked++;
    }
    Test_Check(walked == list->count, "a player list counts what it links");
    return walked;
}

static void load_players(int count, int level) {
    CPlayerPool *pool = g_gameSession.menu;

    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < PLAYERS; i++) {
        CPlayerOptions *options = (CPlayerOptions *)&g_gameSettings.playerSettings[i];

        options->active = i != 1;
        options->isBot = i == 2;
        options->controller = (s8)i;
        options->characterSkin = (s8)(level + i);
        options->character = (s8)(level % 5 + i);
    }
    g_gameSettings.local = 1;
    Player_InitializePlayerPool(pool, count, 0);
    Test_Check(pool->count == count && Seam_LiveBlocks() == 3,
               "a level holds its cameras, screen text and players");
    const SharedPlayer *players = pool->m_Players;
    const int active = list_of(&pool->m_ActiveList, players);
    Test_Check(active + list_of(&pool->m_FreeList, players) == count, "each player is in one list");
    Test_Check(active == count - (count > 1), "only an active player joins the round");
    for (int i = 0; i < count; i++) {
        const SharedPlayer *player = &players[i];

        digest_int(&s_digest, player->computerControlled);
        digest_int(&s_digest, player->controlKind);
        digest_int(&s_digest, player->playerIndex);
        digest_int(&s_digest, player->actor.renderPass);
        digest_int(&s_digest, player->projectileBase);
        digest_int(&s_digest, player->killHistoryIndex);
        digest_int(&s_digest, player->score);
        digest_int(&s_digest, player->forceMarkerCounter);
        Test_Check(player->actor.behavior.animation == (const void *)player && player->score == 0,
                   "a player starts clean");
    }
    digest_int(&s_digest, g_gameSettings.counters.m_FragTagMode);
    digest_int(&s_digest, g_gameSettings.counters.m_CTFMode);
}

static void unload_level(void) {
    Player_InitializePlayerPool(g_gameSession.menu, 0, 0);
    Pools_ResetActorPools(g_gameSession.players, 0);
    Test_Check(g_gameSession.menu[0].m_pmePlayers == nullptr &&
                   g_gameSession.menu[0].m_Players == nullptr && g_gameSession.menu[0].count == 0 &&
                   g_gameSession.menu[0].m_ActiveList.count == 0,
               "an unloaded pool holds nobody");
    Test_Check(Seam_LiveBlocks() == 1 && g_gameSession.players->allocation == nullptr,
               "an unloaded level keeps the screen text alone");
}

/* Leaves the marks of a played match in everything the next load owns. */
static void play_level(void) {
    CGameStatus *state = &g_gameSettings.counters;
    SharedPlayer *players = g_gameSession.menu[0].m_Players;

    state->m_GameTimeSeconds = 41.0f;
    state->round = 3;
    state->scores[4] = 9;
    state->counts[0] = 8;
    state->m_CTFPlayerWithFlag = 2;
    state->first = 1;
    g_gameSession.selectionActive = 1;
    players[0].score = 77;
    g_gameSession.players->rendering.fogNear = 3;
}

/* Loads one level and digests what the load alone wrote. */
static uint64_t load_level(const Case *input, int level) {
    const int players = 1 + level % PLAYERS;
    const Digest before = s_digest;

    s_digest = digest_start();
    load_cameras(input, players);
    start_match(input, level);
    load_players(players, level);
    const uint64_t loaded = s_digest.value;

    s_digest = before;
    digest_bytes(&s_digest, &loaded, sizeof loaded);
    return loaded;
}

static uint64_t run(const Case *input, unsigned char fill) {
    const int pads = 1 + input->index % 15, level = input->index / RATES, next = level + 1;
    uint64_t alone;

    s_digest = digest_start();
    reset_memory(fill);
    Seam_Reset((uint32_t)input->index, pads, fill);
    open_pad_session(pads);
    /* The boot order of the game: the camera owner, the menu pool, then an empty level. */
    g_hudReferenceViewportWidth = input->width;
    g_hudReferenceViewportHeight = input->height;
    Pools_ResetPlayers(g_gameSession.players);
    digest_camera(&g_gameSession.players->rendering);
    Player_ResetMenuPool(g_gameSession.menu);
    Player_InitializePlayerPool(g_gameSession.menu, 0, 0);
    alone = load_level(input, next);
    unload_level();

    load_level(input, level);
    play_level();
    unload_level();
    Seam_Reset((uint32_t)input->index, pads, fill);
    Test_Check(load_level(input, next) == alone,
               "a level loaded after a match equals the same level loaded alone");
    unload_level();
    Gsky_ReleaseMessageBuffer(g_gameSession.players);
    Test_Check(Seam_LiveBlocks() == 0, "no block outlives the run");
    return s_digest.value;
}

int main(void) {
    digest_matrix(run, "level_lifecycle");
    return 0;
}
