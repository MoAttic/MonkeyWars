/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Reads of a page of a Trials map: the lookup of a room, the rules a page shows by itself and the steps of the cursor.
 */
#include "trials/trials_graph.h"

#include "assets/pack_cast.h"
#include "motech/status.h"
#include "motech/text.h"
#include "trials/trials_boss.h"

/** The arenas of the cartridge, and the numbers of its fighters that are bots in a room. */
enum { CARTRIDGE_LEVELS = 36, FIGHTER_LAST = 10, FIGHTER_RAPTOR = 17, FIGHTER_MITES = 18 };
/** The most a room may ask for. */
enum { GOAL_MOST = 100, MINUTES_MOST = 20, RESPAWNS_MOST = 9 };

const uint8_t g_trials_tag_levels[TRIALS_TAG_LEVELS] = {6, 15, 21, 26, 29, 34};

/**
 * Tells whether a level has the pads that free the monkey.
 * @param level The level.
 * @return True for a level of g_trials_tag_levels.
 */
static bool has_pads(int level) {
    for (int i = 0; i < TRIALS_TAG_LEVELS; i++) {
        if (g_trials_tag_levels[i] == level) {
            return true;
        }
    }
    return false;
}

/**
 * Tells whether a level number is one of a pack arena.
 * @param level The level.
 * @return True for a number in the range of the packs.
 */
static bool is_pack_level(int level) {
    return level >= PACK_LEVEL_FIRST && level <= PACK_LEVEL_LAST;
}

/**
 * Tells whether a character may be a bot of a room.
 * @param character The character number.
 * @return True for a fighter of the cartridge that is no boss, or a number in the range of the packs.
 */
static bool is_bot(int character) {
    const bool fighter = character >= 0 && character <= FIGHTER_LAST;
    const bool creature = character == FIGHTER_RAPTOR || character == FIGHTER_MITES;
    const bool packed = character >= PACK_CHARACTER_FIRST && character <= PACK_CHARACTER_LAST;
    return fighter || creature || packed;
}

/**
 * Names what is wrong with an arena that no boss picks.
 * @param level The level.
 * @return The reason, or nullptr for an arena any room may play in.
 */
static const char *arena_fault(int level) {
    if (TrialsBoss_OwnsLevel(level)) {
        return "the arena belongs to a boss";
    }
    const bool cartridge = level >= 0 && level < CARTRIDGE_LEVELS;
    return is_pack_level(level) || cartridge ? nullptr : "no arena has this number";
}

/**
 * Names what is wrong with the boss of a room and the arena of that boss.
 * @param room The room, of a boss kind.
 * @return The reason, or nullptr for a boss that can be fought there.
 */
static const char *boss_fault(const TrialsRoom *room) {
    const bool mini = room->kind == TRIALS_MINI_BOSS;

    if (TrialsBoss_Champion(room->boss) >= 0) {
        return mini ? arena_fault(room->level) : "a champion is a mini-boss";
    }
    const int arena = TrialsBoss_Level(room->boss);
    if (arena < 0) {
        return "nobody has its boss";
    }
    if (mini) {
        return "a story boss is no mini-boss";
    }
    return room->level == arena ? nullptr : "a boss fights in its own arena";
}

/**
 * Names what is wrong with the fight, the bots and the numbers every room has.
 * @param room The room.
 * @param boss True for a room of a boss kind.
 * @return The reason, or nullptr when they are good.
 */
static const char *shape_fault(const TrialsRoom *room, bool boss) {
    if (room->kind > TRIALS_MINI_BOSS || room->reward > TRIALS_REWARD_LIFE) {
        return "the kind or the reward is unknown";
    }
    const bool crowded = room->bots > TRIALS_ROOM_BOTS - (boss ? 1 : 0);
    const bool empty = !boss && room->bots == 0;
    if (crowded || empty) {
        return "the count of bots is out of range";
    }
    if (room->opens > TRIALS_ROOM_OPENS) {
        return "it opens too many rooms";
    }
    if (room->minutes == 0 || room->minutes > MINUTES_MOST) {
        return "the minutes are out of range";
    }
    for (int i = 0; i < room->bots; i++) {
        if (!is_bot(room->bot[i].character) || room->bot[i].tier > TRIALS_HARD) {
            return "a bot is no fighter a room may seat";
        }
    }
    return nullptr;
}

/**
 * Names what is wrong with the rules of a boss room.
 * @param room The room, of a boss kind.
 * @return The reason, or nullptr when they are good.
 */
static const char *boss_room_fault(const TrialsRoom *room) {
    const char *fault = boss_fault(room);
    if (fault != nullptr)
        return fault;
    if (room->mode != TRIALS_TEAM || room->goal != 0)
        return "a boss room has no goal";
    if (room->tier > TRIALS_HARD)
        return "the difficulty of its boss is unknown";
    return room->respawns == 0 || room->respawns > RESPAWNS_MOST ? "the respawns are out of range" : nullptr;
}

/**
 * Names what is wrong with the rules of a room with no boss.
 * @param room The room.
 * @return The reason, or nullptr when they are good.
 */
static const char *plain_room_fault(const TrialsRoom *room) {
    if (room->boss[0] != '\0' || room->tier != 0 || room->respawns != 0) {
        return "a room with no boss names one or counts falls";
    }
    if (room->goal == 0 || room->goal > GOAL_MOST) {
        return "the goal is out of range";
    }
    if (room->mode != TRIALS_FRAG_TAG && room->mode != TRIALS_BLOODLUST && room->mode != TRIALS_TEAM) {
        return "the mode is unknown";
    }
    if (is_pack_level(room->level) && room->mode != TRIALS_BLOODLUST) {
        return "a pack arena plays Bloodlust alone";
    }
    const char *fault = arena_fault(room->level);
    if (fault != nullptr) {
        return fault;
    }
    return room->mode == TRIALS_FRAG_TAG && !has_pads(room->level) ? "the arena has no pads for Frag Tag" : nullptr;
}

/**
 * Names what is wrong with a room by itself: its fight, its arena, its bots and its numbers.
 * @param room The room.
 * @return The reason, or nullptr for a good room.
 */
static const char *room_fault(const TrialsRoom *room) {
    const bool boss = TrialsKind_HasBoss(room->kind);
    const char *fault = shape_fault(room, boss);

    if (fault != nullptr)
        return fault;
    return boss ? boss_room_fault(room) : plain_room_fault(room);
}

/**
 * Names what is wrong with the way from a room to a room of the same page.
 * @param up The floors up.
 * @param across The columns across.
 * @param target The room it opens.
 * @return The reason, or nullptr for a good way.
 */
static const char *step_fault(int up, int across, const TrialsRoom *target) {
    if (up == 0) {
        return across == 1 || across == -1 ? nullptr : "it opens a room that is not beside it";
    }
    if (up != 1 && up != 2) {
        return "it opens a room that is not on the next two floors";
    }
    const int most = up == 1 ? 2 : 1; /* the columns a slant may cross */
    const bool slant = across >= -most && across <= most;
    const bool to_boss = up == 1 && target->kind == TRIALS_BOSS;
    return slant || to_boss ? nullptr : "it opens a room too far to the side";
}

/**
 * Names what is wrong with a link of a room.
 * @param page The page.
 * @param from The room.
 * @param to The room it opens.
 * @return The reason, or nullptr for a good link.
 */
static const char *link_fault(const TrialsPage *page, const TrialsRoom *from, TrialsRoomId to) {
    if (to < 0 || TrialsRoom_Cell(to) >= TRIALS_CELLS) {
        return "it opens no room";
    }
    const int up = TrialsRoom_Floor(to) - TrialsRoom_Floor(from->id);
    const int across = TrialsRoom_Column(to) - TrialsRoom_Column(from->id);

    if (TrialsRoom_Page(to) != page->number) {
        return up == 1 ? nullptr : "it opens a room that is not on the next floor";
    }
    const TrialsRoom *target = TrialsPage_Room(page, to);
    if (target == nullptr) {
        return "it opens no room";
    }
    return step_fault(up, across, target);
}

/**
 * Names what is wrong with the place, the links or the end of a room.
 * @param page The page.
 * @param index The place of the room on the page.
 * @return The reason, or nullptr for a room that stands well.
 */
static const char *place_fault(const TrialsPage *page, int index) {
    const TrialsRoom *room = &page->room[index];

    if (room->id < 0 || TrialsRoom_Page(room->id) != page->number || TrialsRoom_Cell(room->id) >= TRIALS_CELLS) {
        return "it stands off the page";
    }
    if (index > 0 && page->room[index - 1].id >= room->id) {
        return "the rooms are not in the order of their numbers";
    }
    for (int i = 0; i < room->opens; i++) {
        for (int j = 0; j < i; j++) {
            if (room->open[j] == room->open[i]) {
                return "it opens a room twice";
            }
        }
        const char *fault = link_fault(page, room, room->open[i]);
        if (fault != nullptr) {
            return fault;
        }
    }
    return room->opens == 0 && room->kind == TRIALS_MATCH && !room->finish ? "a plain match is a dead end" : nullptr;
}

/**
 * Writes a refusal.
 * @param why Receives the words, nullptr for none.
 * @param capacity Bytes of why.
 * @param page The page.
 * @param room The room, or TRIALS_NO_ROOM for the whole page.
 * @param reason The reason.
 * @return MOTECH_ERR_FORMAT.
 */
static int refuse(char *why, size_t capacity, const TrialsPage *page, TrialsRoomId room, const char *reason) {
    if (why != nullptr && capacity > 0) {
        if (room < 0) {
            motech_text_message(why, capacity, "page %d: %s", page->number, reason);
        } else {
            motech_text_message(why, capacity, "floor %d column %d: %s", TrialsRoom_Floor(room), TrialsRoom_Column(room), reason);
        }
    }
    return MOTECH_ERR_FORMAT;
}

/**
 * Finds a room of a page.
 * @param page The page.
 * @param id The number of the room.
 * @return The room, or nullptr when the page does not hold it.
 */
const TrialsRoom *TrialsPage_Room(const TrialsPage *page, TrialsRoomId id) {
    for (int i = 0; i < page->rooms; i++) {
        if (page->room[i].id == id) {
            return &page->room[i];
        }
    }
    return nullptr;
}

/**
 * Checks the rules a page can show by itself.
 * @param page The page.
 * @param why Receives the room and the reason of a refusal, nullptr for none.
 * @param capacity Bytes of why.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
int TrialsPage_Check(const TrialsPage *page, char *why, size_t capacity) {
    int links = 0;

    if (page->number < 0 || page->rooms < 1 || page->rooms > TRIALS_PAGE_ROOMS) {
        return refuse(why, capacity, page, TRIALS_NO_ROOM, "the count of rooms is out of range");
    }
    for (int i = 0; i < page->rooms; i++) {
        const TrialsRoom *room = &page->room[i];
        const char *fault = room_fault(room);
        if (fault == nullptr) {
            fault = place_fault(page, i);
        }
        if (fault != nullptr) {
            return refuse(why, capacity, page, room->id, fault);
        }
        links += room->opens;
    }
    if (links > TRIALS_PAGE_LINKS) {
        return refuse(why, capacity, page, TRIALS_NO_ROOM, "it holds too many links");
    }
    if (page->starts < 0 || page->starts > TRIALS_COLUMNS || (page->number == 0) != (page->starts > 0)) {
        return refuse(why, capacity, page, TRIALS_NO_ROOM, "the first page alone names the rooms of the start");
    }
    for (int i = 0; i < page->starts; i++) {
        if (TrialsPage_Room(page, page->start[i]) == nullptr) {
            return refuse(why, capacity, page, TRIALS_NO_ROOM, "a room of the start is missing");
        }
    }
    return MOTECH_OK;
}

/**
 * Moves the cursor between the rooms of a page that may take it.
 * @param page The page.
 * @param open One bit for each cell that takes the cursor.
 * @param from The room under the cursor.
 * @param step The direction.
 * @return The nearest room that way, one on the same column or floor first, or TRIALS_NO_ROOM when none lies that way.
 */
TrialsRoomId TrialsPage_Step(const TrialsPage *page, uint64_t open, TrialsRoomId from, TrialsStep step) {
    /* Farther than any two rooms of a page, so a room off the line always comes after one on it. */
    enum { OFF_LINE = 1000 };
    TrialsRoomId best = TRIALS_NO_ROOM;
    int best_cost = 0;

    for (int i = 0; i < page->rooms; i++) {
        const TrialsRoomId id = page->room[i].id;
        const int right = TrialsRoom_Column(id) - TrialsRoom_Column(from);
        const int up = TrialsRoom_Floor(id) - TrialsRoom_Floor(from);
        const bool sideways = step == TRIALS_STEP_RIGHT || step == TRIALS_STEP_LEFT;
        int along;
        if (sideways)
            along = step == TRIALS_STEP_RIGHT ? right : -right;
        else
            along = step == TRIALS_STEP_UP ? up : -up;
        const int off = sideways ? up : right;
        const int cost = along * along + off * off + (off != 0 ? OFF_LINE : 0);

        if ((open >> (unsigned)TrialsRoom_Cell(id) & 1U) == 0 || along <= 0) {
            continue;
        }
        if (best == TRIALS_NO_ROOM || cost < best_cost) {
            best = id;
            best_cost = cost;
        }
    }
    return best;
}
