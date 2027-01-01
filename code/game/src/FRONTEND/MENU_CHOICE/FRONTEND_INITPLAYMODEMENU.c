#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PLAYERPROFILES.H"
#include "PORT/ARENA_ROTATION.H"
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
#include "PORT/FIGHTER_MELEE.H"
#include "PORT/FIGHTER_SEAT.H"
#include "motech/status.h"
#include "ui/screens/title_state.h"
#include "FRONTEND/MENU_CHOICE/FRONTEND_INITPLAYMODEMENU.H"
extern void BeginModeTransition(GameSession *, s32);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern void Join_SpreadJoinRequestEntries(s32 count);
extern void Join_SeatJoinRequests(void);
extern void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern void Player_InitializeProfileSlot(s32);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void Scene_CopyLevelName(Shared_World *, s32, char *, s32);
extern void Stage_StartConfiguredMatch(void);


/* g_playerSettings_Achieve is the hub's player settings array, one record for each seat.
   This unit reaches them only as settings->playerSettings and declares nothing here. */

extern void Player_InitializeProfile(char *);

extern void Player_SetAchievementFlag7(char *, s32);

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotEnabledFlags ((s8 *)(ProfileStorage() + 0xe))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileUnlockGroupFlags ((u8 *)(ProfileStorage() + 0x7d))

extern void Random_SetSelectedStage(s32, s32);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern s32 Control_IsControllerConnected(s32);

/* The player's match options an idle demo draws over, held until the demo ends. */
static struct {
    bool held;
    u8 first_weapon, toggles[9];
    s8 laps, players, tags, flags;
} demo_options;

static void demo_hold_options(void) {
    if (demo_options.held) {
        return;
    }
    demo_options.held = true;
    demo_options.first_weapon = g_gameSettings.firstMultiplayerWeaponEnabled;
    memcpy(demo_options.toggles, g_gameSettings.menuToggles, sizeof demo_options.toggles);
    demo_options.laps = g_gameSettings.laps;
    demo_options.players = g_gameSettings.players;
    demo_options.tags = g_gameSettings.trialScore;
    demo_options.flags = g_gameSettings.trialOther;
}

/* Gives the player's match options back. Every end of the idle demo calls it. */
void Frontend_EndAttractDemo(void) {
    if (!demo_options.held) {
        return;
    }
    demo_options.held = false;
    g_gameSettings.firstMultiplayerWeaponEnabled = demo_options.first_weapon;
    memcpy(g_gameSettings.menuToggles, demo_options.toggles, sizeof demo_options.toggles);
    g_gameSettings.laps = demo_options.laps;
    g_gameSettings.players = demo_options.players;
    g_gameSettings.trialScore = demo_options.tags;
    g_gameSettings.trialOther = demo_options.flags;
}

/* Clears the match the previous main menu left: the rotation, the stage draw, every seat and every profile that a
 * seat enabled. The main menu calls it each time it opens, through G_MenuTitleEnter. */
void G_MenuTitleEnter(void) {
    CGameStatus *counters = &g_gameSettings.counters;
    s32 i;

    Frontend_EndAttractDemo();
    Rotation_End();
    Random_SetSelectedStage(0, 0);
    counters->humanWon = 0;
    g_gameSettings.local = 1;

    for (i = 0; i < COM_SEAT_MAX; i++) {
        { Shared_PlayerSettingsRecord *entry = &g_gameSettings.playerSettings[i];
        entry->enabled = 0;
        entry->locked = 0;
        entry->watched = 0; }
    }
    for (i = 0; i < IN_PLAYERS; i++) {
        if (g_localPlayerProfiles[i].player >= 0 && g_profileSlotEnabledFlags[(size_t)i * sizeof(Profile)] == 1) {
            Player_InitializeProfile((char *)&g_localPlayerProfiles[i]);
            g_localPlayerProfiles[i].player = -1;
            g_profileSlotEnabledFlags[(size_t)i * sizeof(Profile)] = 0;
        }
        memset((char *)&g_localPlayerProfiles[i] + ((ptrdiff_t)offsetof(Profile, levelFlags[1])), 0, 5);
        Capture_SeedProfile(i, &g_localPlayerProfiles[i]);
    }
}

#include "PORT/QUICKMATCH.H"
#include "client/cl_quick_match.h"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "assets/pack_cast.h"
#include "ui/menu_transition.h"
#include "ui/screens/pause_ids.h"
extern const Pack_Arena *Setup_PackArena(int index);
void Frontend_StartQuickmatchSetup(int humans, CL_QuickMatchSetup *setup_in, int level);
extern void Join_ApplyQuickmatchBotCharacters(const int *characters, s32 count);

/* The arena lists of the four match types. Together they name every level of the cartridge once. The arenas of Frag Tag come
 * first, so an arena has one number in every type, and a draw that bars the number of the match before never gives its level
 * again. */
enum { QUICKMATCH_ARENA_LISTS = 4 };
static const int s_quickmatchLists[QUICKMATCH_ARENA_LISTS] = {QUICK_MATCH_KIND_FRAG_TAG, QUICK_MATCH_KIND_CTF,
                                                              QUICK_MATCH_KIND_INDIVIDUAL, QUICK_MATCH_KIND_TEAM};

static_assert((int)EQUIP_ITEMS == (int)CL_QUICK_RACK_POOL && (int)EQUIP_GUN_COLUMNS == (int)CL_QUICK_RACK_WEAPONS,
              "a drawn rack names the items of the loadout page");

/* The entries of an arena list the player can pick. Entry 0 is the list's own heading. */
static int quickmatch_list_entries(int list) {
    return ScenarioSetup_GetCategoryEntryCount(list) - 1;
}

/* A match type is the mode of a pack arena with its number. */
static_assert((int)QUICK_MATCH_KIND_CTF == (int)PACK_MODE_FLAG);
static_assert((int)QUICK_MATCH_KIND_FRAG_TAG == (int)PACK_MODE_TAG);
static_assert((int)QUICK_MATCH_KIND_INDIVIDUAL == (int)PACK_MODE_FRAG);
static_assert((int)QUICK_MATCH_KIND_TEAM == (int)PACK_MODE_TEAM);

/* The pack arenas that loaded and list a match type. */
static int pack_arena_count(int kind) {
    const Pack_Arena *pack;
    int count = 0;

    for (int i = 0; (pack = Setup_PackArena(i)) != nullptr; i++) {
        count += Pack_ArenaPlays(pack, (Pack_Mode)kind);
    }
    return count;
}

/* The level id of a one based entry of them. */
static s32 pack_arena_level(int kind, int entry) {
    const Pack_Arena *pack;
    int left = entry;

    for (int i = 0; (pack = Setup_PackArena(i)) != nullptr; i++) {
        if (Pack_ArenaPlays(pack, (Pack_Mode)kind) && --left == 0) {
            return (s32)pack->level;
        }
    }
    G_Fatal("no pack arena is entry %d of match type %d", entry, kind);
}

/* The arenas Quickmatch draws from: every level of the cartridge, whichever type lists it, then every pack arena that
 * lists the type. Frag Tag draws from its own list alone. Those are the levels with the platforms that free the monkey, which
 * no other level and no pack arena has. The custom game still offers the type on each arena that lists it. */
static int quickmatch_arena_count(int kind) {
    int count = 0;

    if (kind == QUICK_MATCH_KIND_FRAG_TAG) {
        return quickmatch_list_entries(QUICK_MATCH_KIND_FRAG_TAG);
    }
    for (int i = 0; i < QUICKMATCH_ARENA_LISTS; i++) {
        count += quickmatch_list_entries(s_quickmatchLists[i]);
    }
    return count + pack_arena_count(kind);
}

/* The level id of a one based entry of that pool. */
static s32 quickmatch_arena_level(int kind, int arena) {
    int entry = arena;

    for (int i = 0; i < QUICKMATCH_ARENA_LISTS; i++) {
        const int entries = quickmatch_list_entries(s_quickmatchLists[i]);
        if (entry <= entries) {
            return ScenarioSetup_ResolveArenaFromSelection(s_quickmatchLists[i], entry);
        }
        entry -= entries;
    }
    return pack_arena_level(kind, entry);
}

/* The pack fighters Quickmatch draws from. One that did not load keeps its place and is never drawn. */
static int quickmatch_pack_fighters(void) {
    return (int)Pack_CastCount();
}

static int quickmatch_pack_fighter(int place) {
    const Pack_Character *character = Pack_CastAt((size_t)place);
    return character && Pack_CharacterOffered(character) ? PACK_CHARACTER_FIRST + place : -1;
}

/* Hands the draw its readers of the fighters. One with melee weapons alone is drawn less often. */
static void quickmatch_register_fighters(void) {
    CL_QuickMatch_SetCharacterData(Fighter_IsMeleeOnly);
    CL_QuickMatch_SetPackFighters(quickmatch_pack_fighters, quickmatch_pack_fighter);
    CL_QuickMatch_SetPackWeapons(Equip_PackWeapons);
}

/* Quickmatch builds the match a player would build in multiplayer, drawn at random (CL_QuickMatch_Roll): the type, a
 * discrete win condition of that type, an arena that plays it, every weapon switch on, a loadout for each human and deduplicated
 * fighters. The player chose the humans and the bots. Every level, weapon and fighter of the cartridge and of the
 * packs is in the draw, whatever the profile has unlocked. The bots take their difficulty tiers from
 * quickmatch_deal_tiers before Join_ApplyQuickmatchBotCharacters assigns the remaining deduplicated fighters,
 * and Join_SeatJoinRequests seats them in the join order. No scenario setup opens: the match then starts
 * through G_PauseStartQuickmatch, with no notice before it. */
void Frontend_StartQuickmatchPlayers(int humans, int bots) {
    CL_QuickMatchSetup setup;

    quickmatch_register_fighters();
    if (!CL_QuickMatch_Roll(&setup, quickmatch_arena_count)) {
        return;
    }
    setup.bots = bots;
    Frontend_StartQuickmatchSetup(humans, &setup, -1);
}

/* The next Quickmatch match after the results: a fresh draw for as many humans and bots. */
void Frontend_StartNextQuickmatch(void) {
    Frontend_StartQuickmatchPlayers(CL_QuickMatch_Humans(), CL_QuickMatch_Bots());
}

static void quickmatch_seat_setup(int humans, CL_QuickMatchSetup *setup_in, int level, const RunnerMatch *runner);

/* Skip Map on the pause menu of a Quickmatch match (a reshuffle): a whole new setup (map, mode, characters, bots and loadouts, drawn as a
 * Quickmatch start draws them) is seated for the same number of humans and bots. The caller then ends the running match through
 * the pause menu's own transition, and the next match starts from the seated setup. Returns 1 when it
 * is seated. */
int Frontend_ShuffleQuickmatch(void) {
    CL_QuickMatchSetup setup;
    int humans;

    quickmatch_register_fighters();
    if (!CL_QuickMatch_Shuffle(&setup, quickmatch_arena_count, &humans)) {
        return 0;
    }
    quickmatch_seat_setup(humans, &setup, -1, 0);
    return 1;
}

/* Gives a seat the weapons its character lists, each at the level of its slot. */
static void quickmatch_arm_own(Shared_PlayerSettingsRecord *human) {
    const struct Model *model = Scene_FindActorDefinition(&g_world, 11, human->character);

    memset(human->weapons, 0, sizeof human->weapons);
    memset(human->loadout, 0, sizeof human->loadout);
    memset(human->packWeapons, 0, sizeof human->packWeapons);
    human->drawnRack = 0;
    for (s32 slot = 0; model != 0 && slot < 8; slot++) {
        const s32 weapon = Weapon_IndexOfModelId(model->slots[slot]);
        if (weapon >= 0) {
            human->weapons[weapon] = 1;
            human->loadout[weapon] = (u8)slot;
        }
    }
}

/* Deals the difficulty tiers of the join requests. A drawn match at the middle skill, the one Quickmatch
 * plays at, spreads them evenly. Any other skill, and a runner match, spends the points of the skill as the match options
 * do. */
static void quickmatch_deal_tiers(int count, int skill, bool drawn) {
    enum { MIDDLE_SKILL = (QUICK_MATCH_SKILL_MIN + QUICK_MATCH_SKILL_MAX) / 2 };

    if (drawn && skill == MIDDLE_SKILL) {
        Join_SpreadJoinRequestEntries(count);
    } else {
        Join_RandomizeJoinRequestEntries(count, skill);
    }
}

/* Seats the match of a setup in the game settings: level is the level id to play, or -1 for the setup's arena entry. Each
 * human takes the loadout drawn for the seat, and a character with a fixed loadout keeps its own. A runner match also gives
 * its own views, and its humans keep the weapons of their
 * characters. A match of bots alone gives one view to its first bot. */
static void quickmatch_seat_setup(int humans, CL_QuickMatchSetup *setup_in, int level, const RunnerMatch *runner) {
    CL_QuickMatchSetup setup = *setup_in;
    s32 i, watched;

    humans = Quickmatch_HumansOrStop(humans);
    CL_QuickMatch_NoteFighters(humans, setup.bots);
    g_gameSettings.controllerMode = 0;
    g_gameSettings.local = 1;
    for (i = 0; i < COM_SEAT_MAX; i++) {
        g_gameSettings.playerSettings[i].enabled = 0;
        g_gameSettings.playerSettings[i].locked = 0;
        g_gameSettings.playerSettings[i].watched = 0;
        g_gameSettings.playerSettings[i].controlMode = 0; /* a boss of the Trial before had the seat, and a boss goes by another name */
    }
    for (i = 0; i < humans; i++) {
        Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[i];
        human->enabled = 1;
        human->slot = (u8)i;
        human->locked = 0;
        if (g_localPlayerProfiles[i].player < 0) {
            Player_InitializeProfileSlot(i);
        }
        Fighter_Seat(human, setup.characters[i]);
        human->variant = 0;
        if (runner || Equip_IsFixed(human->character)) {
            quickmatch_arm_own(human);
        } else {
            Equip_ArmDrawn(human, setup.racks[i]);
        }
    }
    Join_ResetJoinRequestEntries();
    if (setup.bots > 0) {
        quickmatch_deal_tiers(setup.bots, setup.skill, runner == nullptr);
        Join_ApplyQuickmatchBotCharacters(&setup.characters[humans], setup.bots);
        Join_SeatJoinRequests();
    }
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
    G_TeamsClear(); /* those of the Create Match before are not of this one */
    menu_sweep_reset(MENU_COVER_MAIN);
    Rotation_End();
    Random_SetSelectedStage(setup.kind, level >= 0 ? level : quickmatch_arena_level(setup.kind, setup.arena));
    CL_QuickMatch_LogPlayer(humans > 0 ? Fighter_Number(&g_gameSettings.playerSettings[0]) : -1,
                            g_gameSettings.playerSettings[0].variant, &setup);
}

/* Starts the match a setup seated as a Quickmatch. A refused start leaves the menu as it was and is named on stderr. */
static void start_seated_quickmatch(void) {
    const int status = G_PauseStartQuickmatch();
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "quick-match: the match start was refused, status %d\n", status);
    }
}

/* The match of a drawn setup: level is the level id to play, or -1 for the setup's arena entry. */
void Frontend_StartQuickmatchSetup(int humans, CL_QuickMatchSetup *setup_in, int level) {
    quickmatch_seat_setup(humans, setup_in, level, 0);
    start_seated_quickmatch();
}

void Frontend_StartQuickmatch(void) {
    Frontend_StartQuickmatchPlayers(1, QUICK_MATCH_BOTS);
}

#include "FRONTEND/RANDOM_CHOOSERANDOMCHARACTER.H"
static const char runnerRule[] = "runner";
/* Opens every cheat as the unlock code does, when the runner asks. The runner is told how many opened and which, one bit each. */
static void take_cheats(void) {
    if (!Runner_TakeCheats()) {
        return;
    }
    Cheat_UnlockAll();
    u32 flags = 0;
    s32 opened = 0;
    for (s32 i = 0; i < CHEAT_COUNT; i++) {
        if (!Cheat_Locked(i)) {
            flags |= 1u << (u32)i;
            opened++;
        }
    }
    Runner_NoteCheats(opened, (int)flags);
}

/* Quickmatch seats different characters: draws again on one an earlier seat holds. */
static void draw_runner_character(RunnerMatch *seated, s32 i) {
    for (s32 tries = 0; seated->characters[i] < 0 && tries < 64; tries++) {
        seated->characters[i] = Random_ChooseRandomCharacter();
        for (s32 j = 0; j < i; j++) {
            if (seated->characters[j] == seated->characters[i]) {
                seated->characters[i] = -1;
                break;
            }
        }
    }
    if (seated->characters[i] < 0) {
        seated->characters[i] = Random_ChooseRandomCharacter();
    }
}

/* The runner's requests (PORT/RUNNER_MATCH.H), each through the path the cartridge or a player takes: the cheat codes
 * through the entry screen's code check, the demo through the idle demo's own seating and start, and a Quickmatch match
 * through the setup Quickmatch builds. A character of -1 is the cartridge's own random pick. */
int Frontend_RunRunnerRequest(int owner) {
    RunnerMatch match;
    RunnerMatch seated;
    CL_QuickMatchSetup setup;
    s32 i;

    take_cheats();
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
    if (fighters < QUICKMATCH_DRAWN) {
        fighters = QUICKMATCH_DRAWN;
    }
    for (i = 0; i < fighters; i++) {
        draw_runner_character(&seated, i);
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
    setup.bots = seated.bots;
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
    if (g_netSeam != NULL) {
        /* The arena of a network match opens at once on every machine, with no sweep before it. */
        g_netSeam->seat();
        Stage_StartConfiguredMatch();
        Control_SetControllerMode(1);
        return 1;
    }
    start_seated_quickmatch();
    return 1;
}

/* PLAYER STATS is always on the main menu. The statistics screen reads the first active profile slot, so a menu with
 * no profile yet gets a fresh slot 0 first. The next main menu build clears it again, as it does any slot of this kind. */
void Frontend_EnsureStatsProfile(void) {
    s32 i;

    for (i = 0; i < IN_PLAYERS; i++) {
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

/* Tells whether a match type plays on the levels of its own list alone. */
static bool attract_own_list(int kind) {
    return kind == QUICK_MATCH_KIND_CTF || kind == QUICK_MATCH_KIND_FRAG_TAG;
}

/* The arenas a demo of a match type may play, as the custom game offers them: both kinds of Blood Lust on every level of
 * the cartridge, Frag Tag and Capture the Flag on the levels of their own list, and each on the pack arenas that list it. */
static int attract_arena_count(int kind) {
    return attract_own_list(kind) ? quickmatch_list_entries(kind) + pack_arena_count(kind) : quickmatch_arena_count(kind);
}

static int attract_arena_level(int kind, int arena) {
    if (!attract_own_list(kind)) {
        return quickmatch_arena_level(kind, arena);
    }
    const int entries = quickmatch_list_entries(kind);
    return arena <= entries ? ScenarioSetup_ResolveArenaFromSelection(kind, arena) : pack_arena_level(kind, arena - entries);
}

/* Starts the idle demo from the title: bots alone, on a type, level, fighters and weapon set drawn apart from the demo
 * before (CL_Attract_Roll). The draw follows the seed of the run, so a pinned g_rngSeed repeats the same demos in the
 * same order. The title cuts to black, which stands until the fade in of the demo, so the rock under it never shows. A press
 * returns to the title and so does the round timeout. Returns 1 when it started, 0 while the title mode is not standing. */
int Frontend_StartAttractDemo(void) {
    enum { TITLE_MODE = 8, FADE_OUT = 2 };
    CL_AttractDraw draw;
    s32 i;

    if (g_gameSession.mode != TITLE_MODE || g_gameSession.phase == FADE_OUT) {
        return 0;
    }
    quickmatch_register_fighters();
    if (!CL_Attract_Roll(&draw, motech_engine_rng_seed(Sys_Engine()), attract_arena_count, attract_arena_level)) {
        G_Fatal("attract demo: a match type has no arena");
    }
    demo_hold_options();
    Random_SetupAttractSeats(&draw);
    g_gameSettings.firstMultiplayerWeaponEnabled = draw.weapons[0];
    for (i = 0; i < 9; i++) {
        g_gameSettings.menuToggles[i] = draw.weapons[i + 1];
    }
    /* No score or time limit: the demo's own timeout ends it. */
    g_gameSettings.trialScore = 0;
    g_gameSettings.trialOther = 0;
    CL_QuickMatch_ClearIntroOverlay();
    Rotation_End();
    Random_SetSelectedStage(draw.kind, draw.level);
    G_PauseHoldBlack(); /* before the start closes the title */
    Stage_StartConfiguredMatch();
    /* Opens the sequence that takes the press which ends the demo. */
    G_SequenceBegin();
    return 1;
}

/* The finished trials of a loaded player in the play mode in force, one player or two, or nullptr for a player it does not have. */
static u8 *finished_trials(int player) {
    enum { ONE_PLAYER = 1, TWO_PLAYERS = 2 };
    const int mode = g_gameSettings.controllerMode == TWO_PLAYERS ? TWO_PLAYERS : ONE_PLAYER;
    const bool plays = player < mode && g_localPlayerProfiles[player].player >= 0;
    return plays ? g_localPlayerProfiles[player].levelFlags[mode - 1] : nullptr;
}

/* Tells whether a loaded player has finished a trial of the play mode in force, which a new game would clear. */
int Frontend_HasPlayedLevels(void) {
    for (int player = 0; player < IN_PLAYERS; player++) {
        const u8 *finished = finished_trials(player);
        for (size_t i = 0; finished != nullptr && i < sizeof g_localPlayerProfiles[0].levelFlags[0]; i++) {
            if (finished[i] != 0) {
                return 1;
            }
        }
    }
    return 0;
}

/* Clears the finished trials of the play mode in force for every loaded player, as the Reset row of the paired choices does. */
void Frontend_ResetPlayedLevels(void) {
    for (int player = 0; player < IN_PLAYERS; player++) {
        u8 *finished = finished_trials(player);
        if (finished != nullptr) {
            memset(finished, 0, sizeof g_localPlayerProfiles[0].levelFlags[0]);
        }
    }
}

void Frontend_PrepareCustomGame(void) {
    g_gameSettings.controllerMode = 0;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
