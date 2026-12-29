/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The choice of a place in a crowded match, apart from the game that asks for it. */
#include "PORT/SPAWN_SPACING.H"

#include <float.h>
#include <math.h>

/* How good a free start place is, the better one higher. */
enum { CONTESTED_SEEN, CONTESTED, SEEN, SAFE };

/** The distance to the nearest opponent. */
static float nearest_opponent(const CVector3 *at, const SpawnFighter *fighters, int count) {
    float best = FLT_MAX;
    for (int i = 0; i < count; ++i) {
        if (!fighters[i].opponent) {
            continue;
        }
        const float x = fighters[i].position.x - at->x;
        const float y = fighters[i].position.y - at->y;
        const float z = fighters[i].position.z - at->z;
        const float distance = sqrtf(x * x + y * y + z * z);
        if (distance < best) {
            best = distance;
        }
    }
    return best;
}

/** The distance across the floor to the nearest fighter of either side at about the same height. */
static float room_at(const CVector3 *at, const SpawnFighter *fighters, int count) {
    float best = FLT_MAX;
    for (int i = 0; i < count; ++i) {
        if (fabsf(fighters[i].position.y - at->y) >= SPAWN_CLEAR_HEIGHT) {
            continue;
        }
        const float x = fighters[i].position.x - at->x;
        const float z = fighters[i].position.z - at->z;
        const float distance = sqrtf(x * x + z * z);
        if (distance < best) {
            best = distance;
        }
    }
    return best;
}

static bool taken(const CVector3 *at, const SpawnFighter *fighters, int count) {
    return room_at(at, fighters, count) < SPAWN_CLEAR_DISTANCE;
}

static bool watched(const CVector3 *at, const SpawnFighter *fighters, int count, const SpawnArena *arena) {
    for (int i = 0; arena->seen != 0 && i < count; ++i) {
        if (fighters[i].opponent && arena->seen(arena->context, i, at)) {
            return true;
        }
    }
    return false;
}

/** A place beside a start place, when a fighter can stand there. */
static bool beside(const CVector3 *pad, float x, float z, const SpawnArena *arena, CVector3 *out) {
    enum { LOOKS = 4 };
    float start;
    if (!arena->floor(arena->context, pad, &start)) {
        return false;
    }
    CVector3 at = *pad;
    float height = start;
    for (int look = 1; look <= LOOKS; ++look) {
        float under;
        at.x = pad->x + x * (float)look / (float)LOOKS;
        at.z = pad->z + z * (float)look / (float)LOOKS;
        at.y = height;
        if (!arena->floor(arena->context, &at, &under) || fabsf(under - height) > SPAWN_FLOOR_STEP) {
            return false;
        }
        height = under;
    }
    at.y = height + (pad->y - start);
    if (arena->walled != 0 && arena->walled(arena->context, pad, &at)) {
        return false;
    }
    *out = at;
    return true;
}

/** The start places of one choice, the farthest from its nearest opponent first. */
typedef struct Ranked {
    const CVector3 *starts;
    int count;
    int order[SPAWN_PADS_MAX];
    float distance[SPAWN_PADS_MAX]; /* by start place, to its nearest opponent */
} Ranked;

/* The farthest from its nearest opponent first, the later one first on a tie. */
static void rank_starts(Ranked *ranked, const SpawnFighter *fighters, int fighterCount) {
    for (int i = 0; i < ranked->count; ++i) {
        ranked->distance[i] = nearest_opponent(&ranked->starts[i], fighters, fighterCount);
        int slot = i;
        for (; slot > 0 && ranked->distance[ranked->order[slot - 1]] <= ranked->distance[i]; --slot) {
            ranked->order[slot] = ranked->order[slot - 1];
        }
        ranked->order[slot] = i;
    }
}

static int rank_of(bool contested, bool seen) {
    if (contested) {
        return seen ? CONTESTED_SEEN : CONTESTED;
    }
    return seen ? SEEN : SAFE;
}

/** The best start place no fighter stands in, -1 when all are taken. */
static int best_free_start(const Ranked *ranked, const SpawnFighter *fighters, int fighterCount,
                           const SpawnArena *arena) {
    int best = -1;
    int bestRank = -1;
    for (int i = 0; i < ranked->count && bestRank < SAFE; ++i) {
        const int pad = ranked->order[i];
        if (taken(&ranked->starts[pad], fighters, fighterCount)) {
            continue;
        }
        const bool contested = ranked->distance[pad] < SPAWN_CONTEST_DISTANCE;
        /* A sight line costs a sweep, so it is asked only where it can still change the choice. */
        if (rank_of(contested, false) <= bestRank) {
            continue;
        }
        const int rank = rank_of(contested, watched(&ranked->starts[pad], fighters, fighterCount, arena));
        if (rank > bestRank) {
            best = pad;
            bestRank = rank;
        }
    }
    return best;
}

/** The first free place beside a start place, the inner rings first. */
static bool free_beside(const Ranked *ranked, const SpawnFighter *fighters, int fighterCount, const SpawnArena *arena,
                        SpawnSpot *out) {
    static const float around[8][2] = {{1.0f, 0.0f},  {0.7071f, 0.7071f},   {0.0f, 1.0f},  {-0.7071f, 0.7071f},
                                       {-1.0f, 0.0f}, {-0.7071f, -0.7071f}, {0.0f, -1.0f}, {0.7071f, -0.7071f}};
    for (int ring = 1; ring <= SPAWN_RINGS; ++ring) {
        const float radius = (float)ring * SPAWN_RING_DISTANCE;
        for (int i = 0; i < ranked->count; ++i) {
            const int pad = ranked->order[i];
            for (int side = 0; side < 8; ++side) {
                CVector3 at;
                if (beside(&ranked->starts[pad], around[side][0] * radius, around[side][1] * radius, arena, &at) &&
                    !taken(&at, fighters, fighterCount)) {
                    *out = (SpawnSpot){at, pad, true};
                    return true;
                }
            }
        }
    }
    return false;
}

/** The start place with the most room. */
static int roomiest_start(const Ranked *ranked, const SpawnFighter *fighters, int fighterCount) {
    int best = ranked->order[0];
    float room = -1.0f;
    for (int i = 0; i < ranked->count; ++i) {
        const float here = room_at(&ranked->starts[ranked->order[i]], fighters, fighterCount);
        if (here > room) {
            room = here;
            best = ranked->order[i];
        }
    }
    return best;
}

SpawnSpot SpawnSpacing_Choose(const CVector3 *starts, int startCount, const SpawnFighter *fighters, int fighterCount,
                              const SpawnArena *arena) {
    Ranked ranked = {.starts = starts, .count = startCount < SPAWN_PADS_MAX ? startCount : SPAWN_PADS_MAX};
    rank_starts(&ranked, fighters, fighterCount);
    int best = best_free_start(&ranked, fighters, fighterCount, arena);
    if (best < 0) {
        SpawnSpot spot;
        if (free_beside(&ranked, fighters, fighterCount, arena, &spot)) {
            return spot;
        }
        best = roomiest_start(&ranked, fighters, fighterCount);
    }
    return (SpawnSpot){starts[best], best, false};
}
