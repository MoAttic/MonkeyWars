/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quickmatch after Quickmatch from an empty profile, through the real draw and seating. Every
 * level, every fighter and every weapon of the loadout page comes up, from the cartridge and from
 * two faked packs. An entry that did not load never does. A human never gets the same five weapons
 * twice in a row, and one fighter turns up with many loadouts. The first seat gets no fighter more often than another. Then idle demo after idle demo. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/menu_transition.h"
#include "COMMON/CONTROL.H"
#include "COMMON/GAME_SESSION.H"
#include "motech/engine.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/ARENA_ROTATION.H"
#include "PORT/FIGHTER_SEAT.H"
#include "assets/pack_cast.h"
#include "client/cl_quick_match.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"

#include "../test_check.h"

enum {
    MATCHES = 8000,
    SEATS = 8,
    LEVELS = 36,
    WEAPONS = 22,
    FIRST_WEAPON_MODEL = 1219,
    CHARACTERS = 19,
    PACK_ARENAS = 3,
    HIDDEN_LEVEL = PACK_LEVEL_FIRST + 1,
    PACK_CAST = 3,
    HIDDEN_FIGHTER = PACK_CHARACTER_FIRST,
    KINDS = 3
};

extern void Frontend_StartNextQuickmatch(void);
extern void Frontend_StartQuickmatchPlayers(int humans, int bots);
extern int Frontend_ShuffleQuickmatch(void);
extern int Frontend_StartAttractDemo(void);
extern void Frontend_EndAttractDemo(void);

/* The seed of the run, as motech_engine_rng_seed tells it. */
static uint64_t s_engine_seed;
GameSession g_gameSession;
Shared_Game g_gameSettings;
struct PlayerJoinRequestEntry g_joinRequestEntries[JOIN_REQUESTS];
struct Profile g_localPlayerProfiles[IN_PLAYERS];
LevelGoal g_currentResultMode;
Shared_World g_world;

/* The yard plays both kinds of Blood Lust. The shed lists Blood Lust and Frag Tag, and plays the first alone: it has no pads. */
static constexpr uint32_t YARD_MODES = 1u << PACK_MODE_FRAG | 1u << PACK_MODE_TEAM;
static constexpr uint32_t SHED_MODES = 1u << PACK_MODE_FRAG | 1u << PACK_MODE_TAG;
static const Pack_Arena s_yard[] = {{.level = PACK_LEVEL_FIRST, .title = "yard", .modes = YARD_MODES},
                                    {.level = HIDDEN_LEVEL, .title = "pit", .modes = YARD_MODES | SHED_MODES, .hidden = true}};
static const Pack_Arena s_shed[] = {{.level = PACK_LEVEL_FIRST + 2, .title = "shed", .modes = SHED_MODES}};
static const Pack_Character s_scouts[] = {{.id = "ghost", .title = "Ghost", .hidden = true},
                                          {.id = "scout", .title = "Scout"}};
static const Pack_Character s_brutes[] = {{.id = "brute", .title = "Brute"}};
static const Pack_Additive s_packs[] = {{.id = "fixture",
                                         .arenas = s_yard,
                                         .arena_count = 2,
                                         .characters = s_scouts,
                                         .character_count = 2},
                                        {.id = "spare",
                                         .arenas = s_shed,
                                         .arena_count = 1,
                                         .characters = s_brutes,
                                         .character_count = 1}};
static struct Model s_models[CHARACTERS];

/* What the matches of a run brought up. */
static int s_levels[KINDS][PACK_LEVEL_FIRST + PACK_ARENAS];
static int s_fighters[PACK_CHARACTER_FIRST + PACK_CAST];
static int s_weapons[WEAPONS];
static int s_in_hand[WEAPONS];

/* The weapons of the first seat as one bit each. */
static uint32_t held_weapons(void) {
    uint32_t held = 0;
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        if (g_gameSettings.playerSettings[0].weapons[weapon] == 1) {
            held |= UINT32_C(1) << (unsigned)weapon;
        }
    }
    return held;
}

/* Tells whether a level of a pack loads and lists a match type. */
static bool pack_level_fits(int kind, int level) {
    if (level == PACK_LEVEL_FIRST) {
        return (YARD_MODES & 1u << (unsigned)kind) != 0;
    }
    return level == PACK_LEVEL_FIRST + 2 && kind == QUICK_MATCH_KIND_INDIVIDUAL;
}

/* The level ids a type may play: the six levels with the pads of Frag Tag, the four with the bases of Capture the Flag, or every
 * level for Blood Lust, with those of the packs that have what the type needs. */
static bool level_fits(int kind, int level) {
    if (level >= PACK_LEVEL_FIRST) {
        return pack_level_fits(kind, level);
    }
    if (kind == QUICK_MATCH_KIND_INDIVIDUAL || kind == QUICK_MATCH_KIND_TEAM) {
        return level >= 0 && level < LEVELS;
    }
    static const int pads[] = {6, 15, 21, 26, 29, 34}, bases[] = {7, 16, 23, 33};
    const bool tag = kind == QUICK_MATCH_KIND_FRAG_TAG;
    const int *const list = tag ? pads : bases;
    const size_t count = tag ? sizeof pads / sizeof pads[0] : sizeof bases / sizeof bases[0];
    for (size_t i = 0; i < count; ++i) {
        if (list[i] == level) {
            return true;
        }
    }
    return false;
}

/* The arenas of every match type over the real lists, level by level. Create Match, Quickmatch and the demo all read them. */
static void check_matrix(void) {
    for (int kind = 0; kind < MODES_KIND_FIRST; ++kind) {
        int offered[PACK_LEVEL_FIRST + PACK_ARENAS] = {0};
        for (int place = 0; place < Arenas_Count(kind); ++place) {
            const int level = (int)Arenas_Level(kind, place);
            Test_Check(level >= 0 && level < PACK_LEVEL_FIRST + PACK_ARENAS, "an arena has a level");
            ++offered[level];
        }
        for (int level = 0; level < PACK_LEVEL_FIRST + PACK_ARENAS; ++level) {
            Test_Check(offered[level] == (level_fits(kind, level) ? 1 : 0), "each arena with what the type needs once, and no other");
        }
    }
}

/* Counts the level and the fighters of the seated match, which has so many. */
static void count_match(int expected) {
    const int level = (int)g_currentResultMode.goal;
    const int kind = (int)g_currentResultMode.kind;
    Test_Check(kind == QUICK_MATCH_KIND_FRAG_TAG || kind == QUICK_MATCH_KIND_INDIVIDUAL,
               "Blood Lust or Frag Tag");
    Test_Check((level >= 0 && level < LEVELS) ||
                   (level >= PACK_LEVEL_FIRST && level < PACK_LEVEL_FIRST + PACK_ARENAS),
               "a level of the cartridge or of a pack");
    ++s_levels[kind][level];
    int seated = 0;
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        if (seat->enabled == 1) {
            const int number = Fighter_Number(seat);
            Test_Check(number >= 0 && number < PACK_CHARACTER_FIRST + PACK_CAST, "a fighter");
            ++s_fighters[number];
            ++seated;
        }
    }
    Test_Check(seated == expected, "every fighter of the match");
}

/* The next match after the results and the shuffle of the pause menu, turn about. */
/** NEW GAME asks about and clears the finished trials of the play mode in force, for each loaded player it has. */
static void check_finished_trials(void) {
    extern int Frontend_HasPlayedLevels(void);
    extern void Frontend_ResetPlayedLevels(void);
    Profile before[2];
    memcpy(before, g_localPlayerProfiles, sizeof before);
    const u8 mode = g_gameSettings.controllerMode;
    for (int players = 1; players <= 2; players++) {
        for (int i = 0; i < 2; i++) {
            g_localPlayerProfiles[i].player = 0;
            memset(g_localPlayerProfiles[i].levelFlags, 0, sizeof g_localPlayerProfiles[i].levelFlags);
            g_localPlayerProfiles[i].levelFlags[2 - players][0] = 1; /* in the other mode */
        }
        g_gameSettings.controllerMode = (u8)players;
        Test_Check(Frontend_HasPlayedLevels() == 0, "the other mode has nothing to lose");
        g_localPlayerProfiles[players - 1].levelFlags[players - 1][4] = 8;
        Test_Check(Frontend_HasPlayedLevels() == 1, "a finished trial of either player is asked about");
        Frontend_ResetPlayedLevels();
        Test_Check(Frontend_HasPlayedLevels() == 0 && g_localPlayerProfiles[0].levelFlags[2 - players][0] == 1, "and cleared in its mode alone");
    }
    g_localPlayerProfiles[1].player = -1;
    g_localPlayerProfiles[1].levelFlags[1][0] = 1;
    Test_Check(Frontend_HasPlayedLevels() == 0, "a guest keeps no trial");
    g_gameSettings.controllerMode = mode;
    memcpy(g_localPlayerProfiles, before, sizeof before);
}

static void check_rotation(void) {
    static uint32_t loadouts[MATCHES];
    int before_level = -1;
    uint32_t before = 0;
    int different = 0;
    int drawn = 0;
    int first_seat[PACK_CHARACTER_FIRST + PACK_CAST] = {0};
    CL_QuickMatch_NoteFighters(1, 3);
    for (int match = 0; match < MATCHES; ++match) {
        if (match % 2 == 0) {
            Frontend_StartNextQuickmatch();
        } else {
            Test_Check(Frontend_ShuffleQuickmatch() == 1, "a shuffled match");
        }
        count_match(4);
        Test_Check(g_currentResultMode.goal != before_level, "no level twice in a row");
        before_level = (int)g_currentResultMode.goal;

        const Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[0];
        ++first_seat[Fighter_Number(human)];
        Test_Check(human->drawnRack == !Equip_IsFixed(human->character), "a drawn rack is marked, an own one is not");
        if (Equip_IsFixed(human->character)) {
            before = 0;
            continue;
        }
        const uint32_t held = held_weapons();
        Test_Check(held != before, "no loadout twice in a row");
        before = held;
        for (int weapon = 0; weapon < WEAPONS; ++weapon) {
            s_weapons[weapon] += (held >> (unsigned)weapon & 1u) != 0;
            s_in_hand[weapon] += human->weapons[weapon] == 1 && human->loadout[weapon] == 1;
        }
        ++drawn;
        if (Fighter_Number(human) == 0) {
            bool known = false;
            for (int i = 0; i < different; ++i) {
                known = known || loadouts[i] == held;
            }
            if (!known) {
                loadouts[different++] = held;
            }
        }
    }
    Test_Check(different > 100, "one fighter turns up with many loadouts");

    for (int kind = QUICK_MATCH_KIND_FRAG_TAG; kind <= QUICK_MATCH_KIND_INDIVIDUAL; ++kind) {
        for (int level = 0; level < PACK_LEVEL_FIRST + PACK_ARENAS; ++level) {
            Test_Check((s_levels[kind][level] > 0) == level_fits(kind, level),
                       "every level that plays the type and no other");
        }
    }
    for (int i = 0; i < QUICK_MATCH_CHARACTERS; ++i) {
        Test_Check(s_fighters[QuickMatch_Characters[i]] > 0, "every cartridge fighter");
    }
    for (int number = PACK_CHARACTER_FIRST; number < PACK_CHARACTER_FIRST + PACK_CAST; ++number) {
        Test_Check((s_fighters[number] > 0) == (number != HIDDEN_FIGHTER),
                   "every pack fighter that loads");
    }
    /* The fixture gives every fighter a gun, so all weigh the same: the 17 of the cartridge and the two pack fighters that load. */
    enum { OPEN_FIGHTERS = QUICK_MATCH_CHARACTERS + PACK_CAST - 1 };
    for (int i = 0; i < OPEN_FIGHTERS; ++i) {
        const int number = i < QUICK_MATCH_CHARACTERS ? QuickMatch_Characters[i] : HIDDEN_FIGHTER + 1 + i - QUICK_MATCH_CHARACTERS;
        Test_Check(abs(first_seat[number] * OPEN_FIGHTERS - MATCHES) < MATCHES / 4, "a person gets no fighter more often than another");
    }
    /* 0 to 15 are the war hammer and every item of the loadout page, the rest are pickups and
     * special weapons of single characters. */
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        Test_Check((s_weapons[weapon] > 0) == (weapon < 16), "every weapon of the loadout page");
    }
    /* A third of the drawn loadouts hold a weapon and a fifteenth start with it, main gun or not. */
    for (int weapon = 1; weapon < 16; ++weapon) {
        Test_Check(abs(s_weapons[weapon] * 3 - drawn) < drawn / 8, "no weapon is favored in the loadouts");
        Test_Check(abs(s_in_hand[weapon] * 15 - drawn) < drawn / 3, "no weapon is favored in hand");
    }
}

/* Bots alone, from two to a full match. A later one is a pack fighter at times, and the first has the view. */
static void check_bots_alone(void) {
    memset(s_fighters, 0, sizeof s_fighters);
    int last_seat_packs = 0;
    for (int match = 0; match < MATCHES / 10; ++match) {
        const int bots = 2 + match % (COM_SEAT_MAX - 1);
        Frontend_StartQuickmatchPlayers(0, bots);
        count_match(bots);
        int watched = 0;
        for (int i = 0; i < COM_SEAT_MAX; ++i) {
            watched += g_gameSettings.playerSettings[i].watched != 0;
        }
        Test_Check(watched == 1 && g_gameSettings.playerSettings[SEATS - 1].watched, "the first bot has the view");
        last_seat_packs +=
            bots > 3 && Fighter_Number(&g_gameSettings.playerSettings[SEATS - 4]) >= PACK_CHARACTER_FIRST;
    }
    Test_Check(last_seat_packs > 0, "the fourth bot is a pack fighter at times");
}

/* The matches that started under a black screen. */
static int s_black_starts;

/* What one demo seated. */
struct Demo {
    int kind, level, bots, views;
    int fighters[CL_ATTRACT_BOTS_MAX];
    unsigned weapons;
};

/* Starts one idle demo from the title, reads what it seated and ends it. The player's options survive it. */
static struct Demo run_demo(void) {
    struct Demo demo = {0};
    g_gameSettings.firstMultiplayerWeaponEnabled = 1;
    memset(g_gameSettings.menuToggles, 1, sizeof g_gameSettings.menuToggles);
    g_gameSettings.laps = 5;
    g_gameSettings.players = 15;
    g_gameSettings.trialScore = 10;
    g_gameSettings.trialOther = 3;
    g_gameSession.mode = 8; /* the title */
    const int black = s_black_starts;
    Test_Check(Frontend_StartAttractDemo() == 1, "the demo starts");
    Test_Check(s_black_starts == black + 1, "the title is black before the start closes it");
    demo.kind = (int)g_currentResultMode.kind;
    demo.level = (int)g_currentResultMode.goal;
    Test_Check(level_fits(demo.kind, demo.level), "a level the type may play");
    const bool teams = demo.kind == QUICK_MATCH_KIND_CTF || demo.kind == QUICK_MATCH_KIND_TEAM;
    int sides[2] = {0};
    for (int i = 0; i < SEATS; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        if (seat->enabled != 1) {
            continue;
        }
        Test_Check(seat->locked == 1, "every seat of a demo is a bot");
        demo.views += seat->watched != 0;
        demo.fighters[demo.bots++] = Fighter_Number(seat);
        if (teams) {
            Test_Check(seat->rank < 2, "a team of a team type");
            ++sides[seat->rank];
        }
    }
    Test_Check(demo.bots >= 2 && demo.views >= 1 && demo.views <= 2, "bots with a view");
    Test_Check(!teams || (sides[0] == 2 && sides[1] == 2), "two against two");
    demo.weapons = g_gameSettings.firstMultiplayerWeaponEnabled;
    for (int i = 0; i < 9; ++i) {
        demo.weapons |= (unsigned)g_gameSettings.menuToggles[i] << (unsigned)(i + 1);
    }
    Frontend_EndAttractDemo();
    Test_Check(g_gameSettings.firstMultiplayerWeaponEnabled == 1 && g_gameSettings.menuToggles[8] == 1 &&
                   g_gameSettings.laps == 5 && g_gameSettings.players == 15 && g_gameSettings.trialScore == 10 &&
                   g_gameSettings.trialOther == 3,
               "the player's options come back");
    return demo;
}

/* Idle demo after idle demo through the real arena lists, pack lists and seating. A match start reseeds the game's
 * layers, as a pinned seed does, and the run of demos still moves on. */
static void check_demos(void) {
    enum { DEMOS = 3000, PINNED = 40 };
    static int levels[4][PACK_LEVEL_FIRST + PACK_ARENAS], fighters[PACK_CHARACTER_FIRST + PACK_CAST];
    static struct Demo first[PINNED];
    int kinds[4] = {0};
    struct Demo before = {0};
    s_engine_seed = 419;
    for (int n = 0; n < DEMOS; ++n) {
        const struct Demo demo = run_demo();
        if (n < PINNED) {
            first[n] = demo;
        }
        ++kinds[demo.kind];
        ++levels[demo.kind][demo.level];
        for (int i = 0; i < demo.bots; ++i) {
            ++fighters[demo.fighters[i]];
        }
        if (n > 0) {
            Test_Check(demo.kind != before.kind && demo.level != before.level && demo.weapons != before.weapons,
                       "no type, level or weapon set twice in a row");
            for (int i = 0; i < demo.bots; ++i) {
                for (int k = 0; k < before.bots; ++k) {
                    Test_Check(demo.fighters[i] != before.fighters[k], "no fighter twice in a row");
                }
            }
        }
        before = demo;
    }
    for (int kind = 0; kind < 4; ++kind) {
        Test_Check(kinds[kind] > 0, "every match type");
        for (int level = 0; level < PACK_LEVEL_FIRST + PACK_ARENAS; ++level) {
            Test_Check((levels[kind][level] > 0) == level_fits(kind, level), "every level that plays the type and no other");
        }
    }
    for (int i = 0; i < QUICK_MATCH_CHARACTERS; ++i) {
        Test_Check(fighters[QuickMatch_Characters[i]] > 0, "every cartridge fighter in a demo");
    }
    for (int number = PACK_CHARACTER_FIRST; number < PACK_CHARACTER_FIRST + PACK_CAST; ++number) {
        Test_Check((fighters[number] > 0) == (number != HIDDEN_FIGHTER), "every pack fighter in a demo");
    }
    /* Another seed, then the first again: the pinned run repeats from its first demo. */
    s_engine_seed = 984;
    (void)run_demo();
    s_engine_seed = 419;
    for (int n = 0; n < PINNED; ++n) {
        const struct Demo demo = run_demo();
        Test_Check(memcmp(&demo, &first[n], sizeof demo) == 0, "a pinned seed repeats its demos");
    }
}

int main(void) {
    for (int character = 0; character < CHARACTERS; ++character) {
        s_models[character].slots[0] = FIRST_WEAPON_MODEL;
        s_models[character].slots[1] = FIRST_WEAPON_MODEL + 4;
    }
    for (int i = 0; i < 4; ++i) {
        g_localPlayerProfiles[i].player = -1;
    }
    Com_RngReseed(1999);
    check_matrix();
    check_rotation();
    check_finished_trials();
    check_bots_alone();
    check_demos();
    return 0;
}

/* The engine and front end calls of the units. */

MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
uint64_t Fake_EngineRngSeed(const MoTechEngine *engine) __asm__("__wrap_motech_engine_rng_seed");
uint64_t Fake_EngineRngSeed(const MoTechEngine *engine) {
    (void)engine;
    return s_engine_seed;
}
/** Whether the screen was turned black since the last match start. */
static bool s_black;

void G_PauseHoldBlack(void) {
    s_black = true;
}
void Stage_StartConfiguredMatch(void) {
    s_black_starts += s_black;
    s_black = false;
    Com_RngReseed(s_engine_seed);
}
void G_SequenceBegin(void) {}

size_t Pack_AdditiveCount(void) {
    return sizeof s_packs / sizeof s_packs[0];
}
const Pack_Additive *Pack_AdditiveAt(size_t index) {
    return index < Pack_AdditiveCount() ? &s_packs[index] : nullptr;
}
struct Model *Scene_FindActorDefinition(Shared_World *scene, s32 section, s32 character) {
    (void)scene;
    Test_Check(section == 11 && character >= 0 && character < CHARACTERS, "a model is looked up");
    return &s_models[character];
}
void Player_InitializeProfileSlot(s32 slot) {
    g_localPlayerProfiles[slot].player = (s8)slot;
}
void menu_sweep_reset(MenuCover cover) {
    (void)cover;
}
[[noreturn]] void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "the units stopped the game: %s\n", format);
    abort();
}
void Random_SetSelectedStage(s32 kind, s32 level) {
    g_currentResultMode.kind = kind;
    g_currentResultMode.goal = level;
}
int G_PauseStartQuickmatch(void);
int G_PauseStartQuickmatch(void) {
    return MOTECH_OK;
}
