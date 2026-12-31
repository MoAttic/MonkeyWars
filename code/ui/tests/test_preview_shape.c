/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_preview_shape.c
 * @brief The bust of any fighter is framed by its head: a common build, a short bust, a head wider than the bay, a head under a
 * raised weapon, a small head over long legs, a body with no head of its own and a whole body with legs, in the narrow bay
 * of the cartridge, in the wide one and between them.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../preview_bay.h"
#include "motech/status.h"

/** The line and the panel of the first seat, in heights of the picture, and the shape of its bay. */
static constexpr float AXIS = 0.164f, PANEL = 0.16f, NARROW = 0.444f;
/** The free room over a head, and the share of a bust that stays under the floor of the bay. */
static constexpr float SKY = 0.09f, RIM = 0.04f;
/** The bones of the busts, and the most boxes of one. */
enum { TORSO, HEAD, JAW, WEAPON, LEGS, HORNS, BONES };
enum { BOXES_MAX = 8 };

/** A bust made of upright boxes, each on a bone. */
typedef struct Boxes {
    PreviewPoint points[4 * BOXES_MAX];
    uint16_t indices[6 * BOXES_MAX];
    uint32_t count, index_count;
} Boxes;

/**
 * Adds a box to a bust.
 * @param bust the bust
 * @param bone the bone
 * @param middle its middle across, from the axis
 * @param width its width
 * @param top its top
 * @param bottom its bottom
 */
static void add(Boxes *bust, uint32_t bone, float middle, float width, float top, float bottom)
{
    static const uint16_t corners[6] = {0, 1, 2, 1, 3, 2};
    const float x = AXIS + middle;
    for (uint32_t i = 0; i < 6; ++i)
        bust->indices[bust->index_count++] = (uint16_t)(bust->count + corners[i]);
    for (uint32_t i = 0; i < 4; ++i)
        bust->points[bust->count++] =
            (PreviewPoint){.x = x + (i % 2 ? 0.5f : -0.5f) * width, .y = i / 2 ? bottom : top, .bone = bone};
}

/** Gives a bust as the measure takes it. */
static PreviewMesh mesh_of(const Boxes *bust)
{
    return (PreviewMesh){.points = bust->points, .indices = bust->indices, .count = bust->count, .index_count = bust->index_count};
}

/** Opens a bay of a shape, for the first seat. */
static int open(float aspect, PreviewBay *bay)
{
    static const MwuiRect panel = {18, 15, 52, 94};
    return PreviewBay_Open((MoTechViewportSize){4096, 4096}, (MwuiRect){0.0f, 0.0f, 1000.0f * aspect, 1000.0f}, panel, bay);
}

/** Frames a bust in a bay of a shape. */
static int place(const PreviewShape *shape, float aspect, PreviewFrame *frame)
{
    PreviewBay bay;
    int status = open(aspect, &bay);
    if (status == MOTECH_OK)
        status = PreviewBay_Show(&bay, &(PreviewSubject){.bust = shape});
    if (status == MOTECH_OK)
        *frame = bay.frame;
    return status;
}

/** Tells how much closer a fighter stands in a bay of a shape. */
static float closer(float aspect)
{
    PreviewBay bay;
    Test_Check(open(aspect, &bay) == MOTECH_OK, "a bay opens");
    return PreviewBay_Closer(&bay);
}

/**
 * Measures a bust and places it.
 * @param bust the bust
 * @param aspect the shape of the bay
 * @param shape receives the shape
 * @return the frame
 */
static PreviewFrame frame_of(const Boxes *bust, float aspect, PreviewShape *shape)
{
    PreviewFrame frame = {0};
    const PreviewMesh mesh = mesh_of(bust);
    Test_Check(PreviewShape_Measure(&mesh, AXIS, PANEL, shape) == MOTECH_OK &&
                   place(shape, aspect, &frame) == MOTECH_OK,
               "the bust is measured and placed");
    return frame;
}

/** Tells whether two lengths are the same to a thousandth of the picture. */
static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

/** Checks what holds for every bust: the end of it never shows, and the free room over the head is there. */
static void check_always(const PreviewShape *shape, PreviewFrame frame, float aspect, const char *what)
{
    Test_Check(frame.y + 0.5f * frame.height <= shape->floor - RIM * (shape->floor - shape->top) + 1e-4f, what);
    Test_Check(shape->top - (frame.y - 0.5f * frame.height) >= SKY * frame.height - 1e-4f, what);
    Test_Check(fabsf(frame.x - shape->middle) <= 0.5f * fmaxf(frame.height * aspect - shape->width, 0.0f) + 1e-4f, what);
}

/** A common build: the bay is 2.4 heads tall, and the jaw is a part of the head. */
static void check_common(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.01f, 0.06f, 0.18f, 0.30f);
    add(&bust, JAW, 0.03f, 0.04f, 0.26f, 0.29f);
    const PreviewFrame frame = frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.18f) && near(shape.chin, 0.30f) && near(shape.floor, 0.70f), "the head is found on the torso");
    Test_Check(near(shape.width, 0.07f) && near(shape.middle, AXIS + 0.015f), "the jaw widens the head");
    Test_Check(near(frame.height, 2.4f * 0.12f), "a bay is 2.4 heads tall");
    Test_Check(near(shape.top - (frame.y - 0.5f * frame.height), SKY * frame.height), "with the room over the head and no more");
    check_always(&shape, frame, NARROW, "a common build keeps the rules");
}

/** A bust that ends soon stands on the floor of the bay, whatever the width of the bay. */
static void check_short(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.12f, 0.30f, 0.36f);
    add(&bust, HEAD, 0.0f, 0.10f, 0.18f, 0.30f);
    const PreviewFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 2.0f * NARROW, &shape);
    Test_Check(near(narrow.y + 0.5f * narrow.height, 0.36f - RIM * 0.18f), "a short bust stands on the floor, its ragged end under it");
    Test_Check(wide.height < narrow.height && near(wide.height, 1.25f * 0.12f), "a wider bay moves in on its sides, as far as its head allows");
    check_always(&shape, narrow, NARROW, "a short bust keeps the rules");
    check_always(&shape, wide, 2.0f * NARROW, "and in a wider bay");
}

/** A head wider than the bay loses a little at each side, only where the bay would else stand empty. */
static void check_wide_head(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.10f, 0.30f, 0.34f);
    add(&bust, HEAD, 0.0f, 0.40f, 0.18f, 0.30f);
    const PreviewFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 8.0f * NARROW, &shape);
    Test_Check(near(narrow.height * NARROW, 0.7f * shape.width), "at most 15 percent goes at each side");
    Test_Check(wide.height * 8.0f * NARROW >= shape.width, "a bay with the room for it shows the whole head");
    Test_Check(near(narrow.y, shape.top + 0.5f * 0.96f * (shape.floor - shape.top)), "and one that leaves most of the bay empty stands in its middle");

    Boxes tall = {0};
    add(&tall, TORSO, 0.0f, 0.10f, 0.30f, 0.60f);
    add(&tall, HEAD, 0.0f, 0.18f, 0.18f, 0.30f);
    const PreviewFrame whole = frame_of(&tall, NARROW, &shape);
    Test_Check(whole.height * NARROW >= shape.width, "a head that leaves less than a third of the bay empty loses nothing");
}

/** The bay of the pause and of the narrow select pages, 34 by 79 cells of the menu. */
static constexpr float CELLS = 34.0f / 79.0f;

/** Fighters of the cartridge as the narrow bay showed them in the captures of all 17, in heights of that bay. */
static void check_fighters(void)
{
    static const struct {
        const char *name;
        PreviewShape shape;
        bool fills; /* the bust reaches from the top of the bay to its floor */
    } fighters[] = {
        {"Mantid Drone", {.top = 0.03f, .chin = 0.44f, .floor = 1.30f, .middle = 0.22f, .width = 0.42f}, true},
        {"Mantid Soldier", {.top = 0.34f, .chin = 0.90f, .floor = 1.03f, .middle = 0.22f, .width = 0.63f}, false},
        {"Oblivion Spawn", {.top = 0.36f, .chin = 0.67f, .floor = 1.03f, .middle = 0.22f, .width = 0.63f}, false},
        {"Symbiont", {.top = 0.05f, .chin = 0.47f, .floor = 1.50f, .middle = 0.22f, .width = 0.42f}, true},
        {"Mantid Mites", {.top = 0.68f, .chin = 0.98f, .floor = 1.01f, .middle = 0.22f, .width = 0.63f}, false},
    };
    for (size_t i = 0; i < sizeof fighters / sizeof fighters[0]; ++i) {
        const PreviewShape *shape = &fighters[i].shape;
        PreviewFrame frame = {0};
        Test_Check(place(shape, CELLS, &frame) == MOTECH_OK, fighters[i].name);
        const float over = (shape->top - (frame.y - 0.5f * frame.height)) / frame.height;
        const float chin = (shape->chin - (frame.y - 0.5f * frame.height)) / frame.height;
        Test_Check(near(frame.x, shape->middle), "the head stands in the middle of the bay");
        Test_Check(over >= SKY - 1e-4f && over <= 0.37f && chin < 0.96f, "its top and its chin are in the bay, and it never lies at its foot");
        Test_Check(!fighters[i].fills || near(over, SKY), "a bust that fills the bay keeps the room over its head and no more");
        Test_Check(frame.height * CELLS >= 0.7f * shape->width - 1e-4f, "no side of the head loses more than 15 percent");
    }
}

/** A bay that slides open moves the frame with no jump, also where the head leaves the floor. */
static void check_slide(void)
{
    const PreviewShape mites = {.top = 0.68f, .chin = 0.98f, .floor = 1.01f, .middle = 0.22f, .width = 0.63f};
    PreviewFrame before = {0};
    for (int step = 0; step <= 200; ++step) {
        PreviewFrame frame = {0};
        Test_Check(place(&mites, CELLS * (1.0f + (float)step / 200.0f), &frame) == MOTECH_OK, "every width has a frame");
        const float over = (mites.top - frame.y) / frame.height, last = step ? (mites.top - before.y) / before.height : over;
        Test_Check(fabsf(over - last) < 0.01f, "the head moves by less than a hundredth of the bay a step");
        before = frame;
    }
}

/** A weapon beside the head is not the head, however high it stands. */
static void check_weapon(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.08f, 0.18f, 0.30f);
    add(&bust, WEAPON, 0.12f, 0.06f, 0.02f, 0.40f);
    (void)frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.18f) && near(shape.width, 0.08f), "the weapon beside it does not count");
}

/** Adds a Mantid Drone: a head before a torso whose two blades stand higher than it. */
static void add_drone(Boxes *bust)
{
    add(bust, TORSO, 0.0f, 0.22f, 0.740f, 1.045f);
    add(bust, TORSO, -0.15f, 0.06f, 0.531f, 0.740f);
    add(bust, TORSO, 0.15f, 0.06f, 0.531f, 0.740f);
    add(bust, HEAD, 0.0f, 0.135f, 0.570f, 0.716f);
}

/**
 * The second player of a Trial stands in the lower bay, whose seat tilts its fighter, so his long legs are in the picture too and
 * his head is 3.5 percent of all that shows. It is the head all the same. With the torso and its blades taken for one he stood
 * small under a bay left a third empty.
 */
static void check_legs(void)
{
    Boxes lower = {0}, upper = {0};
    PreviewShape shape;
    add_drone(&lower);
    add(&lower, LEGS, -0.30f, 0.28f, 1.045f, 1.855f);
    add(&lower, LEGS, 0.30f, 0.28f, 1.045f, 1.855f);
    const PreviewFrame narrow = frame_of(&lower, CELLS, &shape), wide = frame_of(&lower, 2.0f * CELLS, &shape);
    Test_Check(near(shape.top, 0.570f) && near(shape.width, 0.135f) && near(shape.chin, 0.716f), "the head ends where it does");
    Test_Check(near(shape.top - (narrow.y - 0.5f * narrow.height), SKY * narrow.height), "the lower bay keeps the room over the head and no more");
    Test_Check(shape.width > 0.8f * narrow.height * CELLS, "and the head fills it from side to side");
    check_always(&shape, narrow, CELLS, "long legs keep the rules");
    check_always(&shape, wide, 2.0f * CELLS, "and in a wide bay");

    add_drone(&upper);
    const PreviewFrame first = frame_of(&upper, CELLS, &shape);
    Test_Check(near(first.height, narrow.height) && near(first.y, narrow.y), "the two players of a Trial are framed alike");
}

/** A small part high on a head of a common width never takes its place, as a plate on the brow would: it only sits on it. */
static void check_brow(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.38f, 0.78f);
    add(&bust, HEAD, 0.0f, 0.12f, 0.18f, 0.38f);
    add(&bust, JAW, 0.0f, 0.10f, 0.19f, 0.24f); /* 3.4 percent of the surface */
    (void)frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.18f) && near(shape.chin, 0.38f) && near(shape.width, 0.12f), "the whole head is the head");
}

/** Horns or a crest wider than the head sit on it, so they are a part of it. */
static void check_horns(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.08f, 0.18f, 0.30f);
    add(&bust, HORNS, 0.0f, 0.14f, 0.15f, 0.19f);
    const PreviewFrame frame = frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.15f) && near(shape.width, 0.14f), "the horns are the top and the sides of the head");
    check_always(&shape, frame, NARROW, "horns keep the rules");
}

/** A bust that leans to one side stands in the middle of a bay that nearly holds it, and by its head in a narrower one. */
static void check_lean(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, -0.03f, 0.19f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.06f, 0.18f, 0.30f);
    const PreviewFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 2.0f * NARROW, &shape);
    Test_Check(near(shape.left, AXIS - 0.125f) && near(shape.right, AXIS + 0.065f), "the sides of the bust are found");
    Test_Check(near(narrow.x, AXIS), "a bay it is far too wide for stands on the head");
    Test_Check(near(wide.x, AXIS - 0.03f), "a bay that holds it stands on the whole");
    check_always(&shape, wide, 2.0f * NARROW, "and the head stays inside");
}

/** A body with no head of its own takes its upper part for the head. */
static void check_headless(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.07f, 0.22f, 0.10f, 0.50f); /* its middle is beside the axis, and it covers the axis */
    add(&bust, HEAD, 0.0f, 0.08f, 0.30f, 0.36f);   /* a mouth low on the body */
    const PreviewFrame frame = frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.10f) && near(shape.chin, 0.10f + 0.38f * 0.40f), "the upper 38 percent are the head");
    check_always(&shape, frame, NARROW, "a body with no head keeps the rules");
}

/** A fighter fills a wide bay as he fills the narrow one of the cartridge: his head keeps its share of the surface of the bay, a
 * bust as wide as shoulders reaches both sides, and little of the bay stays bare over a low one. */
static void check_wide(void)
{
    static constexpr float CLASSIC = 35.0f / 79.0f;
    Test_Check(near(closer(CELLS), 1.0f) && near(closer(CLASSIC), 1.0f), "the four bays of the cartridge are as it framed them");
    Test_Check(near(closer(2.0f * CLASSIC), sqrtf(2.0f)) && near(closer(9.0f), sqrtf(2.0f)),
               "twice the width is the root of two closer, and no bay moves in further");

    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.22f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.09f, 0.18f, 0.30f);
    const PreviewFrame narrow = frame_of(&bust, CLASSIC, &shape), wide = frame_of(&bust, 2.0f * CLASSIC, &shape);
    const float head = shape.width * (shape.chin - shape.top);
    Test_Check(near(head / (narrow.height * narrow.height * CLASSIC), head / (wide.height * wide.height * 2.0f * CLASSIC)),
               "the head keeps its share of the bay");
    const float half = 0.5f * wide.height * 2.0f * CLASSIC;
    /* As large as the bay is tall he would leave a sixth of it black beside him. */
    Test_Check(shape.right - shape.left < 2.0f * CLASSIC * narrow.height && shape.left <= wide.x - half + 0.01f &&
                   shape.right >= wide.x + half - 0.01f,
               "and the shoulders reach both sides");
    check_always(&shape, wide, 2.0f * CLASSIC, "a wide bay keeps the rules");

    Boxes slim = {0}; /* a long head on shoulders that would end before the sides of the bay */
    add(&slim, TORSO, 0.0f, 0.24f, 0.36f, 0.56f);
    add(&slim, HEAD, 0.0f, 0.09f, 0.18f, 0.36f);
    const PreviewFrame close = frame_of(&slim, 2.0f * CLASSIC, &shape);
    Test_Check(near(close.height * 2.0f * CLASSIC, shape.right - shape.left), "a slim bust reaches both sides exactly");
    check_always(&shape, close, 2.0f * CLASSIC, "and keeps the rules");

    static const struct {
        PreviewShape shape;
        float bare; /* the most of the bay over the head */
        const char *name;
    } low[] = {{{.top = 0.36f, .chin = 0.67f, .floor = 1.03f, .middle = 0.22f, .width = 0.63f}, 0.14f, "Oblivion Spawn"},
               {{.top = 0.68f, .chin = 0.98f, .floor = 1.01f, .middle = 0.22f, .width = 0.63f}, 0.29f, "Mantid Mites"}};
    for (size_t i = 0; i < sizeof low / sizeof low[0]; ++i) {
        PreviewFrame frame = {0};
        const float aspect = 2.0f * CELLS;
        Test_Check(place(&low[i].shape, aspect, &frame) == MOTECH_OK, low[i].name);
        const float over = (low[i].shape.top - (frame.y - 0.5f * frame.height)) / frame.height;
        Test_Check(over >= SKY - 1e-4f && over <= low[i].bare, "a wide low fighter leaves little of the bay bare");
        Test_Check(frame.height * aspect >= 0.6f * low[i].shape.width - 1e-4f, "and no side of the head loses more than a fifth");
    }
}

/** A part that is not shown keeps its points and has no triangle. Its place and even a broken point of it change nothing. */
static void check_unseen(void)
{
    Boxes bust = {0};
    add(&bust, TORSO, 0.0f, 0.3f, 0.3f, 0.6f);
    add(&bust, HEAD, 0.0f, 0.1f, 0.2f, 0.3f);
    PreviewShape seen, shape;
    (void)frame_of(&bust, NARROW, &seen);
    const uint32_t shown = bust.index_count;
    add(&bust, HEAD, 0.0f, 0.4f, 0.0f, 0.3f);
    (void)frame_of(&bust, NARROW, &shape);
    Test_Check(shape.top < seen.top && shape.width > seen.width, "a part that is shown counts");
    bust.index_count = shown;
    bust.points[bust.count - 1].x = INFINITY;
    (void)frame_of(&bust, NARROW, &shape);
    Test_Check(shape.top == seen.top && shape.width == seen.width && shape.left == seen.left && shape.right == seen.right,
               "a part with no triangle counts for nothing");
}

/** Says what is refused, and that a refusal writes nothing. */
static void check_refusals(void)
{
    Boxes bust = {0};
    add(&bust, HEAD, 0.0f, 0.1f, 0.2f, 0.3f);
    PreviewShape shape, kept;
    memset(&shape, 7, sizeof shape);
    memcpy(&kept, &shape, sizeof kept);
    const PreviewMesh good_mesh = mesh_of(&bust);
    PreviewMesh bad[4];
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        bad[i] = good_mesh;
    bad[0].points = nullptr;
    bad[1].indices = nullptr;
    bad[2].index_count = 2;
    bad[3].count = 3;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(PreviewShape_Measure(&bad[i], AXIS, PANEL, &shape) == MOTECH_ERR_INVALID, "a bust that cannot be read is refused");
    Test_Check(PreviewShape_Measure(nullptr, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   PreviewShape_Measure(&good_mesh, NAN, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   PreviewShape_Measure(&good_mesh, AXIS, 0.0f, &shape) == MOTECH_ERR_INVALID &&
                   PreviewShape_Measure(&good_mesh, AXIS, PANEL, nullptr) == MOTECH_ERR_INVALID,
               "and so is a bay with no line");
    Test_Check(PreviewShape_Measure(&good_mesh, 9.0f, PANEL, &shape) == MOTECH_ERR_NOT_FOUND, "nothing near the axis is no bust");
    bust.points[1].bone = PREVIEW_BONES;
    Test_Check(PreviewShape_Measure(&good_mesh, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID, "a bone out of range is refused");
    bust.points[1] = (PreviewPoint){.x = INFINITY, .bone = HEAD};
    Test_Check(PreviewShape_Measure(&good_mesh, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID, "a point at no place is refused");
    Test_Check(shape.top == kept.top && shape.width == kept.width, "a refusal writes nothing");

    const PreviewShape good = {.top = 0.1f, .chin = 0.2f, .floor = 0.4f, .middle = AXIS, .width = 0.1f};
    PreviewFrame frame = {7.0f, 7.0f, 7.0f};
    const PreviewShape flat = {.top = 0.1f, .chin = 0.1f, .floor = 0.4f, .middle = AXIS, .width = 0.1f};
    Test_Check(place(&good, 0.0f, &frame) == MOTECH_ERR_INVALID && place(&good, NAN, &frame) == MOTECH_ERR_INVALID &&
                   place(&flat, NARROW, &frame) == MOTECH_ERR_INVALID &&
                   frame.height == 7.0f,
               "a bay or a bust with no shape is refused");
}

/** A swarm with scattered bones frames every shown part together, ignoring points no triangle uses. */
static void check_whole(void)
{
    Boxes swarm = {0};
    add(&swarm, 1, -0.06f, 0.02f, 0.40f, 0.43f);
    add(&swarm, 2, 0.06f, 0.02f, 0.49f, 0.52f);
    swarm.points[swarm.count++] = (PreviewPoint){.x = 2.0f, .y = 0.01f, .bone = 0};
    const PreviewMesh mesh = mesh_of(&swarm);
    PreviewShape shape;
    Test_Check(PreviewShape_MeasureWhole(&mesh, &shape) == MOTECH_OK, "a scattered swarm is measured as one whole");
    Test_Check(near(shape.left, AXIS - 0.07f) && near(shape.right, AXIS + 0.07f) && near(shape.top, 0.40f) &&
                   near(shape.chin, 0.52f) && near(shape.floor, 0.52f) && near(shape.middle, AXIS) && near(shape.width, 0.14f),
               "the whole shape spans every shown bone and ignores unused points");
    PreviewFrame frame = {0};
    Test_Check(place(&shape, 1.0f, &frame) == MOTECH_OK, "a wide bay places the swarm");
    check_always(&shape, frame, 1.0f, "the swarm stays inside its bay");
    const PreviewPoint flat_pts[3] = {{AXIS, 0.4f, 0}, {AXIS, 0.4f, 0}, {AXIS, 0.4f, 0}};
    const uint16_t flat_idx[3] = {0, 1, 2};
    const PreviewMesh flat = {.points = flat_pts, .indices = flat_idx, .count = 3, .index_count = 3};
    Test_Check(PreviewShape_MeasureWhole(nullptr, &shape) == MOTECH_ERR_INVALID &&
                   PreviewShape_MeasureWhole(&mesh, nullptr) == MOTECH_ERR_INVALID &&
                   PreviewShape_MeasureWhole(&flat, &shape) == MOTECH_ERR_NOT_FOUND,
               "an invalid or empty whole mesh is refused");
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void)
{
    check_common();
    check_short();
    check_wide_head();
    check_fighters();
    check_slide();
    check_weapon();
    check_legs();
    check_brow();
    check_horns();
    check_lean();
    check_headless();
    check_wide();
    check_unseen();
    check_whole();
    check_refusals();
    return 0;
}
