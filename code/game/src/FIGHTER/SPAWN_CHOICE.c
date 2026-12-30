/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One list of candidates carries the whole choice: fill it, best first, and draw from its head. */
#include "PORT/SPAWN_CHOICE.H"

#include <float.h>
#include <math.h>
#include <stdlib.h>

#include "motech/status.h"

enum {
    DRAW_FROM = 3,  /* how many of the farthest places are drawn from */
    FLOOR_LOOKS = 6 /* how often a look for floor goes twice as far, past the size of any arena */
};

/** A foe closer than this contests a place. */
constexpr float NEAR_FOE = 512.0f;
/** How far from a start place the first look for floor goes. */
constexpr float FLOOR_REACH = 512.0f;

typedef struct Candidate {
    SpawnPlace place;
    float away;  /* to the nearest foe, or to anybody while no foe lives */
    int trouble; /* 0 none, 1 seen, 2 a foe near, 3 both */
    bool asked;  /* the foes were asked whether they see it */
} Candidate;

typedef struct Candidates {
    Candidate list[SPAWN_STARTS_MOST];
    int count;
} Candidates;

/**
 * Tells whether a match is a crowd.
 *
 * @param fighters Everybody in play.
 * @param starts The start places.
 * @return True for a crowd.
 */
bool SpawnChoice_IsCrowd(int fighters, int starts) {
    return fighters > SPAWN_SMALL_MATCH || fighters > starts;
}

/**
 * Measures how far the nearest fighter is.
 *
 * @param q The question.
 * @param at The place.
 * @param foesOnly Leaves the team mates out.
 * @return The distance, FLT_MAX without one.
 */
static float nearest(const SpawnQuestion *q, CVector3 at, bool foesOnly) {
    float least = FLT_MAX;
    for (int i = 0; i < q->otherCount; ++i) {
        const SpawnOther *other = &q->others[i];
        const float x = other->at.x - at.x, y = other->at.y - at.y, z = other->at.z - at.z;
        const float away = sqrtf(x * x + y * y + z * z);
        const bool counts = other->foe || !foesOnly;
        if (counts && away < least) {
            least = away;
        }
    }
    return least;
}

/**
 * Measures the room across the floor up to the nearest fighter at about the same height.
 *
 * @param q The question.
 * @param at The place.
 * @return The distance, FLT_MAX without one.
 */
static float room(const SpawnQuestion *q, CVector3 at) {
    float least = FLT_MAX;
    for (int i = 0; i < q->otherCount; ++i) {
        const float x = q->others[i].at.x - at.x, z = q->others[i].at.z - at.z;
        const float across = sqrtf(x * x + z * z);
        if (fabsf(q->others[i].at.y - at.y) < SPAWN_CLEAR_HEIGHT && across < least) {
            least = across;
        }
    }
    return least;
}

/**
 * Tells whether nobody stands in a place.
 *
 * @param q The question.
 * @param at The place.
 * @return True for a free place.
 */
static bool is_free(const SpawnQuestion *q, CVector3 at) {
    return room(q, at) >= SPAWN_CLEAR_ACROSS;
}

/**
 * Puts a place where it belongs: less trouble first, then farther first, then in the order they came. A full list loses
 * its last place.
 *
 * @param all The list.
 * @param candidate The place.
 */
static void add(Candidates *all, Candidate candidate) {
    int slot = all->count;
    for (; slot > 0; --slot) {
        const Candidate *before = &all->list[slot - 1];
        const bool alike = before->trouble == candidate.trouble;
        const bool better = alike ? before->away >= candidate.away : before->trouble < candidate.trouble;
        if (better) {
            break;
        }
        if (slot < SPAWN_STARTS_MOST) {
            all->list[slot] = *before;
        }
    }
    if (slot < SPAWN_STARTS_MOST) {
        all->list[slot] = candidate;
        all->count += all->count < SPAWN_STARTS_MOST;
    }
}

/**
 * Weighs a place by its distances. Nobody was asked yet what they see.
 *
 * @param q The question.
 * @param place The place.
 * @return The candidate.
 */
static Candidate judge(const SpawnQuestion *q, SpawnPlace place) {
    const float foe = nearest(q, place.at, true);
    const float away = foe < FLT_MAX ? foe : nearest(q, place.at, false);
    return (Candidate){.place = place, .away = away, .trouble = foe < NEAR_FOE ? 2 : 0};
}

/**
 * Counts the places at the head of the list that are drawn from.
 *
 * @param all The list.
 * @return The count, 0 for an empty list.
 */
static int drawn_from(const Candidates *all) {
    const Candidate *head = &all->list[0];
    int count = all->count > 0 ? 1 : 0;
    for (; count < all->count; ++count) {
        const Candidate *next = &all->list[count];
        const bool alike = next->trouble == head->trouble && next->away >= head->away * 0.5f;
        const bool late = count >= DRAW_FROM && next->away < all->list[count - 1].away;
        if (!alike || late) {
            break;
        }
    }
    return count;
}

/**
 * Tells whether a foe sees a place.
 *
 * @param q The question.
 * @param at The place.
 * @return True when one does.
 */
static bool in_sight(const SpawnQuestion *q, CVector3 at) {
    for (int i = 0; q->seen != nullptr && i < q->otherCount; ++i) {
        if (q->others[i].foe && q->seen(q->game, i, at)) {
            return true;
        }
    }
    return false;
}

/**
 * Moves the places in sight of a foe behind the unseen ones. A sight line costs a sweep, so only the places the draw
 * would take are looked at, until all of those are looked at.
 *
 * @param q The question.
 * @param all The free places.
 */
static void look_from_foes(const SpawnQuestion *q, Candidates *all) {
    for (int i = 0; i < drawn_from(all);) {
        Candidate candidate = all->list[i];
        const bool hidden = candidate.asked || !in_sight(q, candidate.place.at);
        all->list[i].asked = true;
        if (hidden) {
            ++i;
            continue;
        }
        candidate.asked = true;
        --all->count;
        for (int j = i; j < all->count; ++j) {
            all->list[j] = all->list[j + 1];
        }
        candidate.trouble += 1;
        add(all, candidate);
        i = 0;
    }
}

/**
 * Finds the farthest start place that has a place of the floor near.
 *
 * @param q The question.
 * @param starts The start places, the best first.
 * @param at The place on the floor.
 * @param reach How near it has to lie.
 * @return The nearest of the first DRAW_FROM start places, -1 for none within reach.
 */
static int near_start(const SpawnQuestion *q, const Candidates *starts, CVector3 at, float reach) {
    int best = -1;
    for (int i = 0; i < starts->count && i < DRAW_FROM; ++i) {
        const int start = starts->list[i].place.start;
        const CVector3 from = q->starts[start];
        const float x = at.x - from.x, y = at.y - from.y, z = at.z - from.z;
        const float away = sqrtf(x * x + y * y + z * z);
        if (away <= reach) {
            reach = away;
            best = start;
        }
    }
    return best;
}

/**
 * Lists the free places on the floor near the farthest start places, no farther out than the first look that finds any.
 *
 * @param q The question.
 * @param starts The start places, the best first.
 * @param all The empty list to fill.
 */
static void list_floor(const SpawnQuestion *q, const Candidates *starts, Candidates *all) {
    float reach = FLOOR_REACH;
    for (int look = 0; look < FLOOR_LOOKS && all->count == 0; ++look, reach *= 2.0f) {
        for (int i = 0; i < q->floorCount; ++i) {
            const CVector3 at = q->floor[i];
            const int start = near_start(q, starts, at, reach);
            if (start >= 0 && is_free(q, at)) {
                add(all, judge(q, (SpawnPlace){.at = at, .start = start, .beside = true}));
            }
        }
    }
}

/**
 * Finds the start place with the most room, when nothing is free.
 *
 * @param q The question.
 * @return The place, which somebody shares.
 */
static SpawnPlace roomiest(const SpawnQuestion *q) {
    int best = 0;
    for (int i = 1; i < q->startCount; ++i) {
        if (room(q, q->starts[i]) > room(q, q->starts[best])) {
            best = i;
        }
    }
    return (SpawnPlace){.at = q->starts[best], .start = best, .shared = true};
}

/**
 * Draws a place from the free start places, or else from the floor near them.
 *
 * @param question The question.
 * @param random The generator of the match.
 * @return The place.
 */
SpawnPlace SpawnChoice_Draw(const SpawnQuestion *question, MoTechRng *random) {
    Candidates open = {.count = 0}, taken = {.count = 0};
    for (int i = 0; i < question->startCount; ++i) {
        const CVector3 at = question->starts[i];
        add(is_free(question, at) ? &open : &taken, judge(question, (SpawnPlace){.at = at, .start = i}));
    }
    if (open.count == 0) {
        list_floor(question, &taken, &open);
    }
    if (open.count == 0) {
        return roomiest(question);
    }
    look_from_foes(question, &open);
    uint32_t pick;
    if (motech_rng_range_u32(random, 0, (uint32_t)drawn_from(&open), &pick) != MOTECH_OK) {
        abort(); /* a range of one and more is never refused */
    }
    return open.list[pick].place;
}
