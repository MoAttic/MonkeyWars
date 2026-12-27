/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file gib_split.c
 * @brief Cuts a posed fighter into six capped parts. A triangle with two parts is cut where the seam plane crosses its edges,
 * so a smooth skin parts cleanly. A model of rigid pieces has no such triangle, and its joints get a round cap instead.
 */
#include "fighter/gib_split.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_hash.h"

/* A cut keeps this share of an edge on each side, so no piece has two corners at one place. */
static constexpr float EDGE_MARGIN = 0x1p-6f;
enum { DISC_SIDES = 8 };
/* Shares of the height of a figure. */
static constexpr float HEAD_FROM = 0.83f;
static constexpr float LEGS_BELOW = 0.50f;
static constexpr float ARM_BEYOND = 0.10f;
static constexpr float NECK_ROUND = 0.050f;
static constexpr float SHOULDER_ROUND = 0.045f;
static constexpr float HIP_ROUND = 0.055f;
/* How far to a side of the hips a leg starts at least. The shin under a thigh starts closer. */
static constexpr float HIP_ASIDE = 0.01f;
static constexpr float CAP_SINK = 0.015f;
/* The search of the smallest box. */
enum { BOX_WAYS = 64, BOX_STARTS = 4, BOX_TRIES = 2, BOX_STEPS = 6, AXIS_ROUNDS = 24 };
static constexpr float QUARTER_TURN = 1.5707963f; /* radians. A box looks the same after one */
static constexpr float BOX_TURN = 0.4f;          /* radians, the first turn it tries. Each step halves it */
static constexpr float BOX_THIN = 0.01f;         /* metres. A flat part still has a volume to compare */
static constexpr float GOLDEN_TURN = 2.3999632f; /* radians from one way to the next, which spreads them evenly */
static constexpr float WAY_KEPT = 1.0e-4f;       /* of the last way, so points in one place leave it as it is */

/* ---- the groups of the bones ---- */

static uint8_t part_at(const GibRig *rig, float height, float across) {
    if (height < rig->legs_below) {
        return GIB_LEFT_LEG; /* give_sides finds which of the two */
    }
    if (across > rig->arm_beyond) {
        return GIB_RIGHT_ARM;
    }
    if (across < -rig->arm_beyond) {
        return GIB_LEFT_ARM;
    }
    if (height >= rig->head_from) {
        return GIB_HEAD;
    }
    return GIB_TORSO;
}

static bool keeps_children(uint8_t part) {
    return part == GIB_HEAD || part == GIB_LEFT_ARM || part == GIB_RIGHT_ARM;
}

static bool is_leg(uint8_t part) {
    return part == GIB_LEFT_LEG || part == GIB_RIGHT_LEG;
}

/* The bone where a leg leaves the trunk. */
static bool starts_leg(const GibSkeleton *s, const uint8_t *parts, uint32_t bone) {
    const int32_t parent = s->parents[bone];
    const bool hangs_on_leg = parent >= 0 && is_leg(parts[parent]);
    return is_leg(parts[bone]) && !hangs_on_leg;
}

/* How far to the right a bone starts. Its joint and its middle count alike, since both hips can share one joint. */
static float across_of(const GibSkeleton *s, const GibRig *rig, uint32_t bone) {
    return 0.5f * motech_vec3_dot(motech_vec3_add(s->joints[bone], s->middles[bone]), rig->right);
}

/* True for hips: low bones hang from both sides of the joint. */
static bool forks(const GibSkeleton *s, const GibRig *rig, const uint8_t *parts, uint32_t bone, float aside) {
    const float middle = motech_vec3_dot(s->joints[bone], rig->right);
    bool left = false, right = false;
    for (uint32_t i = bone + 1; i < s->count; ++i) {
        if (s->parents[i] == (int32_t)bone && is_leg(parts[i])) {
            const float across = across_of(s, rig, i) - middle;
            left = left || across < -aside;
            right = right || across > aside;
        }
    }
    return left && right;
}

/* Gives the low bones that hold the body together to the torso. */
static void keep_hips(const GibSkeleton *s, const GibRig *rig, uint8_t *parts, float aside) {
    for (uint32_t i = s->count; i-- > 1;) {
        const int32_t parent = s->parents[i];
        if (parent >= 0 && is_leg(parts[parent]) && !is_leg(parts[i])) {
            parts[parent] = GIB_TORSO;
        }
    }
    for (uint32_t i = 0; i < s->count; ++i) {
        if (starts_leg(s, parts, i) && forks(s, rig, parts, i, aside)) {
            parts[i] = GIB_TORSO;
        }
    }
}

/* Splits the low bones into two legs. Each goes to the side where its topmost bone leaves the trunk, seen from the middle of
 * all of these, and one leg alone to its side of the figure. */
static void give_sides(const GibSkeleton *s, const GibRig *rig, uint8_t *parts, float mid) {
    float sum = 0.0f;
    uint32_t starts = 0;
    for (uint32_t i = 0; i < s->count; ++i) {
        if (starts_leg(s, parts, i)) {
            sum += across_of(s, rig, i);
            ++starts;
        }
    }
    const float between = starts > 1 ? sum / (float)starts : mid;
    for (uint32_t i = 0; i < s->count; ++i) {
        const int32_t parent = s->parents[i];
        if (!is_leg(parts[i])) {
            continue;
        }
        if (parent >= 0 && is_leg(parts[parent])) {
            parts[i] = parts[parent];
        } else {
            parts[i] = across_of(s, rig, i) < between ? GIB_LEFT_LEG : GIB_RIGHT_LEG;
        }
    }
}

static void extent(const GibSkeleton *s, MoTechVec3 axis, float *low, float *high) {
    *low = INFINITY;
    *high = -INFINITY;
    for (uint32_t i = 0; i < s->count; ++i) {
        const float joint = motech_vec3_dot(s->joints[i], axis);
        const float middle = motech_vec3_dot(s->middles[i], axis);
        *low = fminf(*low, fminf(joint, middle));
        *high = fmaxf(*high, fmaxf(joint, middle));
    }
}

/* The seam of one part: at the joints where it leaves another part, towards the middle of its bones. */
static GibSeam seam_of(const GibSkeleton *s, const GibRig *rig, const uint8_t *parts, uint8_t name) {
    MoTechVec3 point = {0, 0, 0}, middle = {0, 0, 0};
    uint32_t roots = 0, bones = 0;
    for (uint32_t i = 0; i < s->count; ++i) {
        if (parts[i] != name) {
            continue;
        }
        middle = motech_vec3_add(middle, s->middles[i]);
        ++bones;
        const int32_t parent = s->parents[i];
        if (parent < 0 || parts[parent] != name) {
            point = motech_vec3_add(point, s->joints[i]);
            ++roots;
        }
    }
    GibSeam seam = {.normal = rig->up};
    if (roots == 0) {
        return seam; /* no bone, so nothing to cut */
    }
    seam.point = motech_vec3_scale(point, 1.0f / (float)roots);
    const MoTechVec3 way = motech_vec3_sub(motech_vec3_scale(middle, 1.0f / (float)bones), seam.point);
    if (motech_vec3_length(way) > 0.0f) {
        seam.normal = motech_vec3_normalize(way);
    }
    return seam;
}

int Gib_LabelBones(const GibSkeleton *skeleton, const GibRig *rig, uint8_t *parts, GibSeam seams[GIB_PARTS - 1]) {
    if (skeleton == nullptr || rig == nullptr || skeleton->count == 0) {
        return MOTECH_ERR_INVALID;
    }
    if (parts == nullptr || seams == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    for (uint32_t i = 0; i < skeleton->count; ++i) {
        if (skeleton->parents[i] < -1 || skeleton->parents[i] >= (int32_t)i) {
            return MOTECH_ERR_INVALID;
        }
    }
    float bottom, top, left, right;
    extent(skeleton, rig->up, &bottom, &top);
    extent(skeleton, rig->right, &left, &right);
    const float height = top - bottom;
    if (!(height > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    const float mid = 0.5f * (left + right);
    for (uint32_t i = 0; i < skeleton->count; ++i) {
        const int32_t parent = skeleton->parents[i];
        if (parent >= 0 && keeps_children(parts[parent])) {
            parts[i] = parts[parent];
            continue;
        }
        const float up = (motech_vec3_dot(skeleton->middles[i], rig->up) - bottom) / height;
        const float across = (motech_vec3_dot(skeleton->middles[i], rig->right) - mid) / height;
        parts[i] = part_at(rig, up, across);
    }
    keep_hips(skeleton, rig, parts, HIP_ASIDE * height);
    give_sides(skeleton, rig, parts, mid);
    for (int name = GIB_HEAD; name < GIB_PARTS; ++name) {
        seams[name - 1] = seam_of(skeleton, rig, parts, (uint8_t)name);
    }
    return MOTECH_OK;
}

/* ---- the cut ---- */

/* One side of a cut, in the direction of the surface that ends there. */
typedef struct Segment {
    MoTechVec3 a, b;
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
} Sink;

typedef struct Triangle {
    MoTechSceneVertex corner[3];
    uint8_t part[3];
} Triangle;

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

static MoTechSceneVertex lerp_vertex(const MoTechSceneVertex *a, const MoTechSceneVertex *b, float s) {
    MoTechSceneVertex out = {
        .position = motech_vec3_add(a->position, motech_vec3_scale(motech_vec3_sub(b->position, a->position), s)),
        .normal = motech_vec3_normalize(
            motech_vec3_add(a->normal, motech_vec3_scale(motech_vec3_sub(b->normal, a->normal), s))),
        .u = mix(a->u, b->u, s),
        .v = mix(a->v, b->v, s)};
    for (size_t i = 0; i < 4; i++) {
        out.color[i] = mix(a->color[i], b->color[i], s);
    }
    return out;
}

/* The share of the way from a to b where the seam of the two parts lies. */
static float seam_share(const GibMesh *mesh, const MoTechSceneVertex *a, uint8_t pa, const MoTechSceneVertex *b,
                        uint8_t pb) {
    if (pa != GIB_TORSO && pb != GIB_TORSO) {
        return 0.5f;
    }
    uint8_t outer = pa;
    if (pa == GIB_TORSO) {
        outer = pb;
    }
    const GibSeam *seam = &mesh->seams[outer - 1];
    const float da = motech_vec3_dot(motech_vec3_sub(a->position, seam->point), seam->normal);
    const float db = motech_vec3_dot(motech_vec3_sub(b->position, seam->point), seam->normal);
    if (da * db >= 0.0f) {
        return 0.5f;
    }
    return fminf(fmaxf(da / (da - db), EDGE_MARGIN), 1.0f - EDGE_MARGIN);
}

/* Both triangles of an edge walk it from the same end, so they cut it at the same bits. */
static MoTechSceneVertex edge_cut(const GibMesh *mesh, const Triangle *t, size_t i, size_t j) {
    if (comes_first(t->corner[j].position, t->corner[i].position)) {
        const size_t swap = i;
        i = j;
        j = swap;
    }
    const float s = seam_share(mesh, &t->corner[i], t->part[i], &t->corner[j], t->part[j]);
    return lerp_vertex(&t->corner[i], &t->corner[j], s);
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
static void piece(Sink *sink, uint32_t part, const MoTechSceneVertex *corners, size_t count) {
    for (size_t i = 2; part == sink->part && i < count; i++) {
        triangle_out(sink, &corners[0], &corners[i - 1], &corners[i]);
    }
}

static void side(Sink *sink, uint32_t part, MoTechVec3 a, MoTechVec3 b) {
    if (part != sink->part) {
        return;
    }
    if (sink->segments != nullptr) {
        sink->segments[sink->segment_count] = (Segment){a, b};
    }
    ++sink->segment_count;
}

/* Cuts a triangle whose corner `lone` has another part than the two others. */
static void cut_two(const GibMesh *mesh, const Triangle *t, size_t lone, Sink *sink) {
    const size_t j = (lone + 1) % 3;
    const size_t k = (lone + 2) % 3;
    const MoTechSceneVertex p = edge_cut(mesh, t, lone, j);
    const MoTechSceneVertex q = edge_cut(mesh, t, lone, k);
    const MoTechSceneVertex tip[3] = {t->corner[lone], p, q};
    const MoTechSceneVertex rest[4] = {p, t->corner[j], t->corner[k], q};
    piece(sink, t->part[lone], tip, 3);
    side(sink, t->part[lone], p.position, q.position);
    piece(sink, t->part[j], rest, 4);
    side(sink, t->part[j], q.position, p.position);
}

/* Cuts a triangle of three parts around its middle. */
static void cut_three(const GibMesh *mesh, const Triangle *t, Sink *sink) {
    const MoTechSceneVertex half = lerp_vertex(&t->corner[0], &t->corner[1], 0.5f);
    const MoTechSceneVertex middle = lerp_vertex(&half, &t->corner[2], 1.0f / 3.0f);
    MoTechSceneVertex edge[3];
    for (size_t i = 0; i < 3; i++) {
        edge[i] = edge_cut(mesh, t, i, (i + 1) % 3);
    }
    for (size_t i = 0; i < 3; i++) {
        const MoTechSceneVertex *before = &edge[(i + 2) % 3];
        const MoTechSceneVertex quad[4] = {t->corner[i], edge[i], middle, *before};
        piece(sink, t->part[i], quad, 4);
        side(sink, t->part[i], edge[i].position, middle.position);
        side(sink, t->part[i], middle.position, before->position);
    }
}

static void split_triangle(const GibMesh *mesh, const Triangle *t, Sink *sink) {
    const bool ab = t->part[0] == t->part[1];
    const bool bc = t->part[1] == t->part[2];
    const bool ca = t->part[2] == t->part[0];
    if (ab && bc) {
        piece(sink, t->part[0], t->corner, 3);
    } else if (ab) {
        cut_two(mesh, t, 2, sink);
    } else if (bc) {
        cut_two(mesh, t, 0, sink);
    } else if (ca) {
        cut_two(mesh, t, 1, sink);
    } else {
        cut_three(mesh, t, sink);
    }
}

static void walk(const GibMesh *mesh, Sink *sink) {
    for (size_t i = 0; i < mesh->triangle_count; i++) {
        Triangle t;
        for (size_t k = 0; k < 3; k++) {
            t.corner[k] = mesh->vertices[i * 3 + k];
            t.part[k] = mesh->parts[i * 3 + k];
        }
        sink->surface = mesh->surfaces[i];
        split_triangle(mesh, &t, sink);
    }
}

/* ---- the caps ---- */

/* Gathers the loop of cut sides that starts at `segments[0]` and returns its length. */
static size_t gather(Segment *segments, size_t count) {
    size_t length = 1;
    MoTechVec3 end = segments[0].b;
    for (size_t at = 1; at < count && !same_place(end, segments[0].a); at++) {
        if (same_place(segments[at].a, end)) {
            const Segment next = segments[at];
            segments[at] = segments[length];
            segments[length] = next;
            end = next.b;
            at = length;
            length++;
        }
    }
    return length;
}

static void cap_triangle(const GibMesh *mesh, Sink *sink, const MoTechVec3 at[3]) {
    const MoTechVec3 normal = motech_vec3_normalize(
        motech_vec3_cross(motech_vec3_sub(at[1], at[0]), motech_vec3_sub(at[2], at[0])));
    MoTechSceneVertex corner[3];
    for (size_t k = 0; k < 3; k++) {
        corner[k] = (MoTechSceneVertex){.position = at[k], .normal = normal, .u = 0.5f, .v = 0.5f};
        memcpy(corner[k].color, mesh->cap_color, sizeof corner[k].color);
    }
    sink->surface = GIB_CAP;
    triangle_out(sink, &corner[0], &corner[1], &corner[2]);
}

/* Closes one loop with a fan to a sunken point. */
static void cap_loop(const GibMesh *mesh, const Segment *loop, size_t length, Sink *sink) {
    MoTechVec3 middle = {0, 0, 0};
    for (size_t i = 0; i < length; i++) {
        middle = motech_vec3_add(middle, loop[i].a);
    }
    middle = motech_vec3_scale(middle, 1.0f / (float)length);
    MoTechVec3 outward = {0, 0, 0};
    for (size_t i = 0; i < length; i++) {
        outward = motech_vec3_add(outward, motech_vec3_cross(motech_vec3_sub(loop[i].a, loop[i].b),
                                                             motech_vec3_sub(middle, loop[i].b)));
    }
    const MoTechVec3 apex =
        motech_vec3_sub(middle, motech_vec3_scale(motech_vec3_normalize(outward), mesh->cap_recess));
    for (size_t i = 0; i < length; i++) {
        const MoTechVec3 at[3] = {loop[i].b, loop[i].a, apex};
        cap_triangle(mesh, sink, at);
    }
}

/* A round cap at a joint, facing out of the part that keeps it. */
static void cap_disc(const GibMesh *mesh, const GibSeam *seam, MoTechVec3 out, Sink *sink) {
    MoTechVec3 aside = {1.0f, 0.0f, 0.0f};
    if (fabsf(out.x) > 0.9f) {
        aside = (MoTechVec3){0.0f, 1.0f, 0.0f};
    }
    const MoTechVec3 first = motech_vec3_normalize(motech_vec3_cross(out, aside));
    const MoTechVec3 second = motech_vec3_cross(out, first);
    const MoTechVec3 apex = motech_vec3_sub(seam->point, motech_vec3_scale(out, mesh->cap_recess));
    MoTechVec3 rim[DISC_SIDES];
    for (size_t i = 0; i < DISC_SIDES; i++) {
        const float angle = 6.2831853f * (float)i / (float)DISC_SIDES;
        const MoTechVec3 way =
            motech_vec3_add(motech_vec3_scale(first, cosf(angle)), motech_vec3_scale(second, sinf(angle)));
        rim[i] = motech_vec3_add(seam->point, motech_vec3_scale(way, seam->radius));
    }
    for (size_t i = 0; i < DISC_SIDES; i++) {
        const MoTechVec3 at[3] = {apex, rim[i], rim[(i + 1) % DISC_SIDES]};
        cap_triangle(mesh, sink, at);
    }
}

/* The joints that no triangle crosses: the part has no cut side of its own. */
static void cap_joints(const GibMesh *mesh, const size_t sides[GIB_PARTS], const size_t drawn[GIB_PARTS], Sink *sink) {
    for (uint32_t name = GIB_HEAD; name < GIB_PARTS; name++) {
        if (sides[name] != 0 || drawn[name] == 0 || drawn[GIB_TORSO] == 0) {
            continue;
        }
        const GibSeam *seam = &mesh->seams[name - 1];
        if (sink->part == name) {
            cap_disc(mesh, seam, motech_vec3_scale(seam->normal, -1.0f), sink);
        } else if (sink->part == GIB_TORSO) {
            cap_disc(mesh, seam, seam->normal, sink);
        }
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

static void write_part(const GibMesh *mesh, const size_t sides[GIB_PARTS], const size_t drawn[GIB_PARTS], Sink *sink) {
    walk(mesh, sink);
    for (size_t first = 0; first < sink->segment_count;) {
        const size_t length = gather(&sink->segments[first], sink->segment_count - first);
        cap_loop(mesh, &sink->segments[first], length, sink);
        first += length;
    }
    cap_joints(mesh, sides, drawn, sink);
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
    if (mesh->vertices == nullptr || mesh->parts == nullptr || mesh->surfaces == nullptr) {
        return false;
    }
    if (mesh->triangle_count == 0) {
        return false;
    }
    for (size_t i = 0; i < (size_t)mesh->triangle_count * 3; i++) {
        if (mesh->parts[i] >= GIB_PARTS || !isfinite(motech_vec3_largest(mesh->vertices[i].position))) {
            return false;
        }
    }
    return true;
}

int Gib_Split(const GibMesh *mesh, GibSplit *out) {
    if (mesh == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    *out = (GibSplit){0};
    if (!mesh_valid(mesh)) {
        return MOTECH_ERR_INVALID;
    }
    size_t sides[GIB_PARTS], drawn[GIB_PARTS], total = 0, most = 0;
    for (uint32_t name = 0; name < GIB_PARTS; name++) {
        Sink count = {.part = name};
        walk(mesh, &count);
        sides[name] = count.segment_count;
        drawn[name] = count.triangles;
        total += count.triangles + count.segment_count;
        most = count.segment_count > most ? count.segment_count : most;
    }
    total += (size_t)(GIB_PARTS - 1) * 2 * DISC_SIDES;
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
        write_part(mesh, sides, drawn, &sink);
        out->parts[name] = (GibPart){(uint32_t)written, (uint32_t)sink.triangles,
                                     box_part(sink.vertices, sink.triangles * 3)};
        written += sink.triangles;
    }
    free(segments);
    return MOTECH_OK;
}

/* ---- from a model to the models of its parts ---- */

static MoTechVec3 moved(const float m[16], const float p[3], float w) {
    return motech_vec3(m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12] * w,
                       m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13] * w,
                       m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14] * w);
}

static bool mirrors(const float m[16]) {
    const MoTechVec3 x = {m[0], m[1], m[2]}, y = {m[4], m[5], m[6]}, z = {m[8], m[9], m[10]};
    return motech_vec3_dot(motech_vec3_cross(x, y), z) < 0.0f;
}

static constexpr uint16_t NO_BONE = UINT16_MAX; /* of a vertex that nothing drawn uses */

/* The arrays of a cut that live only while it is made. */
typedef struct Posed {
    uint16_t *bones; /* of each model vertex */
    MoTechVec3 *places; /* of each model vertex, in metres */
    MoTechVec3 *middles; /* of each bone */
    uint32_t *counts;
    uint8_t *bone_parts;
    MoTechSceneVertex *vertices;
    uint8_t *parts;
    uint32_t *surfaces;
    GibMesh mesh;
} Posed;

static void posed_free(Posed *posed) {
    free(posed->bones);
    free(posed->places);
    free(posed->middles);
    free(posed->counts);
    free(posed->bone_parts);
    free(posed->vertices);
    free(posed->parts);
    free(posed->surfaces);
}

static bool posed_alloc(Posed *posed, const GibSource *source) {
    const Pack_Model *model = source->model;
    posed->bones = calloc(model->vertex_count, sizeof *posed->bones);
    posed->places = calloc(model->vertex_count, sizeof *posed->places);
    posed->middles = calloc(source->bone_count, sizeof *posed->middles);
    posed->counts = calloc(source->bone_count, sizeof *posed->counts);
    posed->bone_parts = calloc(source->bone_count, sizeof *posed->bone_parts);
    posed->vertices = calloc(model->index_count, sizeof *posed->vertices);
    posed->parts = calloc(model->index_count, sizeof *posed->parts);
    posed->surfaces = calloc(model->index_count / 3, sizeof *posed->surfaces);
    const bool of_vertices = posed->bones != nullptr && posed->places != nullptr;
    const bool of_bones = posed->middles != nullptr && posed->counts != nullptr && posed->bone_parts != nullptr;
    const bool of_corners = posed->vertices != nullptr && posed->parts != nullptr && posed->surfaces != nullptr;
    return of_vertices && of_bones && of_corners;
}

/* The bone of each vertex and where the pose puts it. */
static int pose_vertices(Posed *posed, const GibSource *source) {
    const Pack_Model *model = source->model;
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        posed->bones[v] = NO_BONE;
    }
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; source->drawn[p] && i < part->index_count; ++i) {
            const uint16_t v = model->indices[part->first_index + i];
            uint32_t bone = part->bone;
            if (model->vertex_bones != nullptr) {
                bone = model->vertex_bones[v];
            }
            if (bone >= source->bone_count || bone >= NO_BONE) {
                return MOTECH_ERR_FORMAT;
            }
            posed->bones[v] = (uint16_t)bone;
        }
    }
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        const uint16_t bone = posed->bones[v];
        if (bone == NO_BONE) {
            continue;
        }
        const MoTechVec3 at = moved(source->posed[bone], model->vertices[v].position, 1.0f);
        posed->places[v] = motech_vec3_scale(at, 1.0f / source->units);
        posed->middles[bone] = motech_vec3_add(posed->middles[bone], posed->places[v]);
        ++posed->counts[bone];
    }
    for (uint32_t i = 0; i < source->bone_count; ++i) {
        posed->middles[i] = posed->counts[i] != 0
                                ? motech_vec3_scale(posed->middles[i], 1.0f / (float)posed->counts[i])
                                : source->joints[i];
    }
    return MOTECH_OK;
}

static MoTechSceneVertex posed_vertex(const Posed *posed, const GibSource *source, uint16_t v) {
    const Pack_Model *model = source->model;
    const R_Vertex *from = &model->vertices[v];
    MoTechSceneVertex out = {.position = posed->places[v], .u = from->uv[0], .v = from->uv[1]};
    if (model->normals != nullptr) {
        out.normal = motech_vec3_normalize(moved(source->posed[posed->bones[v]], model->normals[v], 0.0f));
    }
    memcpy(out.color, from->color, sizeof out.color);
    return out;
}

/* Lays out every triangle of the model that is drawn, turned round where the pose mirrors it. */
static void pose_triangles(Posed *posed, const GibSource *source) {
    const Pack_Model *model = source->model;
    uint32_t count = 0;
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; source->drawn[p] && i + 2 < part->index_count; i += 3, ++count) {
            const uint16_t *corner = &model->indices[part->first_index + i];
            const bool turned = mirrors(source->posed[posed->bones[corner[0]]]);
            for (uint32_t k = 0; k < 3; ++k) {
                uint32_t from = k;
                if (turned && k != 0) {
                    from = 3 - k;
                }
                posed->vertices[count * 3 + k] = posed_vertex(posed, source, corner[from]);
                posed->parts[count * 3 + k] = posed->bone_parts[posed->bones[corner[from]]];
            }
            posed->surfaces[count] = p;
        }
    }
    posed->mesh.vertices = posed->vertices;
    posed->mesh.parts = posed->parts;
    posed->mesh.surfaces = posed->surfaces;
    posed->mesh.triangle_count = count;
}

/* Labels the bones and sets the seams to the size of the figure. */
static int label(Posed *posed, const GibSource *source) {
    const GibSkeleton skeleton = {source->parents, posed->middles, source->joints, source->bone_count};
    const GibRig rig = {{0.0f, 1.0f, 0.0f}, source->right, HEAD_FROM, LEGS_BELOW, ARM_BEYOND};
    const int status = Gib_LabelBones(&skeleton, &rig, posed->bone_parts, posed->mesh.seams);
    if (status != MOTECH_OK) {
        return status;
    }
    float bottom, top;
    extent(&skeleton, rig.up, &bottom, &top);
    const float height = top - bottom;
    posed->mesh.seams[GIB_HEAD - 1].radius = NECK_ROUND * height;
    posed->mesh.seams[GIB_LEFT_ARM - 1].radius = SHOULDER_ROUND * height;
    posed->mesh.seams[GIB_RIGHT_ARM - 1].radius = SHOULDER_ROUND * height;
    posed->mesh.seams[GIB_LEFT_LEG - 1].radius = HIP_ROUND * height;
    posed->mesh.seams[GIB_RIGHT_LEG - 1].radius = HIP_ROUND * height;
    posed->mesh.cap_recess = CAP_SINK * height;
    memcpy(posed->mesh.cap_color, source->cap_color, sizeof posed->mesh.cap_color);
    return MOTECH_OK;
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

static int weld_vertex(Weld *weld,Pack_Model *model, const R_Vertex *vertex, const float normal[3], uint16_t *out) {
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

static int copy_materials(Pack_Model *model, const Pack_Model *source) {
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
    model->materials[model->material_count++] = (R_MaterialDef){.wrap_u = PACK_WRAP_CLAMP,
                                                                .wrap_v = PACK_WRAP_CLAMP,
                                                                .filter = PACK_FILTER_LINEAR,
                                                                .cull_mode = PACK_CULL_NONE,
                                                                .prim = {255, 255, 255, 255},
                                                                .env = {0, 0, 0, 255}};
    return MOTECH_OK;
}

/* The parts of the model, one for each surface of the source and one for the caps. */
static int fill_model(Weld *weld, Pack_Model *model, const GibSource *source, const GibSplit *split,
                      const GibPart *gib) {
    const Pack_Model *from = source->model;
    for (uint32_t s = 0; s <= from->part_count; ++s) {
        uint32_t surface = s;
        Pack_ModelPart part = {.material = from->material_count};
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
    int status = copy_materials(model, source->model);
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

static int build_cut(const GibSource *source, const Posed *posed, const GibSplit *split, GibCut *out) {
    for (uint32_t i = 0; i < GIB_PARTS; ++i) {
        const GibPart *gib = &split->parts[i];
        out->boxes[i] = gib->box;
        if (!gib->box.drawn) {
            continue;
        }
        if (i != GIB_TORSO) {
            out->wounds[i] = motech_quat_rotate(motech_quat_inverse(gib->box.rotation),
                                                motech_vec3_sub(posed->mesh.seams[i - 1].point, gib->box.center));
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
    const bool skeleton = source->posed != nullptr && source->parents != nullptr && source->joints != nullptr;
    const bool skin = source->model->vertex_count != 0 && source->model->index_count >= 3;
    const bool sized = source->bone_count != 0 && source->units > 0.0f;
    return skeleton && skin && sized;
}

int Gib_Cut(const GibSource *source, GibCut *out) {
    if (out == nullptr || !source_valid(source)) {
        return MOTECH_ERR_INVALID;
    }
    *out = (GibCut){0};
    Posed posed = {0};
    GibSplit split = {0};
    int status = posed_alloc(&posed, source) ? pose_vertices(&posed, source) : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK) {
        status = label(&posed, source);
    }
    if (status == MOTECH_OK) {
        pose_triangles(&posed, source);
        status = Gib_Split(&posed.mesh, &split);
    }
    if (status == MOTECH_OK) {
        status = build_cut(source, &posed, &split, out);
    }
    if (status != MOTECH_OK) {
        cut_free(out);
    }
    Gib_SplitFree(&split);
    posed_free(&posed);
    return status;
}
