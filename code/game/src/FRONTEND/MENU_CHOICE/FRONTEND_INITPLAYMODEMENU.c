#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <stddef.h>
#include <string.h>
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYERPROFILES.H"
#include "PORT/CAPTURE.H"
#include "PORT/CHEATS.H"
#include "PORT/BOOT_SEQUENCE.H"


#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ALAUXBUS_S.H"
#include "COMMON/WORLD.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/GAME_SESSION.H"
#include "FRONTEND/RANDOM_SETUPRANDOMTEAMS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/FIGHTER_SEAT.H"
extern s32 Random_AddStageOpponent(u8 *request);
extern void BeginModeTransition(GameSession *, s32);
extern int UI_ScreenOpen(int owner);
extern void TitleWhoosh_Reset(void);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern void Join_SeatJoinRequests(void);
extern void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern void Player_InitializeProfileSlot(s32);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);
extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);
extern void Stage_StartConfiguredMatch(void);


/* g_playerSettings_Achieve is the hub's player settings array, one record for each seat.
   This unit reaches them only as settings->playerSettings and declares nothing here. */

extern void Player_InitializeProfile(char *);

extern void Player_SetAchievementFlag7(char *, s32);

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotEnabledFlags ((s8 *)(ProfileStorage() + 0xe))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileUnlockGroupFlags ((u8 *)(ProfileStorage() + 0x7d))

extern void ScenarioSetup_SetCupCategory(int);
extern void Random_SetSelectedStage(s32, s32);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern s32 Control_IsControllerConnected(s32);

/* Clears the match the previous main menu left: the cup category, the stage draw, every seat and every profile that a
 * seat enabled. The main menu calls it each time it opens, through G_MenuTitleEnter. */
void G_MenuTitleEnter(void) {
    CGameStatus *counters = &g_gameSettings.counters;
    s32 i;

    ScenarioSetup_SetCupCategory(-1);
    Random_SetSelectedStage(0, 0);
    counters->humanWon = 0;
    g_gameSettings.local = 1;

    for (i = 0; i < COM_SEAT_MAX; i++) {
        { Shared_PlayerSettingsRecord *entry = &g_gameSettings.playerSettings[i];
        entry->enabled = 0;
        entry->locked = 0;
        entry->watched = 0; }
    }
    for (i = 0; i < 4; i++) {
        if (g_localPlayerProfiles[i].player >= 0 && g_profileSlotEnabledFlags[i * sizeof(Profile)] == 1) {
            Player_InitializeProfile((char *)&g_localPlayerProfiles[i]);
            g_localPlayerProfiles[i].player = -1;
            g_profileSlotEnabledFlags[i * sizeof(Profile)] = 0;
        }
        memset((char *)&g_localPlayerProfiles[i] + ((ptrdiff_t)offsetof(Profile, levelFlags[1])), 0, 5);
        Capture_SeedProfile(i, &g_localPlayerProfiles[i]);
    }
}

#include "PORT/QUICKMATCH.H"
#include "client/cl_quick_match.h"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
extern void Menu_SetQuickmatchOptionsTransition(s32 active);
void Frontend_StartQuickmatchSetup(int humans, CL_QuickMatchSetup *setup_in, int level);
extern void Join_ApplyQuickmatchBotCharacters(const int *characters, s32 count);

/* The entries of a match type's arena list the player can pick. Entry 0 is the list's own heading. */
static int quickmatch_arena_count(int kind) {
    return ScenarioSetup_GetCategoryEntryCount(kind) - 1;
}

/* The character data the draw weighs: the character's model lists its weapons by slot, and one whose slots hold melee
 * weapons alone is drawn less often. A model the world does not hold counts as armed. */
static int quickmatch_character_is_melee_only(int character) {
    const struct Model *model = Scene_FindActorDefinition(&g_world, 11, character);
    return model != 0 && Weapon_SlotsAreMeleeOnly(model->slots, 8);
}

/* Quickmatch builds the match a player would build in multiplayer, drawn at random (CL_QuickMatch_Roll): the type, a
 * discrete win condition of that type, the arena, 4 minus humans bots (FOUR BOTS has no human), every weapon switch on,
 * and four deduplicated characters drawn from all 17 playable models regardless of profile unlock state. The bots still
 * draw their difficulty tiersfrom Join_RandomizeJoinRequestEntries before Join_ApplyQuickmatchBotCharacters assigns the remaining deduplicated
 * roster ids, and Join_SeatJoinRequests seats them from slot 7 down. No scenario setup opens: the match then starts
 * through screen 25, the options image transition every hand built match ends in (Menu_DispatchOptionsTransitionEvent),
 * which lays itself out on the basic animated menu panel for Quickmatch alone and runs Stage_StartConfiguredMatch itself. */
void Frontend_StartQuickmatchPlayers(int humans) {
    CL_QuickMatchSetup setup;

    CL_QuickMatch_SetCharacterData(quickmatch_character_is_melee_only);
    if (!CL_QuickMatch_Roll(&setup, quickmatch_arena_count)) {
        return;
    }
    Frontend_StartQuickmatchSetup(humans, &setup, -1);
}

/* The next Quickmatch match after the results: a fresh draw for one player, or for bots alone after a match of bots
 * alone. */
void Frontend_StartNextQuickmatch(void) {
    Frontend_StartQuickmatchPlayers(CL_QuickMatch_Humans() == 0 ? 0 : 1);
}

static void quickmatch_seat_setup(int humans, CL_QuickMatchSetup *setup_in, int level, const RunnerMatch *runner);

/* Next Match on the pause menu of a Quickmatch match (a reshuffle): a whole new setup (map, mode, characters, bots and loadouts, drawn as a
 * Quickmatch start draws them) is seated for the same number of humans. The caller then ends the running match through
 * the pause menu's own transition, as Skip Map does, and the next match starts from the seated setup. Returns 1 when it
 * is seated. */
int Frontend_ShuffleQuickmatch(void) {
    CL_QuickMatchSetup setup;
    int humans;

    CL_QuickMatch_SetCharacterData(quickmatch_character_is_melee_only);
    if (!CL_QuickMatch_Shuffle(&setup, quickmatch_arena_count, &humans)) {
        return 0;
    }
    quickmatch_seat_setup(humans, &setup, -1, 0);
    return 1;
}

/* The bots past the first table of join requests: each joins the highest free slot with the character of its seat and a
 * difficulty tier drawn as the join requests draw theirs, one table of requests after the other. */
static void quickmatch_seat_extra_bots(const int *characters, int first, int count, int skill) {
    constexpr s32 rows = sizeof g_joinRequestEntries / sizeof g_joinRequestEntries[0];
    s32 i;

    for (i = 0; i < count; i++) {
        const s32 row = i % rows;
        const s32 left = count - i;
        u8 request[3];
        if (row == 0) {
            Join_ResetJoinRequestEntries();
            Join_RandomizeJoinRequestEntries(left < rows ? left : rows, skill);
        }
        request[0] = (u8)(characters[first + i] + 1);
        request[1] = (u8)Quickmatch_TierOrStop(g_joinRequestEntries[row].variant);
        request[2] = (u8)g_joinRequestEntries[row].word8;
        if (Random_AddStageOpponent(request) < 0) {
            G_Fatal("quickmatch: seat %d found no slot", first + (int)i);
        }
    }
}

/* Seats the match of a setup in the game settings: level is the level id to play, or -1 for the setup's arena entry of
 * its type's list. A runner match also gives its own bot count, the characters of the seats past four and its views. A
 * match of bots alone gives one view to its first bot. */
static void quickmatch_seat_setup(int humans, CL_QuickMatchSetup *setup_in, int level, const RunnerMatch *runner) {
    CL_QuickMatchSetup setup = *setup_in;
    s32 i, joined, watched;

    humans = Quickmatch_HumansOrStop(humans);
    CL_QuickMatch_NoteHumans(humans);
    setup.bots = runner ? runner->bots : QUICKMATCH_PLAYERS - humans;
    joined = setup.bots < QUICKMATCH_PLAYERS - humans ? setup.bots : QUICKMATCH_PLAYERS - humans;
    joined = joined < QUICKMATCH_JOIN_REQUESTS ? joined : QUICKMATCH_JOIN_REQUESTS;
    g_gameSettings.controllerMode = 0;
    g_gameSettings.local = 1;
    for (i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
        g_gameSettings.playerSettings[i].locked = 0;
        g_gameSettings.playerSettings[i].watched = 0;
    }
    for (i = 0; i < humans; i++) {
        Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[i];
        human->enabled = 1;
        human->slot = i;
        human->locked = 0;
        if (g_localPlayerProfiles[i].player < 0) {
            Player_InitializeProfileSlot(i);
        }
        Fighter_Seat(human, setup.characters[i]);
        human->variant = 0;
        {
            s32 w;
            struct Model *model;
            for (w = 0; w < WEAPON_COUNT; w++) {
                human->weapons[w] = 0;
                human->loadout[w] = 0;
            }
            model = Scene_FindActorDefinition(&g_world, 11, human->character);
            if (model != 0) {
                for (w = 0; w < 8; w++) {
                    const s32 weapon = Weapon_IndexOfModelId(model->slots[w]);
                    if (weapon >= 0) {
                        human->weapons[weapon] = 1;
                        human->loadout[weapon] = (u8)w;
                    }
                }
            }
        }
    }
    Join_ResetJoinRequestEntries();
    if (joined > 0) {
        Join_RandomizeJoinRequestEntries(joined, setup.skill);
        Join_ApplyQuickmatchBotCharacters(&setup.characters[humans], joined);
        Join_SeatJoinRequests();
    }
    quickmatch_seat_extra_bots(runner ? runner->characters : setup.characters, humans + joined, setup.bots - joined,
                               setup.skill);
    /* The views past the humans go to the first bots, which hold the first slots of the join order. */
    watched = runner ? runner->viewports - humans : humans == 0;
    for (i = 0; i < RUNNER_SLOTS && watched > 0; i++) {
        Shared_PlayerSettingsRecord *bot = &g_gameSettings.playerSettings[Runner_JoinSlot(i)];
        if (bot->enabled == 1 && bot->locked != 0) {
            bot->watched = 1;
            watched--;
        }
    }

    g_gameSettings.laps = (s8)setup.minutes;
    g_gameSettings.players = (s8)setup.frag_limit;
    g_gameSettings.trialScore = (s8)setup.tag_limit;
    g_gameSettings.trialOther = 0;
    g_gameSettings.firstMultiplayerWeaponEnabled = setup.weapons[0];
    for (i = 0; i < 9; i++) {
        g_gameSettings.menuToggles[i] = setup.weapons[i + 1];
    }
    TitleWhoosh_Reset();
    ScenarioSetup_SetCupCategory(-1);
    Random_SetSelectedStage(setup.kind,
                            level >= 0 ? level : ScenarioSetup_ResolveArenaFromSelection(setup.kind, setup.arena));
    CL_QuickMatch_LogPlayer(humans > 0 ? Fighter_Number(&g_gameSettings.playerSettings[0]) : -1,
                            g_gameSettings.playerSettings[0].variant, &setup);
}

/* The match of a setup, drawn or given: level is the level id to play, or -1 for the setup's arena entry of its type's
 * list. The scenario runner gives its own setup and level; a player's Quickmatch passes the draw. */
void Frontend_StartQuickmatchSetup(int humans, CL_QuickMatchSetup *setup_in, int level) {
    quickmatch_seat_setup(humans, setup_in, level, 0);
    Menu_SetQuickmatchOptionsTransition(1);
    UI_ScreenOpen(25);
}

void Frontend_StartQuickmatch(void) {
    Frontend_StartQuickmatchPlayers(1);
}

#include "FRONTEND/RANDOM_CHOOSERANDOMCHARACTER.H"
static const char runnerRule[] = "runner";

/* The runner's requests (PORT/RUNNER_MATCH.H), each through the path the cartridge or a player takes: the cheat codes
 * through the entry screen's code check, the demo through the idle demo's own seating and start, and a Quickmatch match
 * through the setup Quickmatch builds. A character of -1 is the cartridge's own random pick. */
int Frontend_RunRunnerRequest(int owner) {
    RunnerMatch match;
    RunnerMatch seated;
    CL_QuickMatchSetup setup;
    s32 i;

    if (Runner_TakeCheats()) {
        /* Opens every cheat as the unlock code does. The runner is told how many opened and which, one bit each. */
        Cheat_UnlockAll();
        u32 flags = 0;
        s32 opened = 0;
        for (i = 0; i < CHEAT_COUNT; i++) {
            if (!Cheat_Locked(i)) {
                flags |= 1u << (u32)i;
                opened++;
            }
        }
        Runner_NoteCheats(opened, (int)flags);
    }
    /* A runner scenario asks first. Otherwise a player's console command (map, demo) may have queued a match. */
    if (!Runner_TakeMatch(owner, &match)) {
        return 0;
    }
    if (match.start == RUNNER_TRIAL) {
        return Frontend_StartTrial(match.level, match.characters[0], match.boss);
    }
    G_MatchReseed();
    if (match.start == RUNNER_ATTRACT) {
        Random_SetupRunnerTeams(&match, &seated);
        Runner_NoteMatch(&seated);
        Stage_StartConfiguredMatch();
        return 1;
    }
    seated = match;
    /* A match draws for four seats at least, so one of four or fewer draws as Quickmatch always has. */
    s32 fighters = seated.humans + seated.bots;
    if (fighters < QUICKMATCH_PLAYERS) {
        fighters = QUICKMATCH_PLAYERS;
    }
    for (i = 0; i < fighters; i++) {
        s32 tries, j;
        bool taken;
        for (tries = 0; seated.characters[i] < 0 && tries < 64; tries++) {
            /* Quickmatch seats different characters: draw again on one an earlier seat holds. */
            seated.characters[i] = Random_ChooseRandomCharacter();
            for (taken = false, j = 0; j < i; j++) {
                taken = taken || seated.characters[j] == seated.characters[i];
            }
            if (taken) {
                seated.characters[i] = -1;
            }
        }
        if (seated.characters[i] < 0) {
            seated.characters[i] = Random_ChooseRandomCharacter();
        }
    }
    for (i = 0; i < (s32)sizeof setup; i++) {
        ((u8 *)&setup)[i] = 0;
    }
    setup.kind = seated.kind;
    setup.arena = 1;
    setup.minutes = seated.minutes;
    setup.frag_limit = seated.frag_limit;
    setup.tag_limit = seated.tag_limit;
    setup.skill = seated.skill;
    for (i = 0; i < CL_QUICK_COMBATANTS; i++) {
        setup.characters[i] = seated.characters[i];
    }
    for (i = 0; i < CL_QUICK_WEAPON_BYTES; i++) {
        setup.weapons[i] = 1;
    }
    for (i = 0; i < NATIVE_QUICK_RULE_CAPACITY - 1 && runnerRule[i]; i++) {
        setup.rule[i] = runnerRule[i];
    }
    Runner_NoteMatch(&seated);
    Random_PinRunnerWeapons(&seated);
    quickmatch_seat_setup(seated.humans, &setup, seated.level, &seated);
    Menu_SetQuickmatchOptionsTransition(1);
    UI_ScreenOpen(25);
    return 1;
}

/* PLAYER STATS is always on the main menu. The statistics screen reads the first active profile slot, so a menu with
 * no profile yet gets a fresh slot 0 first. The next main menu build clears it again, as it does any slot of this kind. */
void Frontend_EnsureStatsProfile(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (g_localPlayerProfiles[i].player >= 0) {
            return;
        }
    }
    Player_InitializeProfileSlot(0);
}

/* Seats the first player for the One Player row of the main menu: controller mode 3, a fresh profile slot 0 that has every
 * achievement flag set on its first creation. */
void Frontend_SeatOnePlayer(void) {
    Shared_PlayerSettingsRecord *status = g_gameSettings.playerSettings;
    s32 i;

    status->enabled = 1;
    status[0].slot = 0;
    if (g_localPlayerProfiles[0].player < 0) {
        Player_InitializeProfileSlot(0);
        for (i = 0; i < 20; i++) {
            Player_SetAchievementFlag7((char *)g_localPlayerProfiles, i);
        }
    }
    g_gameSettings.controllerMode = 3;
}

/* Seats the first player for the Trial Catalog row of the main menu: controller mode 4 and no stage preset. */
void Frontend_SeatCatalogPlayer(void) {
    Shared_PlayerSettingsRecord *status = g_gameSettings.playerSettings;

    status->enabled = 1;
    status[0].slot = 0;
    if (g_localPlayerProfiles[0].player < 0) {
        Player_InitializeProfileSlot(0);
    }
    g_gameSettings.controllerMode = 4;
    g_currentStagePreset = 0;
}

/* Enters mode 20 aimed at the title (mode 8) with phase 1 (timer 0.0f): the standard return to the title fades in with no
 * fade to black first. Returns 1 when the transition started, 0 when a fade or a mode change is already in flight. */
int Frontend_BeginTitleFade(void) {
    enum { TITLE_MODE = 8, TRANSITION_MODE = 20 };

    if (g_gameSession.phase == 2 || g_gameSession.mode == TRANSITION_MODE) {
        return 0;
    }
    BeginModeTransition(&g_gameSession, TITLE_MODE);
    g_gameSession.transitionTime = 0;
    return 1;
}

/* Starts the mode 20 fade of the cartridge toward a mode: SetTransitionTarget sets phase 2, which fades to black at 0.05
 * a built frame (20 frames), holds 5 frames, enters mode 20 and fades in over 20 frames in the target mode. Returns 1
 * when it started, 0 when a fade or a mode change is already in flight. */
int Frontend_BeginModeFade(int target) {
    extern void SetTransitionTarget(GameSession *, s32);
    enum { TRANSITION_MODE = 20 };

    if (g_gameSession.phase == 2 || g_gameSession.mode == TRANSITION_MODE) {
        return 0;
    }
    SetTransitionTarget(&g_gameSession, target);
    return 1;
}

/* Reports whether the session has landed in a mode through the mode 20 fade: the mode changed and its fade in runs. The
 * first built frame of the fade in answers 1, which is the tick the menu behind the black may change. */
int Frontend_ModeFadeLanded(int target) {
    return g_gameSession.mode == target && g_gameSession.phase == 1;
}

/* Ends the fade in of the title at once, so the main menu shows at its full light on the tick it is entered. Returns 1 when
 * the title stands clear, 0 when a fade out or a mode change is in flight, which this leaves alone. */
int Frontend_EndTitleFade(void) {
    enum { TRANSITION_MODE = 20, FADE_OUT = 2 };

    if (g_gameSession.phase == FADE_OUT || g_gameSession.mode == TRANSITION_MODE) {
        return 0;
    }
    g_gameSession.phase = 0;
    g_gameSession.timer = 1.0f;
    g_gameSession.fastFade = 0;
    return 1;
}

/* Starts the cartridge's idle demo from the title: bots alone on a drawn level. A press returns to the title and so does
 * the round timeout. Returns 1 when it started, 0 while the title mode is not standing. */
int Frontend_StartAttractDemo(void) {
    enum { TITLE_MODE = 8, FADE_OUT = 2 };

    if (g_gameSession.mode != TITLE_MODE || g_gameSession.phase == FADE_OUT) {
        return 0;
    }
    Random_SetupRandomTeams();
    Stage_StartConfiguredMatch();
    /* Opens the sequence that takes the press which ends the demo. */
    G_SequenceBegin();
    return 1;
}

/* Tells whether the first profile has finished a one player trial, which a new game would clear. */
int Frontend_HasPlayedLevels(void) {
    const unsigned char *played = ProfileStorage() + 0x7e;
    int i;

    for (i = 0; i < 5; i++) {
        if (played[i] != 0) {
            return 1;
        }
    }
    return 0;
}

/* Clears the five played level flags of the first profile, as the Reset row of the paired choices does. */
void Frontend_ResetPlayedLevels(void) {
    memset((char *)(ProfileStorage() + 0x7e), 0, 5);
}

void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
