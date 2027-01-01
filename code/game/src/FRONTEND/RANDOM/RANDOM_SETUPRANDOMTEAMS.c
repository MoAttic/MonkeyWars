#include "qcommon/com_format.h"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SELF.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/ACTIVE.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/CONTROL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/RANDOM_SETUPRANDOMTEAMS.H"
#include "FRONTEND/RANDOM_CHOOSERANDOMCHARACTER.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/RUNNER_MATCH.H"
#include "client/cl_quick_match.h"

/**
 * Copies a seat name.
 * @param dst Name field of the seat.
 * @param name NUL terminated source name.
 */
static void copy_name(u8 *dst, const u8 *name) {
    Com_Text((char *)dst, sizeof ((Shared_PlayerSettingsRecord *)nullptr)->name, "%s", (const char *)name);
}

/* Seats a joining player (request: kind+1, team, rank) in the first free player slot of the join order, filling its index, kind (random for 20), team (random for 3, at most 2), rank and name (per language on the European cartridges); returns the slot or -1 when all are taken. */
s32 Random_AddStageOpponent(u8 *request) {
    s32 i;
    s32 kind;
    s32 team;
    u8 *name;
    s32 result;
    Shared_PlayerSettingsRecord *player;

    i = -1;
    for (s32 order = 0; order < RUNNER_SLOTS && i < 0; order++) {
        if (g_gameSettings.playerSettings[Runner_JoinSlot(order)].enabled != 1) {
            i = Runner_JoinSlot(order);
        }
    }
    result = -1;
    if (i >= 0) {
        player = &g_gameSettings.playerSettings[i];
        player->locked = 1;
        player->enabled = 1;
        player->partner = 0; /* a partner of an earlier Trial left the seat */
        player->watched = 0;
        player->slot = (u8)i;
        kind = request[0] - 1;
        Fighter_Seat(player, kind == 19 ? Random_ChooseRandomCharacter() : kind);
        team = request[1];
        if (team == 3) {
            player->team = (u8)(Graphu64_NextRandom() % 3);
        } else {
            player->team = (u8)team;
        }
        if ((u8)player->team >= 3) {
            player->team = 2;
        }
        player->variant = (u8)player->team;
        player->rank = request[2];
        /* A pack character was named by Fighter_Seat and has no row in the name table. */
        if (!player->look) {
            switch (player->character) {
            case 15:
                name = joinName15();
                break;
            case 16:
                name = joinName16();
                break;
            default:
                name = joinTeamName((u8)player->team * 17 + Fighter_RosterRow(player->character));
                break;
            }
            copy_name(player->name, name);
        }
        result = i;
    }
    return result;
}

/* What every demo sets beside its seats and its stage. */
static void Random_EnterDemo(void) {
    Random_PinRunnerWeapons(nullptr); /* a demo of the runner pins its own after this */
    g_gameSettings.counters.transitionActive = 1;
    g_gameSettings.local = 1;
    g_gameSettings.mode1E = RUNNER_SLOTS;
    g_gameSettings.controllerMode = 0;
    g_gameSettings.laps = 0;
    g_gameSettings.players = 0;
}

static void Random_ClearSeats(void) {
    for (s32 i = 0; i < RUNNER_SLOTS; i++) {
        Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[i];
        player->controlMode = 0;
        player->active = 0;
        player->enabled = 0;
        player->locked = 0;
        player->watched = 0;
    }
}

/* Sets up the base match of a runner demo, which is the cartridge's idle demo: shuffles the character/level tables, seats
 * 2-4 bots with random costumes and names, the first one or two of them with a view of their own, and picks the
 * level goal in g_currentResultMode. The idle title draws its own demo (Random_SetupAttractSeats). */
void Random_SetupRandomTeams(void) {
    s32 characters[4];
    s32 arenas[4];
    LevelGoal *levelGoal;
    s32 i, firstIndex, secondIndex, swappedCharacter;
    s32 playerCount, watchedCount;
    Shared_PlayerSettingsRecord *player;
    characters[0] = 0;
    characters[1] = 3;
    characters[2] = 8;
    characters[3] = 5;
    arenas[0] = 0;
    arenas[1] = 3;
    arenas[2] = 27;
    arenas[3] = 1;
    for (i = 0; i < 100; i++) {
        firstIndex = Graphu64_NextRandom() % 4;
        secondIndex = Graphu64_NextRandom() % 4;
        swappedCharacter = characters[firstIndex];
        characters[firstIndex] = characters[secondIndex];
        characters[secondIndex] = swappedCharacter;
    }
    playerCount = Graphu64_NextRandom() % 3 + 2;
    watchedCount = Graphu64_NextRandom() % playerCount + 1;
    if (watchedCount == 3) {
        watchedCount = 2;
    }
    Random_ClearSeats();
    for (i = 0; i < playerCount; i++) {
        player = &g_gameSettings.playerSettings[RUNNER_ATTRACT_SLOT + i];
        player->enabled = 1;
        Fighter_Seat(player, characters[i]);
        /* A person of a full machine sits in these slots too, so a bot is always locked and a view follows a watched one. */
        player->locked = 1;
        player->watched = i < watchedCount;
        if (player->watched) {
            player->rank = 0xFF;
        }
        player->team = 2;
        player->variant = (u8)(Graphu64_NextRandom() % 3);
        copy_name(player->name, joinTeamName((s8)player->variant * 17 + Fighter_RosterRow(player->character)));
    }
    Random_EnterDemo();
    levelGoal = &g_currentResultMode;
    levelGoal->kind = 2;
    levelGoal->goal = arenas[Graphu64_NextRandom() % 4];
}

/* The seat's name as the cartridge names a joining player of that character and costume (Random_AddStageOpponent). */
void Random_NameSeat(Shared_PlayerSettingsRecord *player) {
    u8 *name;

    if (player->look) {
        return;
    }
    switch (player->character) {
    case 15:
        name = joinName15();
        break;
    case 16:
        name = joinName16();
        break;
    default:
        name = joinTeamName((s8)player->variant * 17 + Fighter_RosterRow(player->character));
        break;
    }
    copy_name(player->name, name);
}

void Random_SetupAttractSeats(const CL_AttractDraw *draw) {
    const bool teams = draw->kind == QUICK_MATCH_KIND_CTF || draw->kind == QUICK_MATCH_KIND_TEAM;

    Random_ClearSeats();
    for (s32 i = 0; i < draw->bots; i++) {
        Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[Runner_AttractSlot(i)];
        player->enabled = 1;
        /* Every seat is a bot, and the views follow the first ones. */
        player->locked = 1;
        player->watched = i < draw->views;
        player->team = 2; /* the difficulty of the cartridge's demo */
        /* The side of a team type, two against two, else none as Quickmatch seats its bots. */
        player->rank = teams ? (u8)(i % 2) : 4;
        player->variant = (u8)draw->costumes[i];
        Fighter_Seat(player, draw->characters[i]);
        Random_NameSeat(player);
    }
    Random_EnterDemo();
}

/* Whether an attract seat before this one holds the character. */
static bool Random_AttractSeated(s32 character, s32 seat) {
    for (s32 j = 0; j < seat; j++) {
        if (Fighter_Number(&g_gameSettings.playerSettings[Runner_AttractSlot(j)]) == character) {
            return true;
        }
    }
    return false;
}

/* The first of the demo's four characters no seat before this one holds, as the draw itself deals each one once. A seat
 * past the four draws a character no seat before it holds. */
static s32 Random_UnseatedDemoCharacter(s32 seat) {
    static const s32 demoCharacters[4] = {0, 3, 8, 5};
    s32 character, tries;

    for (s32 k = 0; k < 4; k++) {
        if (!Random_AttractSeated(demoCharacters[k], seat)) {
            return demoCharacters[k];
        }
    }
    character = Random_ChooseRandomCharacter();
    for (tries = 1; tries < 64 && Random_AttractSeated(character, seat); tries++) {
        character = Random_ChooseRandomCharacter();
    }
    return character;
}

/* The weapon each player settings slot is pinned to by the last runner match, as its id plus one, 0 for none. */
static s32 runnerPinnedWeapon[RUNNER_SLOTS];

int Runner_PinnedWeapon(const void *record) {
    s32 i;

    for (i = 0; i < RUNNER_SLOTS; i++) {
        if ((const void *)&g_gameSettings.playerSettings[i] == record) {
            return runnerPinnedWeapon[i] - 1;
        }
    }
    return -1;
}

void Random_PinRunnerWeapons(const RunnerMatch *match) {
    s32 i;

    for (i = 0; i < RUNNER_SLOTS; i++) {
        runnerPinnedWeapon[i] = Runner_SeatWeapon(match, i) + 1;
    }
}

void Random_NoteRunnerWeapon(const void *record, int selected, const char *name) {
    s32 i;

    for (i = 0; i < RUNNER_SLOTS; i++) {
        if ((const void *)&g_gameSettings.playerSettings[i] == record) {
            Runner_NoteWeapon(i, runnerPinnedWeapon[i] - 1, selected, name);
            return;
        }
    }
}

/* Seats an attract seat as the draw seats its later players: locked, team 2, costume by seat. A seat past the ones of the
 * cartridge's demo goes through the join path, whose next free slot is the one Runner_AttractSlot names. */
static void Random_SeatAttractBot(s32 seat) {
    const s32 character = Random_UnseatedDemoCharacter(seat);
    Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[Runner_AttractSlot(seat)];

    if (seat < RUNNER_ATTRACT_SEATS) {
        player->enabled = 1;
        player->locked = 1;
        player->team = 2;
        Fighter_Seat(player, character);
    } else {
        u8 request[3] = {(u8)(character + 1), 2, 0xFF};
        if (Random_AddStageOpponent(request) != Runner_AttractSlot(seat)) {
            /* invariant: a match has no more seats than the settings have slots, whatever character was drawn */
            G_Fatal("attract demo: seat %d found no slot", (int)seat);
        }
    }
    player->variant = (u8)(seat % 3);
}

/* The cartridge's demo seating runs first, so the demo starts from the same state an idle title leaves (its draws, the
 * transition flag, the sequence). Then the request replaces the three draws: the bot count, each seat's character (-1
 * keeps the draw, or a demo character for a seat the draw left empty) and the level. */
void Random_SetupRunnerTeams(const RunnerMatch *match, RunnerMatch *seated) {
    Shared_PlayerSettingsRecord *player;
    s32 i;

    Random_SetupRandomTeams();
    *seated = *match;
    for (i = 0; i < RUNNER_SEATS; i++) {
        player = &g_gameSettings.playerSettings[Runner_AttractSlot(i)];
        seated->characters[i] = -1;
        if (i >= match->bots) {
            player->enabled = 0;
            player->locked = 0;
            continue;
        }
        if (player->enabled != 1) {
            Random_SeatAttractBot(i);
        }
        if (match->characters[i] >= 0) {
            Fighter_Seat(player, match->characters[i]);
        }
        if (match->viewports > 0) {
            /* A view follows a watched bot, so every seat of the demo is a bot. */
            player->locked = 1;
            player->watched = i < match->viewports;
            if (player->watched) {
                player->rank = 0xFF;
            }
        }
        Random_NameSeat(player);
        seated->characters[i] = Fighter_Number(player);
    }
    Random_PinRunnerWeapons(match);
    Random_SetSelectedStage(match->kind, match->level);
}
