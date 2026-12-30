/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The four corners of character select and the hands that choose in them.
 *
 * A match has up to sixteen fighters and the page has four corners. The fighters stand in sets of eight, one set on show at a time:
 * fighters 1 to 4 of a set have a corner each, and 5 to 8 share those corners, 5 with 1 and so on. The next set follows once every
 * fighter of the one before is ready.
 *
 * Everyone chooses at once. A person chooses the own fighter first and then the next open bot, while the others still choose. The
 * fighter that shares a corner is chosen once the first one of the corner is ready, so one fighter at a time is chosen in each.
 * Pure C: the caller passes who is seated and who is ready.
 */
#ifndef UI_SELECT_CORNERS_H
#define UI_SELECT_CORNERS_H

#include <stdbool.h>

#include "qcommon/com_seat.h"
#include "ui/mwui_menu.h"
#include "ui/screens/select_step.h"

/** The corners of the page, and the fighters it shows at once: two to a corner. */
constexpr int SELECT_CORNERS = 4;
constexpr int SELECT_SET = 2 * SELECT_CORNERS;
/** The people who choose, each with a pad. Their own fighters come first, so the first set holds them all. */
constexpr int SELECT_HANDS = COM_SEAT_LOCAL_MAX;
static_assert(SELECT_HANDS <= SELECT_SET, "the first set holds the own fighter of every person");
/** The answer for no fighter, no player and no seat. */
constexpr int SELECT_NOBODY = -1;

/** One fighter of the match, as the rules here ask about it. */
typedef struct SelectFighter {
    bool seated, bot, ready;
} SelectFighter;

/** Who chooses for whom. All zeros is a page nobody chose on yet, once SelectCrew_Assign has read the fighters. */
typedef struct SelectCrew {
    int picks[SELECT_HANDS];   /* the fighter each player chooses for, or SELECT_NOBODY */
    int by[COM_SEAT_MAX];      /* the player who made a fighter ready, where turn is above zero */
    int turn[COM_SEAT_MAX];    /* when that was, counted from 1, 0 for a fighter nobody made ready */
    int turns;                 /* the count so far */
} SelectCrew;

/** How a fighter stands in its corner. */
typedef enum SelectPlace {
    SELECT_PLACE_NONE,  /* the other fighter of the corner is on show, or its turn has not come */
    SELECT_PLACE_WHOLE, /* it has the bay to itself */
    SELECT_PLACE_OUTER, /* the half of the bay at the edge of the page, beside the plates of its level */
    SELECT_PLACE_LEFT,  /* the left half, beside the other fighter */
    SELECT_PLACE_RIGHT  /* the right half */
} SelectPlace;

/**
 * Finds the set on show: the first one with a fighter who is not ready, and the last one when all are.
 * @param fighters The fighters of the match.
 * @return The number of its first fighter.
 */
static inline int SelectCrew_First(const SelectFighter fighters[COM_SEAT_MAX]) {
    int first = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        if (fighters[i].seated) {
            first = i - i % SELECT_SET;
            if (!fighters[i].ready) {
                return first;
            }
        }
    }
    return first;
}

/** Tells whether the corner of a fighter is free for it: it is the first one there, or the one it shares the corner with is ready. */
static inline bool SelectCrew_CornerFree(const SelectFighter fighters[COM_SEAT_MAX], int fighter) {
    return fighter % SELECT_SET < SELECT_CORNERS || fighters[fighter - SELECT_CORNERS].ready;
}

/**
 * Tells whether a bot can be chosen now: it is in the set on show, and its corner is free for it.
 * @param fighters The fighters.
 * @param fighter The number of the bot, any number.
 * @return True for such a bot, whoever chooses for it.
 */
static inline bool SelectCrew_Open(const SelectFighter fighters[COM_SEAT_MAX], int fighter) {
    const int first = SelectCrew_First(fighters);
    const int end = first + SELECT_SET < COM_SEAT_MAX ? first + SELECT_SET : COM_SEAT_MAX;
    if (fighter < 0 || fighter < first || fighter >= end) {
        return false;
    }
    const SelectFighter *bot = &fighters[fighter];
    const bool waits = bot->seated && !bot->ready;
    return bot->bot && waits && SelectCrew_CornerFree(fighters, fighter);
}

/**
 * Counts the players who choose: the people of the match, or the first player for a match of bots alone.
 * @param fighters The fighters.
 * @return 1 to SELECT_HANDS.
 */
static inline int SelectCrew_Hands(const SelectFighter fighters[COM_SEAT_MAX]) {
    int people = 0;
    for (int i = 0; i < SELECT_HANDS; i++) {
        people += fighters[i].seated && !fighters[i].bot;
    }
    return people > 0 ? people : 1;
}

/** Tells whether a player chooses for the own fighter, which comes before every bot. */
static inline bool SelectCrew_OwnFirst(const SelectFighter fighters[COM_SEAT_MAX], int player) {
    return fighters[player].seated && !fighters[player].bot && !fighters[player].ready;
}

/**
 * Finds the fighter a player goes on with: the own one until it is ready, once its corner is free, and then the bot chosen for now.
 * @param crew The hands.
 * @param fighters The fighters.
 * @param player A player who chooses.
 * @return The fighter, or SELECT_NOBODY for a player who waits for a corner and for one who needs another bot.
 */
static inline int SelectCrew_Kept(const SelectCrew *crew, const SelectFighter fighters[COM_SEAT_MAX], int player) {
    if (SelectCrew_OwnFirst(fighters, player)) {
        return SelectCrew_CornerFree(fighters, player) ? player : SELECT_NOBODY;
    }
    return SelectCrew_Open(fighters, crew->picks[player]) ? crew->picks[player] : SELECT_NOBODY;
}

/**
 * Hands every player a fighter to choose for. One who already has an open bot keeps it. One whose own fighter shares a corner that is
 * still taken waits for it and chooses no bot meanwhile.
 * @param crew The hands.
 * @param fighters The fighters as they stand now.
 */
static inline void SelectCrew_Assign(SelectCrew *crew, const SelectFighter fighters[COM_SEAT_MAX]) {
    const int hands = SelectCrew_Hands(fighters);
    bool taken[COM_SEAT_MAX] = {false};
    for (int player = 0; player < SELECT_HANDS; player++) {
        const int kept = player < hands ? SelectCrew_Kept(crew, fighters, player) : SELECT_NOBODY;
        const bool free = kept != SELECT_NOBODY && !taken[kept];
        crew->picks[player] = free ? kept : SELECT_NOBODY;
        if (free) {
            taken[kept] = true;
        }
    }
    for (int player = 0; player < hands; player++) {
        const bool waits = SelectCrew_OwnFirst(fighters, player);
        for (int i = 0; i < COM_SEAT_MAX && !waits && crew->picks[player] == SELECT_NOBODY; i++) {
            if (!taken[i] && SelectCrew_Open(fighters, i)) {
                crew->picks[player] = i;
                taken[i] = true;
            }
        }
    }
}

/**
 * Notes that a player made a fighter ready.
 * @param crew The hands.
 * @param player The player.
 * @param fighter The fighter.
 */
static inline void SelectCrew_Confirmed(SelectCrew *crew, int player, int fighter) {
    crew->by[fighter] = player;
    crew->turn[fighter] = ++crew->turns;
}

/**
 * Finds the fighter a player made ready last.
 * @param crew The hands.
 * @param fighters The fighters.
 * @param player The player.
 * @param first The first fighter to look at.
 * @param end The fighter after the last one to look at.
 * @return The fighter, or SELECT_NOBODY.
 */
static inline int SelectCrew_Last(const SelectCrew *crew, const SelectFighter fighters[COM_SEAT_MAX], int player, int first,
                                  int end) {
    int last = SELECT_NOBODY;
    for (int i = first; i < end; i++) {
        const bool ready = fighters[i].seated && fighters[i].ready;
        const bool own = crew->turn[i] > 0 && crew->by[i] == player;
        const bool later = last == SELECT_NOBODY || crew->turn[i] > crew->turn[last];
        if (ready && own && later) {
            last = i;
        }
    }
    return last;
}

/**
 * Notes that a player took a fighter back, and hands it to that player.
 * @param crew The hands.
 * @param player The player.
 * @param fighter The fighter.
 */
static inline void SelectCrew_Reopened(SelectCrew *crew, int player, int fighter) {
    crew->turn[fighter] = 0;
    for (int other = 0; other < SELECT_HANDS; other++) {
        if (crew->picks[other] == fighter) {
            crew->picks[other] = SELECT_NOBODY;
        }
    }
    crew->picks[player] = fighter;
}

/**
 * Finds the seat of the page whose cursor the input of a player moves. A player with nobody left to choose for stands on the
 * fighter made ready last, which only takes that choice back.
 * @param crew The hands.
 * @param fighters The fighters.
 * @param player The player, any number.
 * @return The seat, 0 to SELECT_SET - 1, or SELECT_NOBODY.
 */
static inline int SelectCrew_Seat(const SelectCrew *crew, const SelectFighter fighters[COM_SEAT_MAX], int player) {
    if (player < 0 || player >= SELECT_HANDS || player >= SelectCrew_Hands(fighters)) {
        return SELECT_NOBODY;
    }
    const int first = SelectCrew_First(fighters);
    const int pick = crew->picks[player] != SELECT_NOBODY ? crew->picks[player]
                                                          : SelectCrew_Last(crew, fighters, player, first, first + SELECT_SET);
    return pick < first || pick >= first + SELECT_SET ? SELECT_NOBODY : pick - first;
}

/**
 * Finds the player who chooses for a fighter, or who made it ready.
 * @param crew The hands.
 * @param fighters The fighters.
 * @param fighter The fighter.
 * @return The player, or SELECT_NOBODY.
 */
static inline int SelectCrew_Player(const SelectCrew *crew, const SelectFighter fighters[COM_SEAT_MAX], int fighter) {
    for (int player = 0; player < SELECT_HANDS; player++) {
        if (crew->picks[player] == fighter) {
            return player;
        }
    }
    return fighters[fighter].ready && crew->turn[fighter] > 0 ? crew->by[fighter] : SELECT_NOBODY;
}

/** What the page knows of the two fighters of a corner. */
typedef struct SelectPair {
    bool seated, ready;
    bool chosen;  /* a player chooses for it now */
    bool leveled; /* a bot whose fighter is chosen, so its level shows on plates beside it */
} SelectPair;

/**
 * Finds how the two fighters of a corner stand. One somebody chooses for has the corner to itself, and one whose turn has not come
 * leaves it empty, or to the first fighter there who is ready. Two who are ready stand side by side.
 * @param pair The first fighter of the corner and the one who shares it.
 * @param places Receives their places.
 */
static inline void SelectCorner_Places(const SelectPair pair[2], SelectPlace places[2]) {
    const bool first_ready = pair[0].seated && pair[0].ready;
    const bool second_ready = pair[1].seated && pair[1].ready;
    const bool second_chosen = pair[1].seated && pair[1].chosen;
    const bool left = !pair[0].seated || first_ready; /* the first fighter leaves the corner */
    const int alone = left && second_chosen && !second_ready ? 1 : 0;
    const bool picked = pair[alone].ready || pair[alone].chosen;
    const bool shows = pair[alone].seated && picked;
    places[0] = places[1] = SELECT_PLACE_NONE;
    if (first_ready && second_ready) {
        places[0] = SELECT_PLACE_LEFT;
        places[1] = SELECT_PLACE_RIGHT;
    } else if (shows) {
        places[alone] = pair[alone].leveled ? SELECT_PLACE_OUTER : SELECT_PLACE_WHOLE;
    }
}

/**
 * Finds whose rack a corner of equipment select shows. The player who shares the corner takes it over once the first one is done.
 * @param corner The corner.
 * @param first_chooses Whether the first player of the corner still chooses.
 * @param second_seated Whether another player shares it.
 * @return The player.
 */
static inline int SelectCorner_Rack(int corner, bool first_chooses, bool second_seated) {
    return second_seated && !first_chooses ? corner + SELECT_CORNERS : corner;
}

/** The cells between the two halves of a bay. */
static constexpr float SELECT_HALF_GAP = 1.0f;

/**
 * Tells whether a place is the right half of its bay.
 * @param place The place.
 * @param right Whether the bay is on the right side of the page.
 * @return True for the right half.
 */
static inline bool SelectPlace_IsRight(SelectPlace place, bool right) {
    const bool outer = place == SELECT_PLACE_OUTER && right;
    return place == SELECT_PLACE_RIGHT || outer;
}

/** Cuts one half out of a bay. */
static inline MwuiCells SelectHalf_Cells(MwuiCells bay, bool right) {
    const float w = 0.5f * (bay.w - SELECT_HALF_GAP);
    return (MwuiCells){right ? bay.x + w + SELECT_HALF_GAP : bay.x, bay.y, w, bay.h};
}

/** Gives what one half of a bay does with the cells the bay gains. */
static inline MwuiGrow SelectHalf_Grow(MwuiGrow grow, bool right) {
    return (MwuiGrow){.x = right ? grow.x + 0.5f * grow.w : grow.x, .w = 0.5f * grow.w};
}

#endif
