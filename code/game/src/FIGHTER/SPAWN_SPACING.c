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

SpawnSpot SpawnSpacing_Choose(const CVector3 *starts, int startCount, const SpawnFighter *fighters, int fighterCount,
                              const SpawnArena *arena) {
    static const float around[8][2] = {{1.0f, 0.0f},  {0.7071f, 0.7071f},   {0.0f, 1.0f},  {-0.7071f, 0.7071f},
                                       {-1.0f, 0.0f}, {-0.7071f, -0.7071f}, {0.0f, -1.0f}, {0.7071f, -0.7071f}};
    float distance[SPAWN_PADS_MAX];
    int order[SPAWN_PADS_MAX];
    if (startCount > SPAWN_PADS_MAX) {
        startCount = SPAWN_PADS_MAX;
    }
    /* The farthest from its nearest opponent first, the later one first on a tie. */
    for (int i = 0; i < startCount; ++i) {
        distance[i] = nearest_opponent(&starts[i], fighters, fighterCount);
        int slot = i;
        for (; slot > 0 && distance[order[slot - 1]] <= distance[i]; --slot) {
            order[slot] = order[slot - 1];
        }
        order[slot] = i;
    }

    int best = -1;
    int bestRank = -1;
    for (int i = 0; i < startCount && bestRank < SAFE; ++i) {
        const int pad = order[i];
        if (taken(&starts[pad], fighters, fighterCount)) {
            continue;
        }
        const bool contested = distance[pad] < SPAWN_CONTEST_DISTANCE;
        /* A sight line costs a sweep, so it is asked only where it can still change the choice. */
        if ((contested ? CONTESTED : SAFE) <= bestRank) {
            continue;
        }
        const bool seen = watched(&starts[pad], fighters, fighterCount, arena);
        const int rank = contested ? (seen ? CONTESTED_SEEN : CONTESTED) : (seen ? SEEN : SAFE);
        if (rank > bestRank) {
            best = pad;
            bestRank = rank;
        }
    }
    if (best >= 0) {
        return (SpawnSpot){starts[best], best, false};
    }

    for (int ring = 1; ring <= SPAWN_RINGS; ++ring) {
        const float radius = (float)ring * SPAWN_RING_DISTANCE;
        for (int i = 0; i < startCount; ++i) {
            const int pad = order[i];
            for (int side = 0; side < 8; ++side) {
                CVector3 at;
                if (beside(&starts[pad], around[side][0] * radius, around[side][1] * radius, arena, &at) &&
                    !taken(&at, fighters, fighterCount)) {
                    return (SpawnSpot){at, pad, true};
                }
            }
        }
    }

    float room = -1.0f;
    for (int i = 0; i < startCount; ++i) {
        const float here = room_at(&starts[order[i]], fighters, fighterCount);
        if (here > room) {
            room = here;
            best = order[i];
        }
    }
    return (SpawnSpot){starts[best], best, false};
}
