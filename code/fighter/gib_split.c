/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file gib_split.c
 * @brief Cuts a posed fighter into six capped parts. A triangle that a cut crosses is cut where the plane of the sheet crosses its
 * edges in the standing space, and each new corner is posed as its edge is. So the cut runs straight over the skin in any pose.
 */
#include "fighter/gib_split.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_hash.h"

/* A cut keeps this share of an edge on each side, so no piece has two corners at one place. */
static constexpr float EDGE_MARGIN = 0x1p-6f;
/* A triangle grows by one corner for each part that is cut from it. */
enum { POLYGON_MOST = 8 };
static constexpr float CAP_SINK = 0.15f; /* how deep the middle of a cap sinks, as a share of its reach */
/* The search of the smallest box. */
enum { BOX_WAYS = 64, BOX_STARTS = 4, BOX_TRIES = 2, BOX_STEPS = 6, AXIS_ROUNDS = 24 };
static constexpr float QUARTER_TURN = 1.5707963f; /* radians. A box looks the same after one */
static constexpr float BOX_TURN = 0.4f;          /* radians, the first turn it tries. Each step halves it */
static constexpr float BOX_THIN = 0.01f;         /* metres. A flat part still has a volume to compare */
static constexpr float GOLDEN_TURN = 2.3999632f; /* radians from one way to the next, which spreads them evenly */
static constexpr float WAY_KEPT = 1.0e-4f;       /* of the last way, so points in one place leave it as it is */

/* ---- the cut ---- */

/* A corner where it is drawn and where it stands. */
typedef struct Corner {
    MoTechSceneVertex seen;
    MoTechVec3 stand;
    uint8_t part;
} Corner;

typedef struct Polygon {
    Corner corner[POLYGON_MOST];
    size_t count;
} Polygon;

/* One end of a cut side. */
typedef struct End {
    MoTechVec3 stand, seen;
} End;

/* One side of a cut, in the direction of the surface that ends there. */
typedef struct Segment {
    End a, b;
} Segment;

/* What one part takes from the triangles. A null array only counts. */
typedef struct Sink {
    uint32_t part;
    MoTechSceneVertex *vertices;
    uint32_t *surfaces;
    uint32_t surface; /* of the triangle in work */
    size_t triangles;
    Segment *segments;
    size_t segment_count;
    MoTechVec3 wound; /* the middle of the largest cap so far, and its reach */
    float wound_reach;
} Sink;

static bool same_place(MoTechVec3 a, MoTechVec3 b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

static bool comes_first(MoTechVec3 a, MoTechVec3 b) {
    if (a.x != b.x) {
        return a.x < b.x;
    }
    if (a.y != b.y) {
        return a.y < b.y;
    }
    return a.z < b.z;
}

static float mix(float a, float b, float s) {
    return a + (b - a) * s;
}

static MoTechVec3 mix3(MoTechVec3 a, MoTechVec3 b, float s) {
    return motech_vec3_add(a, motech_vec3_scale(motech_vec3_sub(b, a), s));
}

/* A new corner on an edge. It belongs to the torso until another cut takes it. */
static Corner mix_corner(const Corner *a, const Corner *b, float s) {
    Corner out = {.seen = {.position = mix3(a->seen.position, b->seen.position, s),
                           .normal = motech_vec3_normalize(mix3(a->seen.normal, b->seen.normal, s)),
                           .u = mix(a->seen.u, b->seen.u, s),
                           .v = mix(a->seen.v, b->seen.v, s)},
                  .stand = mix3(a->stand, b->stand, s),
                  .part = GIB_TORSO};
    for (size_t i = 0; i < 4; i++) {
        out.seen.color[i] = mix(a->seen.color[i], b->seen.color[i], s);
    }
    return out;
}

/* Where the cut of a part crosses an edge. Both triangles of an edge walk it from the same end, so they cut it at the same bits.
 * An edge that leaves the bounds of the part crosses no plane and is cut half way. */
static Corner edge_cut(const GibRegion *region, const Corner *a, const Corner *b) {
    if (comes_first(b->stand, a->stand)) {
        const Corner *swap = a;
        a = b;
        b = swap;
    }
    const float da = Pack_GibBeyond(region, a->stand);
    const float db = Pack_GibBeyond(region, b->stand);
    float share = 0.5f;
    if (da * db < 0.0f) {
        share = fminf(fmaxf(da / (da - db), EDGE_MARGIN), 1.0f - EDGE_MARGIN);
    }
    return mix_corner(a, b, share);
}

static void triangle_out(Sink *sink, const MoTechSceneVertex *a, const MoTechSceneVertex *b,
                         const MoTechSceneVertex *c) {
    if (sink->vertices != nullptr) {
        MoTechSceneVertex *at = &sink->vertices[sink->triangles * 3];
        at[0] = *a;
        at[1] = *b;
        at[2] = *c;
        sink->surfaces[sink->triangles] = sink->surface;
    }
    ++sink->triangles;
}

/* Writes a convex piece as a fan, when its part is the one in work. */
static void piece(Sink *sink, uint32_t part, const Polygon *polygon) {
    for (size_t i = 2; part == sink->part && i < polygon->count; i++) {
        triangle_out(sink, &polygon->corner[0].seen, &polygon->corner[i - 1].seen, &polygon->corner[i].seen);
    }
}

static void side(Sink *sink, uint32_t part, const Corner *a, const Corner *b) {
    if (part != sink->part) {
        return;
    }
    if (sink->segments != nullptr) {
        sink->segments[sink->segment_count] =
            (Segment){{a->stand, a->seen.position}, {b->stand, b->seen.position}};
    }
    ++sink->segment_count;
}

static void push(Polygon *polygon, const Corner *corner) {
    polygon->corner[polygon->count++] = *corner;
}

/* Cuts the corners of one part from a polygon. The rest stays, with the torso along the cut. */
static void carve(const GibMesh *mesh, uint8_t part, Polygon *polygon, Sink *sink) {
    Polygon taken = {.count = 0}, rest = {.count = 0};
    Corner leave = {0}, enter = {0};
    bool crosses = false;
    for (size_t i = 0; i < polygon->count; i++) {
        const Corner *a = &polygon->corner[i];
        const Corner *b = &polygon->corner[(i + 1) % polygon->count];
        const bool from = a->part == part, to = b->part == part;
        push(from ? &taken : &rest, a);
        if (from == to) {
            continue;
        }
        const Corner cut = edge_cut(&mesh->regions[part], a, b);
        push(&taken, &cut);
        push(&rest, &cut);
        *(from ? &leave : &enter) = cut;
        crosses = true;
    }
    piece(sink, part, &taken);
    if (crosses) {
        side(sink, part, &leave, &enter);
        side(sink, GIB_TORSO, &enter, &leave);
    }
    *polygon = rest;
}

static void split_triangle(const GibMesh *mesh, Polygon *polygon, Sink *sink) {
    for (uint8_t part = GIB_HEAD; part < GIB_PARTS; part++) {
        bool has = false;
        for (size_t i = 0; i < polygon->count; i++) {
            has = has || polygon->corner[i].part == part;
        }
        if (has) {
            carve(mesh, part, polygon, sink);
        }
    }
    piece(sink, GIB_TORSO, polygon);
}

static void walk(const GibMesh *mesh, Sink *sink) {
    for (size_t i = 0; i < mesh->triangle_count; i++) {
        Polygon polygon = {.count = 0};
        for (size_t k = i * 3; k < i * 3 + 3; k++) {
            const Corner corner = {mesh->vertices[k], mesh->standing[k], mesh->parts[k]};
            push(&polygon, &corner);
        }
        sink->surface = mesh->surfaces[i];
        split_triangle(mesh, &polygon, sink);
    }
}

/* ---- the caps ---- */

static void swap_segments(Segment *a, Segment *b) {
    const Segment held = *a;
    *a = *b;
    *b = held;
}

/* Brings a side that no other side leads to to the front. Skin that is open on its edge gives such an open row of sides, and a
 * loop has none. */
static void open_first(Segment *segments, size_t count) {
    for (size_t i = 0; i < count; i++) {
        bool led = false;
        for (size_t k = 0; k < count; k++) {
            led = led || same_place(segments[k].b.stand, segments[i].a.stand);
        }
        if (!led) {
            swap_segments(&segments[0], &segments[i]);
            return;
        }
    }
}

/* Gathers the row of cut sides that starts at `segments[0]` and returns its length. */
static size_t gather(Segment *segments, size_t count) {
    open_first(segments, count);
    size_t length = 1;
    MoTechVec3 end = segments[0].b.stand;
    for (size_t at = 1; at < count && !same_place(end, segments[0].a.stand); at++) {
        if (same_place(segments[at].a.stand, end)) {
            swap_segments(&segments[at], &segments[length]);
            end = segments[length].b.stand;
            at = length;
            length++;
        }
    }
    return length;
}

/* The round of a cap: its middle, the axes across it and how far its rim reaches. */
typedef struct Round {
    MoTechVec3 middle, out, first, second;
    float reach;
} Round;

static Round round_of(const Segment *row, size_t length) {
    Round round = {.middle = {0, 0, 0}};
    for (size_t i = 0; i < length; i++) {
        round.middle = motech_vec3_add(round.middle, motech_vec3_scale(row[i].a.seen, 1.0f / (float)length));
    }
    MoTechVec3 out = {0, 0, 0};
    for (size_t i = 0; i < length; i++) {
        const MoTechVec3 a = motech_vec3_sub(row[i].a.seen, round.middle);
        const MoTechVec3 b = motech_vec3_sub(row[i].b.seen, round.middle);
        out = motech_vec3_add(out, motech_vec3_cross(b, a));
        round.reach = fmaxf(round.reach, motech_vec3_length(a));
    }
    MoTechVec3 aside = {1.0f, 0.0f, 0.0f};
    round.out = motech_vec3_normalize(out);
    if (fabsf(round.out.x) > 0.9f) {
        aside = (MoTechVec3){0.0f, 1.0f, 0.0f};
    }
    round.first = motech_vec3_normalize(motech_vec3_cross(round.out, aside));
    round.second = motech_vec3_cross(round.out, round.first);
    return round;
}

/* A corner of a cap. The round of the cap fills the picture of the skin. */
static MoTechSceneVertex cap_corner(const Round *round, MoTechVec3 at, MoTechVec3 normal) {
    const MoTechVec3 from = motech_vec3_sub(at, round->middle);
    const float share = round->reach > 0.0f ? 0.5f / round->reach : 0.0f;
    return (MoTechSceneVertex){.position = at,
                               .normal = normal,
                               .color = {1.0f, 1.0f, 1.0f, 1.0f},
                               .u = 0.5f + share * motech_vec3_dot(from, round->first),
                               .v = 0.5f + share * motech_vec3_dot(from, round->second)};
}

static void cap_triangle(const Round *round, Sink *sink, MoTechVec3 a, MoTechVec3 b) {
    const MoTechVec3 apex = motech_vec3_sub(round->middle, motech_vec3_scale(round->out, CAP_SINK * round->reach));
    const MoTechVec3 normal =
        motech_vec3_normalize(motech_vec3_cross(motech_vec3_sub(a, b), motech_vec3_sub(apex, b)));
    const MoTechSceneVertex corner[3] = {cap_corner(round, b, normal), cap_corner(round, a, normal),
                                         cap_corner(round, apex, normal)};
    sink->surface = GIB_CAP;
    triangle_out(sink, &corner[0], &corner[1], &corner[2]);
}

/* Closes one row with a fan to a sunken point, and the way from its end to its start when that is open. */
static void cap_row(const Segment *row, size_t length, Sink *sink) {
    const Round round = round_of(row, length);
    for (size_t i = 0; i < length; i++) {
        cap_triangle(&round, sink, row[i].a.seen, row[i].b.seen);
    }
    if (!same_place(row[length - 1].b.stand, row[0].a.stand)) {
        cap_triangle(&round, sink, row[length - 1].b.seen, row[0].a.seen);
    }
    if (round.reach > sink->wound_reach) {
        sink->wound = round.middle;
        sink->wound_reach = round.reach;
    }
}

/* ---- the box of a part ---- */

/* The box around some points along the axes of a turn. */
static GibBox box_along(const MoTechVec3 *points, size_t count, MoTechQuat turn) {
    static const MoTechVec3 units[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    float least[3], most[3];
    for (size_t axis = 0; axis < 3; axis++) { /* the search asks this hundreds of times, so no point is turned */
        const MoTechVec3 way = motech_quat_rotate(turn, units[axis]);
        float bottom = INFINITY, top = -INFINITY;
        for (size_t i = 0; i < count; i++) {
            const float along = points[i].x * way.x + points[i].y * way.y + points[i].z * way.z;
            bottom = along < bottom ? along : bottom;
            top = along > top ? along : top;
        }
        least[axis] = bottom;
        most[axis] = top;
    }
    const MoTechVec3 low = {least[0], least[1], least[2]}, high = {most[0], most[1], most[2]};
    return (GibBox){motech_quat_rotate(turn, motech_vec3_scale(motech_vec3_add(low, high), 0.5f)),
                    motech_vec3_scale(motech_vec3_sub(high, low), 0.5f), turn, true};
}

static float volume_of(const GibBox *box) {
    return fmaxf(box->half.x, BOX_THIN) * fmaxf(box->half.y, BOX_THIN) * fmaxf(box->half.z, BOX_THIN);
}

/* The points that lie the farthest out in ways spread evenly over a half sphere. The search looks at these alone. */
static void outer_points(const MoTechSceneVertex *vertices, size_t count, MoTechVec3 out[BOX_WAYS * 2]) {
    for (size_t w = 0; w < BOX_WAYS; w++) {
        const float up = ((float)w + 0.5f) / (float)BOX_WAYS;
        const float aside = sqrtf(1.0f - up * up);
        const float angle = GOLDEN_TURN * (float)w;
        const MoTechVec3 way = {aside * cosf(angle), up, aside * sinf(angle)};
        size_t least = 0, most = 0;
        float low = INFINITY, high = -INFINITY;
        for (size_t i = 0; i < count; i++) {
            const float along = motech_vec3_dot(vertices[i].position, way);
            if (along < low) {
                low = along;
                least = i;
            }
            if (along > high) {
                high = along;
                most = i;
            }
        }
        out[w * 2] = vertices[least].position;
        out[w * 2 + 1] = vertices[most].position;
    }
}

/* The turn that lays y along the longest way through some points. */
static MoTechQuat long_way(const MoTechVec3 *points, size_t count) {
    MoTechVec3 middle = {0, 0, 0};
    for (size_t i = 0; i < count; i++) {
        middle = motech_vec3_add(middle, motech_vec3_scale(points[i], 1.0f / (float)count));
    }
    MoTechVec3 way = motech_vec3_normalize(motech_vec3(1.0f, 2.0f, 1.5f)); /* across no axis of the world */
    for (int round = 0; round < AXIS_ROUNDS; round++) { /* each turns it further to the long way */
        MoTechVec3 next = motech_vec3_scale(way, WAY_KEPT);
        for (size_t i = 0; i < count; i++) {
            const MoTechVec3 from = motech_vec3_sub(points[i], middle);
            next = motech_vec3_add(next, motech_vec3_scale(from, motech_vec3_dot(from, way)));
        }
        way = motech_vec3_normalize(next);
    }
    if (way.y < 0.0f) {
        way = motech_vec3_scale(way, -1.0f);
    }
    return motech_quat_normalize(motech_quat(way.z, 0.0f, -way.x, 1.0f + way.y));
}

/* Turns a box a little about one of its axes, and keeps the turn when the box gets smaller. */
static bool try_turn(const MoTechVec3 *points, size_t axis, float angle, GibBox *best) {
    float half[3] = {0.0f, 0.0f, 0.0f};
    half[axis] = sinf(0.5f * angle);
    const MoTechQuat step = {half[0], half[1], half[2], cosf(0.5f * angle)};
    const GibBox turned =
        box_along(points, (size_t)BOX_WAYS * 2, motech_quat_normalize(motech_quat_mul(best->rotation, step)));
    if (volume_of(&turned) >= volume_of(best)) {
        return false;
    }
    *best = turned;
    return true;
}

/* Turns a box in ever smaller turns for as long as it gets smaller. */
static void shrink(const MoTechVec3 *points, GibBox *best) {
    float angle = BOX_TURN;
    for (int step = 0; step < BOX_STEPS; step++) {
        bool smaller = true;
        for (int tries = 0; smaller && tries < BOX_TRIES; tries++) {
            smaller = false;
            for (size_t axis = 0; axis < 3; axis++) {
                smaller = try_turn(points, axis, angle, best) || smaller;
                smaller = try_turn(points, axis, -angle, best) || smaller;
            }
        }
        angle *= 0.5f;
    }
}

/* The turn of the smallest box found. One start can end in a box that only small turns make larger, so the search starts at
 * the axes of the world and at a few turns about the long way. */
static MoTechQuat smallest_turn(const MoTechSceneVertex *vertices, size_t count) {
    MoTechVec3 points[BOX_WAYS * 2];
    const size_t outer = (size_t)BOX_WAYS * 2;
    outer_points(vertices, count, points);
    GibBox best = box_along(points, outer, motech_quat_identity());
    shrink(points, &best);
    const MoTechQuat along = long_way(points, outer);
    for (int start = 0; start < BOX_STARTS; start++) {
        const float half = 0.5f * QUARTER_TURN * (float)start / (float)BOX_STARTS;
        const MoTechQuat about = {0.0f, sinf(half), 0.0f, cosf(half)};
        GibBox box = box_along(points, outer, motech_quat_normalize(motech_quat_mul(along, about)));
        shrink(points, &box);
        if (volume_of(&box) < volume_of(&best)) {
            best = box;
        }
    }
    return best.rotation;
}

GibBox Gib_BoxAround(const MoTechSceneVertex *vertices, size_t count) {
    if (vertices == nullptr || count == 0) {
        return (GibBox){.rotation = motech_quat_identity()};
    }
    const MoTechQuat turn = smallest_turn(vertices, count);
    const MoTechQuat back = motech_quat_inverse(turn);
    MoTechVec3 low = {INFINITY, INFINITY, INFINITY}, high = {-INFINITY, -INFINITY, -INFINITY};
    for (size_t i = 0; i < count; i++) {
        const MoTechVec3 p = motech_quat_rotate(back, vertices[i].position);
        low = motech_vec3(fminf(low.x, p.x), fminf(low.y, p.y), fminf(low.z, p.z));
        high = motech_vec3(fmaxf(high.x, p.x), fmaxf(high.y, p.y), fmaxf(high.z, p.z));
    }
    const MoTechVec3 middle = motech_vec3_scale(motech_vec3_add(low, high), 0.5f);
    return (GibBox){motech_quat_rotate(turn, middle), motech_vec3_scale(motech_vec3_sub(high, low), 0.5f), turn, true};
}

/* Finds the box of a part and takes its vertices into the space of it. */
static GibBox box_part(MoTechSceneVertex *vertices, size_t count) {
    const GibBox box = Gib_BoxAround(vertices, count);
    const MoTechQuat back = motech_quat_inverse(box.rotation);
    for (size_t i = 0; i < count; i++) {
        vertices[i].position = motech_quat_rotate(back, motech_vec3_sub(vertices[i].position, box.center));
        vertices[i].normal = motech_quat_rotate(back, vertices[i].normal);
    }
    return box;
}

static void write_part(const GibMesh *mesh, Sink *sink) {
    walk(mesh, sink);
    for (size_t first = 0; first < sink->segment_count;) {
        const size_t length = gather(&sink->segments[first], sink->segment_count - first);
        cap_row(&sink->segments[first], length, sink);
        first += length;
    }
}

void Gib_SplitFree(GibSplit *split) {
    if (split == nullptr) {
        return;
    }
    free(split->vertices);
    free(split->surfaces);
    *split = (GibSplit){0};
}

static bool mesh_valid(const GibMesh *mesh) {
    if (mesh->vertices == nullptr || mesh->standing == nullptr || mesh->parts == nullptr) {
        return false;
    }
    if (mesh->surfaces == nullptr || mesh->regions == nullptr || mesh->triangle_count == 0) {
        return false;
    }
    for (size_t i = 0; i < (size_t)mesh->triangle_count * 3; i++) {
        const float seen = motech_vec3_largest(mesh->vertices[i].position);
        if (mesh->parts[i] >= GIB_PARTS || !isfinite(seen) || !isfinite(motech_vec3_largest(mesh->standing[i]))) {
            return false;
        }
    }
    return true;
}

/* Puts the vertices of a part, its caps too, into the space of its box. */
static GibPart finish_part(size_t first, const Sink *sink) {
    GibPart part = {.first_triangle = (uint32_t)first,
                    .triangle_count = (uint32_t)sink->triangles,
                    .box = box_part(sink->vertices, sink->triangles * 3)};
    if (sink->wound_reach > 0.0f) {
        part.wound = motech_quat_rotate(motech_quat_inverse(part.box.rotation),
                                        motech_vec3_sub(sink->wound, part.box.center));
    }
    return part;
}

int Gib_Split(const GibMesh *mesh, GibSplit *out) {
    if (mesh == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    *out = (GibSplit){0};
    if (!mesh_valid(mesh)) {
        return MOTECH_ERR_INVALID;
    }
    size_t total = 0, most = 0;
    for (uint32_t name = 0; name < GIB_PARTS; name++) {
        Sink count = {.part = name};
        walk(mesh, &count);
        total += count.triangles + count.segment_count * 2; /* a row of one side takes a second triangle to close */
        most = count.segment_count > most ? count.segment_count : most;
    }
    Segment *segments = calloc(most + 1, sizeof *segments);
    out->vertices = calloc(total * 3, sizeof *out->vertices);
    out->surfaces = calloc(total, sizeof *out->surfaces);
    if (segments == nullptr || out->vertices == nullptr || out->surfaces == nullptr) {
        free(segments);
        Gib_SplitFree(out);
        return MOTECH_ERR_NOMEM;
    }
    size_t written = 0;
    for (uint32_t name = 0; name < GIB_PARTS; name++) {
        Sink sink = {.part = name,
                     .vertices = &out->vertices[written * 3],
                     .surfaces = &out->surfaces[written],
                     .segments = segments};
        write_part(mesh, &sink);
        out->parts[name] = finish_part(written, &sink);
        written += sink.triangles;
    }
    free(segments);
    return MOTECH_OK;
}

/* ---- from a model to the models of its parts ---- */

static bool mirrors(const float m[16]) {
    const MoTechVec3 x = {m[0], m[1], m[2]}, y = {m[4], m[5], m[6]}, z = {m[8], m[9], m[10]};
    return motech_vec3_dot(motech_vec3_cross(x, y), z) < 0.0f;
}

/* The arrays of a cut that live only while it is made. */
typedef struct Posed {
    uint16_t *bones;      /* of each model vertex */
    MoTechVec3 *places;   /* of each model vertex, in metres in the world */
    MoTechVec3 *standing; /* of each model vertex */
    uint8_t *labels;      /* the part of each model vertex */
    uint16_t *corners;    /* the model vertex of each corner that is drawn */
    MoTechSceneVertex *vertices;
    MoTechVec3 *stands;
    uint8_t *parts;
    uint32_t *surfaces;
    uint32_t corner_count;
} Posed;

static void posed_free(Posed *posed) {
    free(posed->bones);
    free(posed->places);
    free(posed->standing);
    free(posed->labels);
    free(posed->corners);
    free(posed->vertices);
    free(posed->stands);
    free(posed->parts);
    free(posed->surfaces);
}

static bool posed_alloc(Posed *posed, const Pack_Model *model) {
    posed->bones = calloc(model->vertex_count, sizeof *posed->bones);
    posed->places = calloc(model->vertex_count, sizeof *posed->places);
    posed->standing = calloc(model->vertex_count, sizeof *posed->standing);
    posed->labels = calloc(model->vertex_count, sizeof *posed->labels);
    posed->corners = calloc(model->index_count, sizeof *posed->corners);
    posed->vertices = calloc(model->index_count, sizeof *posed->vertices);
    posed->stands = calloc(model->index_count, sizeof *posed->stands);
    posed->parts = calloc(model->index_count, sizeof *posed->parts);
    posed->surfaces = calloc(model->index_count / 3, sizeof *posed->surfaces);
    const bool of_places = posed->places != nullptr && posed->standing != nullptr;
    const bool of_vertices = posed->bones != nullptr && posed->labels != nullptr && posed->corners != nullptr;
    const bool of_corners = posed->vertices != nullptr && posed->stands != nullptr && posed->parts != nullptr;
    return of_places && of_vertices && of_corners && posed->surfaces != nullptr;
}

/* The bone of each vertex that is drawn, where the pose puts it and where it stands. */
static int pose_vertices(Posed *posed, const GibSource *source) {
    const Pack_Model *model = source->model;
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        const uint32_t whole = source->drawn[p] ? part->index_count - part->index_count % 3 : 0;
        for (uint32_t i = 0; i < whole; ++i) {
            const uint16_t v = model->indices[part->first_index + i];
            uint32_t bone = part->bone;
            if (model->vertex_bones != nullptr) {
                bone = model->vertex_bones[v];
            }
            if (bone >= source->bone_count) {
                return MOTECH_ERR_FORMAT;
            }
            const float *at = model->vertices[v].position;
            posed->bones[v] = (uint16_t)bone;
            posed->places[v] = motech_vec3_scale(Pack_GibPlace(source->posed[bone], at), 1.0f / source->units);
            posed->standing[v] = Pack_GibPlace(source->standing[bone], at);
            posed->surfaces[posed->corner_count / 3] = p;
            posed->corners[posed->corner_count++] = v;
        }
    }
    return MOTECH_OK;
}

static int label_vertices(Posed *posed, const GibSource *source) {
    const GibStand stand = {.places = posed->standing,
                            .bones = posed->bones,
                            .vertex_count = source->model->vertex_count,
                            .corners = posed->corners,
                            .corner_count = posed->corner_count};
    return Pack_GibLabel(&stand, source->sheet, posed->labels);
}

static MoTechSceneVertex posed_vertex(const Posed *posed, const GibSource *source, uint16_t v) {
    const Pack_Model *model = source->model;
    const R_Vertex *from = &model->vertices[v];
    MoTechSceneVertex out = {.position = posed->places[v], .u = from->uv[0], .v = from->uv[1]};
    if (model->normals != nullptr) {
        const float *m = source->posed[posed->bones[v]];
        const MoTechVec3 origin = {m[12], m[13], m[14]};
        out.normal = motech_vec3_normalize(motech_vec3_sub(Pack_GibPlace(m, model->normals[v]), origin));
    }
    memcpy(out.color, from->color, sizeof out.color);
    return out;
}

/* Lays out every triangle that is drawn, turned round where the pose mirrors it. */
static void pose_triangles(Posed *posed, const GibSource *source) {
    for (uint32_t first = 0; first < posed->corner_count; first += 3) {
        const uint16_t *corner = &posed->corners[first];
        const bool turned = mirrors(source->posed[posed->bones[corner[0]]]);
        for (uint32_t k = 0; k < 3; ++k) {
            uint32_t from = k;
            if (turned && k != 0) {
                from = 3 - k;
            }
            const uint16_t v = corner[from];
            posed->vertices[first + k] = posed_vertex(posed, source, v);
            posed->stands[first + k] = posed->standing[v];
            posed->parts[first + k] = posed->labels[v];
        }
    }
}

/* The vertices of one model, each kept once. */
typedef struct Weld {
    uint32_t *table; /* a vertex number and one, 0 for empty */
    size_t slots;
} Weld;

/* Two vertices weld only when they match to the bit, as their hash does. */
static bool same_bytes(const void *a, const void *b, size_t bytes) {
    return memcmp(a, b, bytes) == 0;
}

static int weld_vertex(Weld *weld, Pack_Model *model, const R_Vertex *vertex, const float normal[3], uint16_t *out) {
    uint64_t hash = Com_Fnv64Bytes(Com_Fnv64Bytes(COM_FNV64_OFFSET, vertex, sizeof *vertex), normal, 3 * sizeof *normal);
    for (size_t slot = hash % weld->slots;; slot = (slot + 1) % weld->slots) {
        const uint32_t held = weld->table[slot];
        if (held == 0) {
            if (model->vertex_count > UINT16_MAX) {
                return MOTECH_ERR_FULL;
            }
            model->vertices[model->vertex_count] = *vertex;
            memcpy(model->normals[model->vertex_count], normal, 3 * sizeof *normal);
            weld->table[slot] = model->vertex_count + 1;
            *out = (uint16_t)model->vertex_count++;
            return MOTECH_OK;
        }
        if (same_bytes(&model->vertices[held - 1], vertex, sizeof *vertex) &&
            same_bytes(model->normals[held - 1], normal, 3 * sizeof *normal)) {
            *out = (uint16_t)(held - 1);
            return MOTECH_OK;
        }
    }
}

/* Appends the triangles of one surface as one part of the model. */
static int add_surface(Weld *weld, Pack_Model *model, const GibSplit *split, const GibPart *gib, uint32_t surface,
                       float units) {
    const uint32_t first = model->index_count;
    for (uint32_t t = gib->first_triangle; t < gib->first_triangle + gib->triangle_count; ++t) {
        for (uint32_t k = 0; split->surfaces[t] == surface && k < 3; ++k) {
            const MoTechSceneVertex *from = &split->vertices[t * 3 + k];
            R_Vertex vertex = {{from->position.x * units, from->position.y * units, from->position.z * units},
                               {from->color[0], from->color[1], from->color[2], from->color[3]},
                               {from->u, from->v}};
            const float normal[3] = {from->normal.x, from->normal.y, from->normal.z};
            const int status = weld_vertex(weld, model, &vertex, normal, &model->indices[model->index_count]);
            if (status != MOTECH_OK) {
                return status;
            }
            ++model->index_count;
        }
    }
    return model->index_count == first ? 0 : 1;
}

static uint8_t color_byte(float share) {
    return (uint8_t)(fminf(fmaxf(share, 0.0f), 1.0f) * 255.0f + 0.5f);
}

/* The material of the caps: the picture of the skin from the colour of the flesh to white. */
static int cap_material(R_MaterialDef *out, const GibSource *source) {
    const float *color = source->color;
    *out = (R_MaterialDef){.images = calloc(1, sizeof *out->images),
                           .image_count = 1,
                           .frame_ticks = 1,
                           .wrap_u = PACK_WRAP_CLAMP,
                           .wrap_v = PACK_WRAP_CLAMP,
                           .filter = PACK_FILTER_LINEAR,
                           .cull_mode = PACK_CULL_NONE,
                           .prim = {255, 255, 255, 255},
                           .env = {color_byte(color[0]), color_byte(color[1]), color_byte(color[2]), 255}};
    if (out->images == nullptr) {
        out->image_count = 0;
        return MOTECH_ERR_NOMEM;
    }
    memcpy(out->images[0], source->sheet->skin.texture, sizeof out->images[0]);
    return MOTECH_OK;
}

static int copy_materials(Pack_Model *model, const GibSource *from) {
    const Pack_Model *source = from->model;
    model->materials = calloc((size_t)source->material_count + 1, sizeof *model->materials);
    if (model->materials == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    for (uint32_t i = 0; i < source->material_count; ++i) {
        model->materials[i] = source->materials[i];
        model->materials[i].images = nullptr;
        model->material_count = i + 1;
        const size_t bytes = (size_t)source->materials[i].image_count * sizeof *source->materials[i].images;
        if (bytes == 0) {
            continue;
        }
        model->materials[i].images = malloc(bytes);
        if (model->materials[i].images == nullptr) {
            return MOTECH_ERR_NOMEM;
        }
        memcpy(model->materials[i].images, source->materials[i].images, bytes);
    }
    return cap_material(&model->materials[model->material_count++], from);
}

/* The parts of the model, one for each surface of the source and one for the caps. */
static int fill_model(Weld *weld, Pack_Model *model, const GibSource *source, const GibSplit *split,
                      const GibPart *gib) {
    const Pack_Model *from = source->model;
    for (uint32_t s = 0; s <= from->part_count; ++s) {
        uint32_t surface = s;
        Pack_ModelPart part = {.material = from->material_count, .flags = PACK_PART_DUOTONE};
        if (s == from->part_count) {
            surface = GIB_CAP;
        } else {
            part = from->parts[s];
            part.flags &= ~(uint32_t)PACK_PART_CPU_LIT; /* a body is lit by the light record of its draw */
            part.bone = 0;
        }
        part.first_index = model->index_count;
        const int added = add_surface(weld, model, split, gib, surface, source->units);
        if (added < 0) {
            return added;
        }
        if (added != 0) {
            part.index_count = model->index_count - part.first_index;
            model->parts[model->part_count++] = part;
        }
    }
    return MOTECH_OK;
}

static int build_model(Pack_Model *model, const GibSource *source, const GibSplit *split, const GibPart *gib) {
    const size_t corners = (size_t)gib->triangle_count * 3;
    Weld weld = {calloc(corners * 2, sizeof *weld.table), corners * 2};
    model->vertices = calloc(corners, sizeof *model->vertices);
    model->normals = calloc(corners, sizeof *model->normals);
    model->indices = calloc(corners, sizeof *model->indices);
    model->parts = calloc((size_t)source->model->part_count + 1, sizeof *model->parts);
    model->bone_count = 1;
    int status = copy_materials(model, source);
    const bool of_vertices = weld.table != nullptr && model->vertices != nullptr && model->normals != nullptr;
    const bool of_parts = model->indices != nullptr && model->parts != nullptr;
    if (!of_vertices || !of_parts) {
        status = MOTECH_ERR_NOMEM;
    }
    if (status == MOTECH_OK) {
        status = fill_model(&weld, model, source, split, gib);
    }
    free(weld.table);
    return status;
}

/* The models of a cut that failed. Nothing has taken them yet. */
static void cut_free(GibCut *cut) {
    for (size_t i = 0; i < GIB_PARTS; ++i) {
        Pack_Model *model = &cut->models[i];
        for (uint32_t m = 0; m < model->material_count; ++m) {
            free(model->materials[m].images);
        }
        free(model->materials);
        free(model->vertices);
        free(model->normals);
        free(model->indices);
        free(model->parts);
    }
    *cut = (GibCut){0};
}

static int build_cut(const GibSource *source, const GibSplit *split, GibCut *out) {
    for (uint32_t i = 0; i < GIB_PARTS; ++i) {
        const GibPart *gib = &split->parts[i];
        out->boxes[i] = gib->box;
        out->wounds[i] = gib->wound;
        if (!gib->box.drawn) {
            continue;
        }
        const int status = build_model(&out->models[i], source, split, gib);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

static bool source_valid(const GibSource *source) {
    if (source == nullptr || source->model == nullptr || source->drawn == nullptr) {
        return false;
    }
    const bool skeleton = source->posed != nullptr && source->standing != nullptr && source->sheet != nullptr;
    const bool skin = source->model->vertex_count != 0 && source->model->index_count >= 3;
    const bool sized = source->bone_count != 0 && source->bone_count <= MOTECH_SKELETON_MAX_JOINTS && source->units > 0.0f;
    return skeleton && skin && sized;
}

static int split_posed(Posed *posed, const GibSource *source, GibSplit *split) {
    int status = pose_vertices(posed, source);
    if (status == MOTECH_OK) {
        status = label_vertices(posed, source);
    }
    if (status != MOTECH_OK) {
        return status;
    }
    pose_triangles(posed, source);
    const GibMesh mesh = {.vertices = posed->vertices,
                          .standing = posed->stands,
                          .parts = posed->parts,
                          .surfaces = posed->surfaces,
                          .triangle_count = posed->corner_count / 3,
                          .regions = source->sheet->regions};
    return Gib_Split(&mesh, split);
}

int Gib_Cut(const GibSource *source, GibCut *out) {
    if (out == nullptr || !source_valid(source)) {
        return MOTECH_ERR_INVALID;
    }
    *out = (GibCut){0};
    Posed posed = {0};
    GibSplit split = {0};
    int status = MOTECH_ERR_NOMEM;
    if (posed_alloc(&posed, source->model)) {
        status = split_posed(&posed, source, &split);
    }
    if (status == MOTECH_OK) {
        status = build_cut(source, &split, out);
    }
    if (status != MOTECH_OK) {
        cut_free(out);
    }
    Gib_SplitFree(&split);
    posed_free(&posed);
    return status;
}
