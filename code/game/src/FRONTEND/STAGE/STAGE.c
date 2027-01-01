#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/ACTIVE.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/STAGE_PLACESTAGEOPPONENTS.H"
#include "ACHIEVE/ACHIEVE.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "FRONTEND/SCREEN.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/PACK_AUDIO.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/GAME_OPTIONS.H"
#include "motech/status.h"
#include "input/in_players.h"
#include "ui/ui_screen.h"
#include "PORT/PACK_ARMS.H"

#include "qcommon/com_format.h"
#include "qcommon/com_pakname.h"

#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/SCREEN_SWITCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "PORT/TRIAL_MATCHUP.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "COMMON/STATEPAIR.H"

/** Owner id of the in match screen the stage start opens. */
constexpr int STAGE_GAME_SCREEN = 2;

/* Prepares a match: stops the current screen, starts screen 2, resets the eight player status
   records (clearing bytes 0x94 and 0x95 and, for human slots, the team byte 0x92) while counting
   active humans, clears the match counters, and outside mode 0 looks up the stage default for the
   first active player through Achieve_CopyPreset and resets the round state. It then copies each active human's name and the five profile bytes at 0x189
   of their player record into status bytes 0x7B, 0x7D, 0x79, 0x7A and 0x82, sets the game mode (team mode 2 falls back to 1 with fewer than two
   humans) and plays a random track of the pack arena's own music, or arena music track 0x38 to 0x3B, through G_MusicArena. */







#include "COMMON/STATERECAT91.H"
#include "COMMON/LONE/g_currentStagePreset.H"
extern s32 g_selectedLevelId;

extern s32 Graphu64_NextRandom(void);


/**
 * Finds the opponents and the goal of the match.
 * @param mode The play mode, not that of a match set up by hand.
 * @param character The fighter of the first player.
 * @param starts Whether the match starts, which enters the room of a run. Its matchup only looks at the room.
 * @return The stage, or nullptr for a level that has none in the mode.
 */
static Preset *stage_of(int mode, int character, bool starts) {
    switch (mode) {
    case 1:
        return Results_OnePlayerPreset(g_selectedLevelId, character);
    case 2:
        return Achieve_CopyPreset(g_selectedLevelId, 1, 0);
    case 3:
        return Achieve_CopyPreset(g_selectedLevelId, 3, 0);
    case 4:
        return Achieve_CopyPreset(g_selectedLevelId, 2, 0);
    case PLAY_MODE_TRIALS_GRAPH:
        return starts ? TrialsMatch_Start() : TrialsMatch_Look();
    default:
        return nullptr;
    }
}

/**
 * Gives the seats of a team match of the cartridge their teams, which nobody chooses in the match: those of character select, and for
 * a match that was started another way the first two in turn, for each fighter who has none.
 */
static void side_fighters(void) {
    enum { CAPTURE_THE_FLAG = 0, TEAM_BLOOD_LUST = 3, NO_TEAM = 0xFF, SPLIT = 2 };
    const int kind = g_currentResultMode.kind;
    const bool sides = kind == CAPTURE_THE_FLAG || kind == TEAM_BLOOD_LUST;
    if (g_gameSettings.controllerMode != 0 || !sides) {
        return;
    }
    for (u32 i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        const uint32_t team = G_TeamOfSeat(i);
        if (team != TEAM_ASSIGN_NONE) {
            seat->rank = (u8)team;
        } else if (seat->enabled == 1 && seat->rank == NO_TEAM) {
            seat->rank = (u8)(i % SPLIT);
        }
    }
}

/* Clears the per-match state of every seat. */
static void ready_seats(void) {
    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *status = &g_gameSettings.playerSettings[i];
        status->controlMode = 0;
        status->active = 0;
        status->stamina = 0;
        if (status->locked == 0) {
            status->rank = 0xFF;
        }
    }
}

/* Counts the views to show: one for each person and for each watched bot. */
static s32 count_views(void) {
    s32 views = 0;

    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *status = &g_gameSettings.playerSettings[i];
        const bool viewed = status->locked == 0 || status->watched != 0;
        if (viewed && status->enabled == 1) {
            views++;
        }
    }
    return views;
}

/* Readies the preset and the opponents of a play mode, which the settings byte names. */
static void start_play_mode(u8 mode, bool starts) {
    s32 first = 0;

    while (first < COM_SEAT_MAX && g_gameSettings.playerSettings[first].enabled == 0) {
        first++;
    }
    if (first == COM_SEAT_MAX) {
        G_Fatal("stage start: no player is seated for play mode %d", (int)mode);
    }
    const Shared_PlayerSettingsRecord *status = &g_gameSettings.playerSettings[first];
    g_currentStagePreset = stage_of(mode, status->character, starts);
    /* The rule setup below reads the preset. */
    if (g_currentStagePreset == nullptr) {
        G_Fatal("stage start: level %d has no preset for play mode %d", (int)g_selectedLevelId, (int)mode);
    }
    g_gameSettings.counters.humanWon = 0;
    Stage_PlaceStageOpponents();
    if (mode == PLAY_MODE_TRIALS_GRAPH) {
        TrialsMatch_SeatLooks();
    }
}

/* Clears what the match before left and seats the players and the opponents of this one. */
static void seat_match(u8 mode, bool starts) {
    ready_seats();
    CGameStatus *match = &g_gameSettings.counters;
    match->enabled = 0;
    match->m_bPhoenixRoomActive = 0;
    g_currentStagePreset = nullptr;
    if (mode != 0) {
        start_play_mode(mode, starts);
    }
}

void Stage_SeatShown(void) {
    seat_match(((const u8 *)&g_gameSettings)[13], false);
}

/* Gives each human seat the name and the controls of its profile. */
static void apply_profiles(u8 mode) {
    for (s32 i = 0; i < IN_PLAYERS; i++) {
        Shared_PlayerSettingsRecord *status = &g_gameSettings.playerSettings[i];
        if (status->enabled != 1 || status->locked != 0) {
            continue;
        }
        /* A damaged name reads as none. The seat has room for the letters of the pak unless five or more have an accent. */
        char name[COM_PAKNAME_TEXT];
        (void)Com_PakNameDecode(g_localPlayerProfiles[i].name, name);
        Com_Text((char *)status->name, sizeof status->name, "%.*s", (int)Com_Utf8Fit(name, sizeof status->name - 1), name);
        status->rank = mode != 0 ? 0 : 0xFF;
        status->profileMode = (s8)g_localPlayerProfiles[i].setting[0];
        status->pitchMode = g_localPlayerProfiles[i].setting[1];
        status->yawSensitivity = g_localPlayerProfiles[i].setting[2];
        status->sensitivity = g_localPlayerProfiles[i].setting[3];
        status->controllerFlag = g_localPlayerProfiles[i].setting[4];
    }
}

/* Starts the music of the arena, a track of a pack arena or a drawn one. */
static void start_arena_music(void) {
    const uint32_t draw = (uint32_t)Graphu64_NextRandom();
    const uint32_t own = G_PackArenaTrack(g_selectedLevelId, draw);
    const int status_code = G_MusicArena(own != 0 ? own : draw % MUSIC_TRACK_ARENA_COUNT + MUSIC_TRACK_ARENA_FIRST);
    if (status_code != MOTECH_OK) {
        (void)fprintf(stderr, "stage start: arena music refused, status %d\n", status_code);
    }
}

void Stage_StartConfiguredMatch(void) {
    Runner_CancelRoundEnd();
    /* A match plays the same whichever menu tick starts it, so its authored frames count from here. */
    Game_AuthoredClockReset();
    G_FrontendRequestClose();
    G_ScreenSwitch(STAGE_GAME_SCREEN);
    const u8 *settings = (const u8 *)&g_gameSettings;
    /* Nothing may draw between these and the seats, or a Trial seats other rivals than its matchup showed. */
    Matchup_TakeDraws();
    G_MatchReseed();
    seat_match(settings[13], true);
    apply_profiles(settings[13]);
    /* After both places above that clear the team of a person. A mode gives each seat its team itself. */
    side_fighters();
    G_GameModeStart(g_currentResultMode.kind);
    PackArms_Reset();
    /* The run seated its ally above, and the mode gave each fighter a team. */
    TrialsFlow_ViewPartners();
    if (g_gameSettings.resolution == 2 && count_views() >= 2) {
        Frontend_RequestScreenMode(1);
    } else {
        Frontend_RequestScreenMode(g_gameSettings.resolution);
    }
    start_arena_music();
    /* The world behind the title draws numbers until the round loads. The round goes on from here. */
    Com_RngHold();
}

/**
 * Puts the partner of a Trial on the side of the human, as skilled as the typical opponent of the preset: the mean tier of its
 * opponents, where a half rounds down. A tier past the last is drawn, so it counts as the middle tier the draw gives on average.
 * With no opponent the partner takes the first tier.
 */
static void ready_partner(Shared_PlayerSettingsRecord *partner) {
    enum { SIDE_OF_HUMANS = 0, TIER_FIRST = 0, TIER_MIDDLE = 1, TIER_LAST = 2 };
    int tiers = 0;
    int opponents = 0;
    for (int i = 0; i < 7; i++) {
        const u8 *opponent = g_currentStagePreset->opponents[i];
        if (opponent[0] != 0) {
            tiers += opponent[1] > TIER_LAST ? TIER_MIDDLE : opponent[1];
            opponents++;
        }
    }
    partner->rank = SIDE_OF_HUMANS;
    partner->team = (u8)(opponents == 0 ? TIER_FIRST : (2 * tiers + opponents - 1) / (2 * opponents));
}

/**
 * Frees the seats of the opponents of the match before, readies the partner of a Trial and seats who else fights in a run.
 * @return The seats taken.
 */
static s32 free_seats(void) {
    s32 seated = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[i];
        if (Seat_IsTrialPartner(player)) {
            ready_partner(player);
        } else if (player->enabled == 1 && player->locked == player->enabled) {
            player->enabled = 0;
            player->locked = 0;
        }
    }
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        TrialsMatch_SeatOthers();
    }
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        seated += g_gameSettings.playerSettings[i].enabled == 1;
    }
    return seated;
}

/* Places the computer opponents of the stage entry g_currentStagePreset: first frees the player settings
   records still marked joined and locked, less the partner of a Trial, then for each of the entry's seven opponent records with a
   nonzero kind places it through Random_AddStageOpponent and, by kind, sets the returned slot's controlMode
   and the match counters: kind 12 sets 2 with enabled, timer 100 and cooldown -1; 13 sets 1 with
   enabled; 16 sets 2; 14 sets 1 with enabled for the first such opponent and 0 afterwards; 15 sets 1
   with enabled and clears m_nTalsetLives; any other kind sets 0 and, once a kind 15 opponent was placed,
   marks the slot active. */
extern s32 Random_AddStageOpponent(u8 *);
void Stage_PlaceStageOpponents(void) {
    CGameStatus *match;
    s32 boss;
    s32 escorted;
    s32 i;
    s32 slot;
    s32 on;
    Shared_Game *game;

    if (g_currentStagePreset == nullptr) {
        return;
    }
    boss = 0;
    escorted = 0;
    match = &g_gameSettings.counters;
    s32 seated = free_seats();
    for (i = 0; i < 7; i++) {
        on = 1;
        game = &g_gameSettings;
        if (g_currentStagePreset->opponents[i][0] == 0) {
            continue;
        }
        if (seated == RUNNER_CARTRIDGE_SLOTS) {
            break; /* a trial fights with the seats of the cartridge, so more players still meet fewer opponents */
        }
        slot = Random_AddStageOpponent(g_currentStagePreset->opponents[i]);
        if (slot < 0) {
            /* invariant: the settings have twice the slots that the seats of a trial fill */
            G_Fatal("stage start: opponent %d found no seat beside %d players", (int)i, (int)seated);
        }
        seated++;
        switch (g_currentStagePreset->opponents[i][0]) {
        case 12:
            match->enabled = on;
            (game->playerSettings + slot)->controlMode = 2;
            match->m_nBastilleShield = 100;
            match->m_nBastilleTimer = -1;
            break;
        case 13:
            match->enabled = on;
            (game->playerSettings + slot)->controlMode = (u8)on;
            break;
        case 16:
            (game->playerSettings + slot)->controlMode = 2;
            break;
        case 14:
            if (boss == 0) {
                boss = 1;
                match->enabled = on;
                (game->playerSettings + slot)->controlMode = (u8)on;
            } else {
                (game->playerSettings + slot)->controlMode = 0;
            }
            break;
        case 15:
            escorted = 1;
            match->enabled = on;
            match->m_nTalsetLives = 0;
            (game->playerSettings + slot)->controlMode = (u8)on;
            break;
        default:
            game->playerSettings[slot].controlMode = 0;
            if (escorted) {
                game->playerSettings[slot].active = (u8)on;
            }
            break;
        }
        Runner_NoteStageOpponent(g_currentStagePreset->opponents[i][0],
                                        game->playerSettings[slot].controlMode, match->m_nBastilleShield);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
