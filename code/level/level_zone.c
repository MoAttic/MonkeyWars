/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The zones of a pack arena. The game keeps the zone of a fighter while it holds their x and z, unless the zone has a
 * height range (flag 0x40) and the fighter leaves it. So flat dry tiles never cover water, and dry ranged zones fill
 * the space above each piece of water. */
#include "level/level_zone.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"

enum {
    RECORD_BYTES = 100,
    VERTEX_BYTES = 16,
    TRIANGLE_BYTES = 20,
    BLOCK_BYTES = 20,
    BLOCK_TRIANGLES = 64,
    VERTEX_LIMIT = 65534, /* a corner is a u16 and 0xFFFF means none */
    ZONE_RANGED = 0x40,
    ZONE_WATER = 0x41,
    DRY_RECORD = 0
};

static constexpr float STORED_UNIT = 0.029296875f; /* game units in one step of a stored coordinate */
static constexpr float CAMERA_NEAR = 16.0f;        /* the near plane of the game camera */
static constexpr float FOG_START_LIMIT = 995.0f;
static constexpr float LEAST_RISE = 0.05f; /* a wet face whose normal rises by less than this is a wall, no bed */
static constexpr float BED_SLACK = 10.0f; /* a swimmer resting on the bed stays inside the water */
static constexpr float DRY_DEPTH = 50.0f; /* the dry tiles lie this far under the lowest ground */
static constexpr float RIM = 50.0f;       /* and reach this far past the arena */
static constexpr float SKY = 10000.0f;

/* A zone triangle before it is written. */
typedef struct Zone {
    float x[3], z[3], floor[3], ceiling[3];
    uint16_t record, flags;
} Zone;

typedef struct Zones {
    Zone *items;
    size_t count, capacity;
    bool failed;
} Zones;

typedef struct Water {
    float height, damage;
} Water;

/* The z range of one piece of water at both sides of a slab of x. */
typedef struct Span {
    float low[2], high[2];
    uint16_t record;
} Span;

/* The x where the slabs begin and end. */
typedef struct Cuts {
    float *at;
    size_t count, capacity;
} Cuts;

static int refuse(const LevelSource *source, char *why, size_t capacity, const char *reason) {
    if (snprintf(why, capacity, "%s: collision.bin: %s", source->arena->name, reason) < 0 && capacity)
        why[0] = '\0';
    return MOTECH_ERR_FORMAT;
}

/* Keeps a zone, turned so that the game finds points inside it. One with no area is dropped. */
static void push(Zones *zones, Zone zone) {
    const float turn = (zone.z[1] - zone.z[0]) * (zone.x[2] - zone.x[0]) -
                       (zone.x[1] - zone.x[0]) * (zone.z[2] - zone.z[0]);
    if (fabsf(turn) < 0.5f) return;
    if (turn < 0.0f) {
        float *const rows[] = {zone.x, zone.z, zone.floor, zone.ceiling};
        for (int r = 0; r < 4; ++r) {
            const float kept = rows[r][1];
            rows[r][1] = rows[r][2];
            rows[r][2] = kept;
        }
    }
    if (zones->count == zones->capacity) {
        const size_t capacity = zones->capacity ? zones->capacity * 2 : 64;
        Zone *grown = realloc(zones->items, capacity * sizeof *grown);
        if (!grown) {
            zones->failed = true;
            return;
        }
        zones->items = grown;
        zones->capacity = capacity;
    }
    zones->items[zones->count++] = zone;
}

/* The part of a floor triangle under the water, as water zones. */
static void add_water(Zones *wet, const float corner[3][3], float height, uint16_t record) {
    float kept[4][3];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const float *a = corner[i], *b = corner[(i + 1) % 3];
        if (a[1] < height) memcpy(kept[count++], a, sizeof kept[0]);
        if ((a[1] < height) == (b[1] < height)) continue;
        const float t = (height - a[1]) / (b[1] - a[1]);
        for (int k = 0; k < 3; ++k) kept[count][k] = a[k] + (b[k] - a[k]) * t;
        ++count;
    }
    for (int i = 2; i < count; ++i) {
        const int pick[3] = {0, i - 1, i};
        Zone zone = {.record = record, .flags = ZONE_WATER};
        for (int c = 0; c < 3; ++c) {
            zone.x[c] = kept[pick[c]][0];
            zone.z[c] = kept[pick[c]][2];
            zone.floor[c] = kept[pick[c]][1] - BED_SLACK;
            zone.ceiling[c] = height;
        }
        push(wet, zone);
    }
}

static void z_range(const Zone *zone, float x, float *low, float *high) {
    *low = INFINITY;
    *high = -INFINITY;
    for (int i = 0; i < 3; ++i) {
        const int j = (i + 1) % 3;
        const float ax = zone->x[i], bx = zone->x[j];
        if (x < fminf(ax, bx) - 0.1f || x > fmaxf(ax, bx) + 0.1f) continue;
        float from = zone->z[i], to = zone->z[j];
        if (fabsf(bx - ax) > 0.1f) {
            const float t = fminf(1.0f, fmaxf(0.0f, (x - ax) / (bx - ax)));
            from = to = zone->z[i] + (zone->z[j] - zone->z[i]) * t;
        }
        *low = fminf(*low, fminf(from, to));
        *high = fmaxf(*high, fmaxf(from, to));
    }
}

static int number_order(const void *a, const void *b) {
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static int span_order(const void *a, const void *b) {
    const Span *x = a, *y = b;
    const float p = x->low[0] + x->low[1], q = y->low[0] + y->low[1];
    return (p > q) - (p < q);
}

/* One dry trapezoid between two x, from one pair of z to another. */
static void dry_piece(Zones *out, const float x[2], const float from[2], const float to[2], float y) {
    const float corner_x[4] = {x[0], x[1], x[1], x[0]};
    const float corner_z[4] = {from[0], from[1], to[1], to[0]};
    for (int i = 2; i < 4; ++i) {
        const int pick[3] = {0, i - 1, i};
        Zone zone = {.record = DRY_RECORD};
        for (int c = 0; c < 3; ++c) {
            zone.x[c] = corner_x[pick[c]];
            zone.z[c] = corner_z[pick[c]];
            zone.floor[c] = zone.ceiling[c] = y;
        }
        push(out, zone);
    }
}

static bool add_cut(Cuts *cuts, float x) {
    if (cuts->count == cuts->capacity) {
        const size_t capacity = cuts->capacity ? cuts->capacity * 2 : 256;
        float *grown = realloc(cuts->at, capacity * sizeof *grown);
        if (!grown) return false;
        cuts->at = grown;
        cuts->capacity = capacity;
    }
    cuts->at[cuts->count++] = x;
    return true;
}

/* True for a part of the way along a side that is clear of both its ends. */
static bool within_side(float part) { return part > 1e-3f && part < 1.0f - 1e-3f; }

/* Adds the x where the sides of two zones cross inside both. */
static bool cut_crossings(Cuts *cuts, const Zone *a, const Zone *b) {
    for (int n = 0; n < 9; ++n) {
        const int i = n / 3, j = n % 3, p = (i + 1) % 3, q = (j + 1) % 3;
        const float ax = a->x[p] - a->x[i], az = a->z[p] - a->z[i], bx = b->x[q] - b->x[j], bz = b->z[q] - b->z[j];
        const float det = ax * bz - az * bx;
        if (fabsf(det) < 1e-3f) continue;
        const float dx = b->x[j] - a->x[i], dz = b->z[j] - a->z[i];
        const float t = (dx * bz - dz * bx) / det, u = (dx * az - dz * ax) / det;
        const bool cross = within_side(t) && within_side(u);
        if (cross && !add_cut(cuts, a->x[i] + ax * t)) return false;
    }
    return true;
}

/* The slabs of x end at every corner of the water and where two pieces of it cross, so no two sides cross in a slab. */
static bool find_cuts(Cuts *cuts, const Zones *wet, const float low[3], const float high[3]) {
    bool ok = add_cut(cuts, low[0]) && add_cut(cuts, high[0]);
    for (size_t i = 0; ok && i < wet->count; ++i) {
        for (int c = 0; ok && c < 3; ++c) ok = add_cut(cuts, wet->items[i].x[c]);
        for (size_t k = i + 1; ok && k < wet->count; ++k) ok = cut_crossings(cuts, &wet->items[i], &wet->items[k]);
    }
    if (ok) qsort(cuts->at, cuts->count, sizeof *cuts->at, number_order);
    return ok;
}

/* Tells whether a piece of water lies over a passed piece of another height or damage. */
static bool over_other_water(const Span *spans, size_t at) {
    const float start = spans[at].low[0] + spans[at].low[1] + 1.0f;
    for (size_t k = 0; k < at; ++k) {
        const bool meet = spans[k].high[0] + spans[k].high[1] > start;
        if (meet && spans[k].record != spans[at].record) return true;
    }
    return false;
}

/* The arena less its water, in slabs of x. Beds of one water may lie one over the other, as a shelf over the bed or a
 * fold of a bank does. False when two waters of another height or damage do. Out of memory is left in out->failed. */
static bool dry_tiles(Zones *out, const Zones *wet, const float low[3], const float high[3], float y) {
    Cuts cuts = {0};
    Span *spans = malloc((wet->count + 1) * sizeof *spans);
    bool apart = true;
    if (!spans || !find_cuts(&cuts, wet, low, high)) {
        out->failed = true;
        goto done;
    }
    float x[2] = {cuts.at[0], 0.0f};
    for (size_t n = 1; n < cuts.count && apart; ++n) {
        x[1] = cuts.at[n];
        if (x[1] - x[0] < 0.1f) continue;
        size_t count = 0;
        for (size_t i = 0; i < wet->count; ++i) {
            const Zone *zone = &wet->items[i];
            if (fminf(zone->x[0], fminf(zone->x[1], zone->x[2])) > x[0] + 0.1f ||
                fmaxf(zone->x[0], fmaxf(zone->x[1], zone->x[2])) < x[1] - 0.1f) {
                continue;
            }
            for (int side = 0; side < 2; ++side) {
                z_range(zone, x[side], &spans[count].low[side], &spans[count].high[side]);
            }
            spans[count++].record = zone->record;
        }
        qsort(spans, count, sizeof *spans, span_order);
        float reached[2] = {low[2], low[2]};
        for (size_t i = 0; i < count; ++i) {
            const bool over = spans[i].low[0] < reached[0] - 0.5f || spans[i].low[1] < reached[1] - 0.5f;
            if (over) {
                apart = apart && !over_other_water(spans, i);
            } else {
                dry_piece(out, x, reached, spans[i].low, y);
            }
            for (int side = 0; side < 2; ++side) reached[side] = fmaxf(reached[side], spans[i].high[side]);
        }
        const float edge[2] = {high[2], high[2]};
        dry_piece(out, x, reached, edge, y);
        x[0] = x[1];
    }
done:
    free(cuts.at);
    free(spans);
    return apart;
}

static void put_u16(uint8_t *at, uint16_t value) { memcpy(at, &value, sizeof value); }
static void put_s32(uint8_t *at, int32_t value) { memcpy(at, &value, sizeof value); }
static void put_f32(uint8_t *at, float value) { memcpy(at, &value, sizeof value); }

/* The colour, fog start and far distance of one fog. The alpha byte stays that of the default record. */
static bool put_fog(uint8_t *colour, uint8_t *start, uint8_t *far_at, const float rgb[3], float near_fog,
                    float far_fog) {
    if (!(far_fog > CAMERA_NEAR)) return false;
    for (int k = 0; k < 3; ++k) colour[k] = (uint8_t)lroundf(fminf(1.0f, fmaxf(0.0f, rgb[k])) * 255.0f);
    float at = 0.0f;
    if (near_fog > CAMERA_NEAR) {
        at = 1000.0f * far_fog * (near_fog - CAMERA_NEAR) / (near_fog * (far_fog - CAMERA_NEAR));
    }
    put_s32(start, (int32_t)lroundf(fminf(at, FOG_START_LIMIT)));
    put_f32(far_at, far_fog);
    return true;
}

/* The first region record of level 0, the row every record of a pack arena starts from. */
static bool default_record(MoTechVfs *vfs, uint8_t record[RECORD_BYTES]) {
    void *data = nullptr;
    size_t size = 0;
    if (motech_vfs_read(vfs, "levels/0000/collision.bin", &data, &size) != MOTECH_OK) return false;
    const uint8_t *bytes = data;
    uint32_t head[2] = {0}, leaf[2] = {0}; /* child count and first offset, then row size and row count */
    if (size >= 24) memcpy(head, bytes, sizeof head);
    if (head[0] == 4 && head[1] <= size - 8) memcpy(leaf, bytes + head[1], sizeof leaf);
    const bool ok = leaf[0] == RECORD_BYTES && leaf[1] > 0 && leaf[1] <= (size - head[1] - 8) / RECORD_BYTES;
    for (size_t b = 0; ok && b < RECORD_BYTES; ++b) record[b] = bytes[head[1] + 8 + b * leaf[1]]; /* byte planes */
    motech_vfs_free(data);
    return ok;
}

static int write_records(const LevelSource *source, const Water *waters, size_t water_count, LevelBytes *out,
                         char *why, size_t capacity) {
    const R_Rig *rig = source->rig;
    uint8_t base[RECORD_BYTES];
    if (!default_record(source->vfs, base)) {
        return refuse(source, why, capacity, "levels/0000/collision.bin gives no default region record");
    }
    uint8_t *rows = malloc((water_count + 1) * RECORD_BYTES);
    if (!rows) return MOTECH_ERR_NOMEM;
    bool fog = true;
    for (size_t i = 0; i <= water_count; ++i) {
        uint8_t *row = rows + i * RECORD_BYTES;
        memcpy(row, base, RECORD_BYTES);
        fog = fog && put_fog(row, row + 0x08, row + 0x10, rig->fog_color, rig->fog_near, rig->fog_far);
        if (rig->underwater) {
            fog = fog && put_fog(row + 4, row + 0x0C, row + 0x18, rig->underwater_color, rig->underwater_near,
                                 rig->underwater_far);
        }
        if (i != DRY_RECORD) put_f32(row + 0x20, waters[i - 1].height);
        put_f32(row + 0x24, 1.0f);
        put_s32(row + 0x44, 0);
        put_u16(row + 0x50, i == DRY_RECORD ? 0 : (uint16_t)lroundf(waters[i - 1].damage));
        put_u16(row + 0x52, 0);
        put_u16(row + 0x56, 0); /* no sky layers */
    }
    if (fog) Level_Leaf(out, rows, RECORD_BYTES, (uint32_t)water_count + 1, true);
    free(rows);
    return fog ? MOTECH_OK : refuse(source, why, capacity, "a fog ends before the near plane of the camera");
}

static int32_t stored(float units) { return (int32_t)lroundf(units / STORED_UNIT); }

/* The vertex, triangle and block leaves. Each triangle has its own three corners and no neighbour. */
static bool write_geometry(const Zones *zones, LevelBytes leaves[3]) {
    const size_t count = zones->count, blocks = (count + BLOCK_TRIANGLES - 1) / BLOCK_TRIANGLES;
    uint8_t *vertices = malloc(count * 3 * VERTEX_BYTES + 1);
    uint8_t *triangles = malloc(count * TRIANGLE_BYTES + 1);
    uint8_t *bounds = malloc(blocks * BLOCK_BYTES + 1);
    const bool ok = vertices && triangles && bounds;
    for (size_t i = 0; ok && i < count; ++i) {
        const Zone *zone = &zones->items[i];
        uint8_t *row = triangles + i * TRIANGLE_BYTES;
        put_u16(row, zone->record);
        put_u16(row + 2, zone->flags);
        for (int c = 0; c < 3; ++c) {
            uint8_t *vertex = vertices + (i * 3 + (size_t)c) * VERTEX_BYTES;
            put_s32(vertex, stored(zone->x[c]));
            put_s32(vertex + 4, stored(zone->floor[c]));
            put_s32(vertex + 8, stored(zone->z[c]));
            put_s32(vertex + 12, stored(zone->ceiling[c]));
            put_u16(row + 4 + 2 * (size_t)c, (uint16_t)(i * 3 + (size_t)c));
            put_u16(row + 10 + 2 * (size_t)c, UINT16_MAX);
        }
        put_s32(row + 16, -1);
    }
    for (size_t b = 0; ok && b < blocks; ++b) {
        const size_t first = b * BLOCK_TRIANGLES;
        const size_t held = count - first < BLOCK_TRIANGLES ? count - first : BLOCK_TRIANGLES;
        float box[4] = {INFINITY, INFINITY, -INFINITY, -INFINITY};
        for (size_t i = first; i < first + held; ++i) {
            for (int c = 0; c < 3; ++c) {
                box[0] = fminf(box[0], zones->items[i].x[c] - STORED_UNIT);
                box[1] = fminf(box[1], zones->items[i].z[c] - STORED_UNIT);
                box[2] = fmaxf(box[2], zones->items[i].x[c] + STORED_UNIT);
                box[3] = fmaxf(box[3], zones->items[i].z[c] + STORED_UNIT);
            }
        }
        uint8_t *row = bounds + b * BLOCK_BYTES;
        for (int k = 0; k < 4; ++k) put_f32(row + 4 * (size_t)k, box[k]);
        put_s32(row + 16, (int32_t)held);
    }
    if (ok) {
        Level_Leaf(&leaves[0], vertices, VERTEX_BYTES, (uint32_t)(count * 3), true);
        Level_Leaf(&leaves[1], triangles, TRIANGLE_BYTES, (uint32_t)count, true);
        Level_Leaf(&leaves[2], bounds, BLOCK_BYTES, (uint32_t)blocks, true);
    }
    free(vertices);
    free(triangles);
    free(bounds);
    return ok;
}

/* The arena box with its collision mesh and the rim around it, and the lowest ground. */
static float unit_bounds(const LevelSource *source, float low[3], float high[3]) {
    const Pack_CollisionMesh *solid = &source->file->solid;
    Level_BoxToUnits(source->low, source->high, low, high);
    float ground = low[1];
    for (uint32_t i = 0; i < solid->vert_count; ++i) {
        float at[3];
        Level_ToUnits(solid->verts[i], at);
        for (int k = 0; k < 3; ++k) {
            low[k] = fminf(low[k], at[k]);
            high[k] = fmaxf(high[k], at[k]);
        }
        ground = fminf(ground, at[1]);
    }
    low[0] -= RIM;
    low[2] -= RIM;
    high[0] += RIM;
    high[2] += RIM;
    return ground;
}

/* The index of the water of a height and damage, which is added when it is new. */
static size_t water_of(Water *waters, size_t *count, float height, float damage) {
    size_t w = 0;
    while (w < *count) {
        const bool same = waters[w].height == height && waters[w].damage == damage;
        if (same) break;
        ++w;
    }
    if (w == *count) waters[(*count)++] = (Water){height, damage};
    return w;
}

/* The water zones of one wet triangle, none when it is a wall. */
static void add_wet(const LevelSource *source, uint32_t i, Water *waters, size_t *water_count, Zones *zones) {
    const Pack_CollisionMesh *solid = &source->file->solid;
    const Pack_Surface *surface = &source->file->surfaces[solid->surface[i]];
    float corner[3][3], ab[3], ac[3];
    Level_TriangleToUnits(solid, i, corner);
    for (int k = 0; k < 3; ++k) {
        ab[k] = corner[1][k] - corner[0][k];
        ac[k] = corner[2][k] - corner[0][k];
    }
    const float normal[3] = {ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                             ab[0] * ac[1] - ab[1] * ac[0]};
    const float length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    if (!(normal[1] > LEAST_RISE * length)) return;
    const float height = surface->water_y * LEVEL_UNITS_PER_METRE;
    const size_t w = water_of(waters, water_count, height, surface->damage);
    add_water(zones, corner, height, (uint16_t)(w + 1));
}

/* The water zones of all solid wet surfaces. */
static int wet_surfaces(const LevelSource *source, Water *waters, size_t *water_count, Zones *zones, char *why,
                        size_t capacity) {
    const Pack_ArenaFile *file = source->file;
    for (uint32_t i = 0; i < file->solid.tri_count; ++i) {
        const Pack_Surface *surface = &file->surfaces[file->solid.surface[i]];
        if (!surface->solid) continue;
        if (surface->wet) {
            add_wet(source, i, waters, water_count, zones);
        } else if (surface->damage > 0.0f) {
            return refuse(source, why, capacity, "a dry surface has damage, which no zone carries");
        }
    }
    return MOTECH_OK;
}

/* The dry space over each piece of water, up to the top. */
static void cover_water(Zones *zones, size_t water_zones, float top) {
    for (size_t i = 0; i < water_zones && !zones->failed; ++i) {
        Zone over = zones->items[i];
        over.record = DRY_RECORD;
        over.flags = ZONE_RANGED;
        for (int c = 0; c < 3; ++c) {
            over.floor[c] = over.ceiling[c];
            over.ceiling[c] = top;
        }
        push(zones, over);
    }
}

/* Adds the dry tiles around the water. False when memory ran out. */
static bool tile_dry(Zones *zones, size_t water_zones, const float low[3], const float high[3], float y, bool *apart) {
    const Zones wet = {.items = zones->items, .count = water_zones};
    Zones dry = {0};
    *apart = dry_tiles(&dry, &wet, low, high, y);
    for (size_t i = 0; i < dry.count; ++i) push(zones, dry.items[i]);
    const bool short_of_memory = dry.failed || zones->failed;
    free(dry.items);
    return !short_of_memory;
}

static bool whole(const LevelBytes *collision, const LevelBytes leaves[4]) {
    bool ok = !collision->failed;
    for (int i = 0; i < 4; ++i) ok = ok && !leaves[i].failed;
    return ok;
}

int LevelZone_Build(const LevelSource *source, LevelBytes *collision, char *why, size_t capacity) {
    Zones zones = {0};
    Water *waters = malloc(((size_t)source->file->surface_count + 1) * sizeof *waters);
    size_t water_count = 0;
    LevelBytes leaves[4] = {0};
    int status = MOTECH_ERR_NOMEM;
    float low[3], high[3];
    if (!waters) goto done;
    const float ground = unit_bounds(source, low, high);

    /* The water zones come first: the game takes the first ranged zone that holds a point. */
    status = wet_surfaces(source, waters, &water_count, &zones, why, capacity);
    if (status != MOTECH_OK) goto done;
    status = MOTECH_ERR_NOMEM;
    const size_t water_zones = zones.count;
    if (water_zones && !source->rig->underwater) {
        status = refuse(source, why, capacity, "the arena has water and atmosphere.json has no underwater fog");
        goto done;
    }
    cover_water(&zones, water_zones, high[1] + SKY);
    bool apart = true;
    if (!tile_dry(&zones, water_zones, low, high, ground - DRY_DEPTH, &apart)) goto done;
    if (!apart) {
        status = refuse(source, why, capacity, "two waters of another height or damage lie one over the other");
        goto done;
    }
    if (zones.count * 3 > VERTEX_LIMIT) {
        status = refuse(source, why, capacity, "the water needs more zone corners than 65534");
        goto done;
    }
    status = write_records(source, waters, water_count, &leaves[0], why, capacity);
    if (status != MOTECH_OK) goto done;
    status = MOTECH_ERR_NOMEM;
    if (!write_geometry(&zones, &leaves[1])) goto done;
    Level_Directory(collision, leaves, 4);
    if (whole(collision, leaves)) status = MOTECH_OK;
done:
    if (status == MOTECH_ERR_NOMEM) refuse(source, why, capacity, "memory ran out");
    for (int i = 0; i < 4; ++i) Level_BytesFree(&leaves[i]);
    free(zones.items);
    free(waters);
    return status;
}
