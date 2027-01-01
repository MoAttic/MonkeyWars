/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_preview_shape.c
 * @brief The bust of any fighter is framed by its whole silhouette: a common build, a tall, a short and a wide bust, a flat swarm, a
 * head under a raised weapon, a small head over long legs, one who leans forward, a body with no head of its own and a whole body
 * with legs, in narrow and wide bays of 4:3 and 16:9 pages and between them.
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

/** Tells how much closer a pack character stands in a bay of a shape. */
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

/** The sides of a bay that stay free beside a whole silhouette, and the heads the closest bay is tall. */
static constexpr float SIDE = 0.03f, LEAST_HEADS = 1.25f;

/**
 * Checks what holds for every bust: the same room is over each of them, the end of it never shows, so no bare floor does, and it is
 * cut at its sides only where the bay already shows its whole height.
 */
static void check_always(const PreviewShape *shape, PreviewFrame frame, float aspect, const char *what)
{
    const float end = shape->floor - RIM * (shape->floor - shape->top), bottom = frame.y + 0.5f * frame.height;
    const float half = 0.5f * frame.height * aspect;
    const bool whole = shape->left >= frame.x - half - 1e-4f && shape->right <= frame.x + half + 1e-4f;
    Test_Check(near(shape->top - (frame.y - 0.5f * frame.height), SKY * frame.height), what);
    Test_Check(bottom <= end + 1e-4f, what);
    Test_Check(whole || near(bottom, end), what);
    Test_Check(fabsf(frame.x - shape->middle) <= 0.5f * fmaxf(frame.height * aspect - shape->width, 0.0f) + 1e-4f, what);
}

/** A common build: the jaw is a part of the head, and the shoulders are wider than a narrow bay can show, so it shows him to his end. */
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
    Test_Check(near(frame.height, 0.96f * 0.52f / 0.91f), "a narrow bay shows the whole height of him under the room over his head");
    check_always(&shape, frame, NARROW, "a common build keeps the rules");
}

/** A tall bust shows both its sides, in a narrow bay too, and no more of its height than that needs. */
static void check_tall(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.30f, 1.30f);
    add(&bust, HEAD, 0.0f, 0.10f, 0.18f, 0.30f);
    static const float aspects[] = {NARROW, 1.5f * NARROW, 2.0f * NARROW, 2.0f};
    for (size_t i = 0; i < sizeof aspects / sizeof aspects[0]; ++i) {
        const PreviewFrame frame = frame_of(&bust, aspects[i], &shape);
        Test_Check(near(frame.height * aspects[i], 0.30f / (1.0f - 2.0f * SIDE)),
                   "the whole silhouette is in the bay with the room beside it");
        check_always(&shape, frame, aspects[i], "a tall bust keeps the rules");
    }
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
    Test_Check(wide.height < narrow.height && near(wide.height, LEAST_HEADS * 0.12f),
               "a wider bay moves in on its sides, as far as its head allows");
    check_always(&shape, narrow, NARROW, "a short bust keeps the rules");
    check_always(&shape, wide, 2.0f * NARROW, "and in a wider bay");
}

/** A bust much wider than it is tall fills a narrow bay from the room over it to the floor. It neither lies at the foot of a black bay
 * nor floats in the middle of one, and a bay with the room for its sides shows them. */
static void check_flat(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.10f, 0.30f, 0.34f);
    add(&bust, HEAD, 0.0f, 0.40f, 0.18f, 0.30f);
    const PreviewFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 8.0f * NARROW, &shape);
    Test_Check(near(narrow.height, 0.96f * (shape.floor - shape.top) / 0.91f) && near(narrow.x, shape.middle),
               "a narrow bay shows its whole height and its middle");
    Test_Check(wide.height * 8.0f * NARROW >= shape.width, "a bay with the room for it shows all of it");
    check_always(&shape, narrow, NARROW, "a flat bust keeps the rules");
    check_always(&shape, wide, 8.0f * NARROW, "and in a bay wide enough for it");
}

/** The bay of the pause and of the narrow select pages, 34 by 79 cells of the menu. */
static constexpr float CELLS = 34.0f / 79.0f;

/** All 17 fighters of the cartridge as the camera of the menu saw their busts in the running game, in heights of its picture. The last
 * one is a swarm, twice as wide as it is tall. */
static const PreviewShape k_cast[] = {
    {.top = 0.0637f, .chin = 0.2684f, .floor = 0.5261f, .middle = 0.1713f, .width = 0.1552f, .left = 0.0036f, .right = 0.3318f},
    {.top = 0.0866f, .chin = 0.2403f, .floor = 0.5358f, .middle = 0.1686f, .width = 0.1627f, .left = -0.2845f, .right = 0.4674f},
    {.top = 0.0705f, .chin = 0.2589f, .floor = 0.4972f, .middle = 0.1666f, .width = 0.1353f, .left = -0.0565f, .right = 0.3792f},
    {.top = 0.0693f, .chin = 0.2429f, .floor = 0.4738f, .middle = 0.1682f, .width = 0.1739f, .left = -0.1173f, .right = 0.4378f},
    {.top = -0.0197f, .chin = 0.4224f, .floor = 0.4239f, .middle = 0.1412f, .width = 0.4319f, .left = -0.0748f, .right = 0.3571f},
    {.top = 0.0549f, .chin = 0.2517f, .floor = 0.5353f, .middle = 0.1726f, .width = 0.1205f, .left = -0.0469f, .right = 0.3877f},
    {.top = 0.0651f, .chin = 0.3456f, .floor = 0.7522f, .middle = 0.1744f, .width = 0.1973f, .left = -0.1283f, .right = 0.4817f},
    {.top = 0.0294f, .chin = 0.2965f, .floor = 0.5210f, .middle = 0.1597f, .width = 0.2756f, .left = -0.3311f, .right = 0.5645f},
    {.top = 0.0738f, .chin = 0.2368f, .floor = 0.5026f, .middle = 0.1743f, .width = 0.3203f, .left = -0.0184f, .right = 0.3961f},
    {.top = 0.0166f, .chin = 0.3618f, .floor = 0.5341f, .middle = 0.1760f, .width = 0.4303f, .left = -0.0391f, .right = 0.3912f},
    {.top = 0.0727f, .chin = 0.2122f, .floor = 0.5361f, .middle = 0.1730f, .width = 0.2658f, .left = -0.1630f, .right = 0.5073f},
    {.top = 0.0435f, .chin = 0.2423f, .floor = 0.5594f, .middle = 0.1583f, .width = 0.1624f, .left = -0.2436f, .right = 0.4200f},
    {.top = 0.0642f, .chin = 0.2650f, .floor = 0.5954f, .middle = 0.1878f, .width = 0.1313f, .left = -0.0973f, .right = 0.3773f},
    {.top = 0.0520f, .chin = 0.2236f, .floor = 0.5800f, .middle = 0.1793f, .width = 0.1928f, .left = -0.0594f, .right = 0.4173f},
    {.top = 0.0126f, .chin = 0.2908f, .floor = 1.2679f, .middle = 0.1624f, .width = 0.2543f, .left = -0.1104f, .right = 0.4124f},
    {.top = 0.0837f, .chin = 0.2988f, .floor = 0.9088f, .middle = 0.1677f, .width = 0.1330f, .left = -0.0233f, .right = 0.2831f},
    {.top = 0.0501f, .chin = 0.3732f, .floor = 0.3843f, .middle = 0.1522f, .width = 0.5855f, .left = -0.1406f, .right = 0.4449f},
};
enum { CAST = sizeof k_cast / sizeof k_cast[0] };
static_assert(CAST == 17, "every fighter of the cartridge is here");

/** Gives the share of the width of a fighter a frame shows. */
static float shown_of(const PreviewShape *shape, PreviewFrame frame, float aspect)
{
    const float half = 0.5f * frame.height * aspect;
    return (fminf(shape->right, frame.x + half) - fmaxf(shape->left, frame.x - half)) / (shape->right - shape->left);
}

/** The bays of the pages, in target pixels: each fighter has the same room over him in all of them, nothing bare under him, and his
 * sides cut only where his bust is too short for the bay. */
static void check_cast(void)
{
    static const struct {
        MoTechViewportSize target;
        float width, height;
        float least; /* the least share of the width of a fighter but the swarm it shows */
        const char *name;
    } bays[] = {
        {{1440, 1080}, 164.0f, 381.0f, 0.24f, "a skinny bay at 4:3"},
        {{1920, 1080}, 164.0f, 381.0f, 0.24f, "a skinny bay at 16:9"},
        {{1440, 1080}, 250.0f, 381.0f, 0.37f, "a bay between the two at 4:3"},
        {{1920, 1080}, 330.0f, 372.0f, 0.50f, "a wide bay at 16:9"},
        {{1440, 1080}, 640.0f, 372.0f, 0.95f, "a stacked bay at 4:3"},
        {{1920, 1080}, 1200.0f, 372.0f, 1.0f, "a stacked bay at 16:9"},
    };
    for (size_t b = 0; b < sizeof bays / sizeof bays[0]; ++b) {
        const float aspect = bays[b].width / bays[b].height;
        for (size_t i = 0; i < CAST; ++i) {
            static const MwuiRect panel = {18, 15, 52, 94};
            PreviewBay bay;
            const MwuiRect box = {100.0f, 50.0f, 100.0f + bays[b].width, 50.0f + bays[b].height};
            Test_Check(PreviewBay_Open(bays[b].target, box, panel, &bay) == MOTECH_OK &&
                           PreviewBay_Show(&bay, &(PreviewSubject){.bust = &k_cast[i]}) == MOTECH_OK,
                       bays[b].name);
            check_always(&k_cast[i], bay.frame, aspect, bays[b].name);
            Test_Check(i == CAST - 1 || shown_of(&k_cast[i], bay.frame, aspect) >= bays[b].least - 1e-3f, bays[b].name);
        }
    }
}

/**
 * Mantid Mites, the swarm of the cast, in the skinny bay and in the stacked ones: 9 percent of the bay is over it and none of it is
 * cut at the sides.
 */
static void check_swarm(void)
{
    static const float aspects[] = {164.0f / 381.0f, CELLS, 640.0f / 372.0f, 1200.0f / 372.0f, 9.0f};
    PreviewShape swarm = k_cast[CAST - 1];
    swarm.swarm = true;
    for (size_t i = 0; i < sizeof aspects / sizeof aspects[0]; ++i) {
        PreviewFrame frame = {0};
        Test_Check(place(&swarm, aspects[i], &frame) == MOTECH_OK, "the swarm is placed");
        Test_Check(near(swarm.top - (frame.y - 0.5f * frame.height), SKY * frame.height), "the room over the swarm is 9 percent");
        Test_Check(shown_of(&swarm, frame, aspects[i]) >= 1.0f - 1e-3f, "no side of the swarm is cut");
        Test_Check(swarm.floor <= frame.y + 0.5f * frame.height + 1e-4f, "and it shows down to its end");
    }
}

/** A swarm is measured by the box of all it shows, and a null pointer is refused. */
static void check_swarm_measure(void)
{
    Boxes bust = {0};
    add(&bust, TORSO, -0.25f, 0.10f, 0.30f, 0.40f);
    add(&bust, HEAD, 0.25f, 0.10f, 0.10f, 0.20f);
    const PreviewMesh mesh = mesh_of(&bust);
    PreviewShape shape;
    Test_Check(PreviewShape_MeasureSwarm(&mesh, &shape) == MOTECH_OK && shape.swarm, "the swarm is measured");
    Test_Check(near(shape.left, AXIS - 0.30f) && near(shape.right, AXIS + 0.30f) && near(shape.top, 0.10f) && near(shape.floor, 0.40f),
               "its box holds both bodies");
    Test_Check(PreviewShape_MeasureSwarm(nullptr, &shape) == MOTECH_ERR_INVALID &&
                   PreviewShape_MeasureSwarm(&mesh, nullptr) == MOTECH_ERR_INVALID,
               "a null pointer is refused");
}

/** A bay that slides open moves the frame of no fighter with a jump. */
static void check_slide(void)
{
    for (size_t i = 0; i < CAST; ++i) {
        PreviewFrame before = {0};
        for (int step = 0; step <= 200; ++step) {
            PreviewFrame frame = {0};
            Test_Check(place(&k_cast[i], CELLS * (1.0f + (float)step / 200.0f), &frame) == MOTECH_OK, "every width has a frame");
            Test_Check(step == 0 || (fabsf(frame.height - before.height) < 0.01f * before.height &&
                                     fabsf(frame.x - before.x) < 0.01f * before.height),
                       "the bay moves by less than a hundredth a step");
            before = frame;
        }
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
 * his head is 3.5 percent of all that shows. It is the head all the same.
 */
static void check_legs(void)
{
    Boxes lower = {0}, upper = {0};
    PreviewShape shape;
    add_drone(&lower);
    add(&lower, LEGS, -0.30f, 0.28f, 1.055f, 1.855f);
    add(&lower, LEGS, 0.30f, 0.28f, 1.055f, 1.855f);
    const PreviewFrame narrow = frame_of(&lower, CELLS, &shape), wide = frame_of(&lower, 2.0f * CELLS, &shape);
    Test_Check(near(shape.top, 0.570f) && near(shape.width, 0.135f) && near(shape.chin, 0.716f), "the head ends where it does");
    Test_Check(near(shape.left, AXIS - 0.18f) && near(shape.right, AXIS + 0.18f), "and the legs under his floor do not widen him");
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

/** One who leans forward has his hump a little over his head, and the room is over the hump. */
static void check_hump(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, 0.0f, 0.34f, 0.16f, 0.60f);
    add(&bust, HEAD, 0.0f, 0.10f, 0.18f, 0.32f);
    const PreviewFrame narrow = frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.16f) && near(shape.chin, 0.32f), "the top is what stands highest over the head");
    check_always(&shape, narrow, NARROW, "one who leans forward keeps the rules");
    check_always(&shape, frame_of(&bust, 2.0f * NARROW, &shape), 2.0f * NARROW, "and in a wide bay");
}

/** A bust that leans to one side stands in the middle of a bay that nearly holds it, and by its head in a narrower one. */
static void check_lean(void)
{
    Boxes bust = {0};
    PreviewShape shape;
    add(&bust, TORSO, -0.03f, 0.34f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.06f, 0.18f, 0.30f);
    const PreviewFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 2.0f * NARROW, &shape);
    Test_Check(near(shape.left, AXIS - 0.20f) && near(shape.right, AXIS + 0.14f), "the sides of the bust are found");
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

/** A wide bay shows the whole silhouette of a common build and of a slim one, no smaller than it has to. */
static void check_wide(void)
{
    static constexpr float CLASSIC = 35.0f / 79.0f;
    Test_Check(near(closer(CELLS), 1.0f) && near(closer(CLASSIC), 1.0f), "the four bays of the cartridge move in on no pack character");
    Test_Check(near(closer(2.0f * CLASSIC), sqrtf(2.0f)) && near(closer(9.0f), sqrtf(2.0f)),
               "twice the width is the root of two closer, and no bay moves in further");
    static const float shoulders[] = {0.22f, 0.24f, 0.40f};
    for (size_t i = 0; i < sizeof shoulders / sizeof shoulders[0]; ++i) {
        Boxes bust = {0};
        PreviewShape shape;
        add(&bust, TORSO, 0.0f, shoulders[i], 0.30f, 0.70f);
        add(&bust, HEAD, 0.0f, 0.09f, 0.18f, 0.30f);
        const PreviewFrame wide = frame_of(&bust, 2.0f * CLASSIC, &shape);
        Test_Check(near(wide.height * 2.0f * CLASSIC, shoulders[i] / (1.0f - 2.0f * SIDE)), "both shoulders are in the bay and fill it");
        check_always(&shape, wide, 2.0f * CLASSIC, "a wide bay keeps the rules");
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

    const PreviewShape good = {.top = 0.1f, .chin = 0.2f, .floor = 0.4f, .middle = AXIS, .width = 0.1f, .left = 0.1f, .right = 0.3f};
    PreviewFrame frame = {7.0f, 7.0f, 7.0f};
    const PreviewShape flat = {.top = 0.1f, .chin = 0.1f, .floor = 0.4f, .middle = AXIS, .width = 0.1f, .left = 0.1f, .right = 0.3f};
    const PreviewShape no_sides = {.top = 0.1f, .chin = 0.2f, .floor = 0.4f, .middle = AXIS, .width = 0.1f};
    Test_Check(place(&good, 0.0f, &frame) == MOTECH_ERR_INVALID && place(&good, NAN, &frame) == MOTECH_ERR_INVALID &&
                   place(&flat, NARROW, &frame) == MOTECH_ERR_INVALID && place(&no_sides, NARROW, &frame) == MOTECH_ERR_INVALID &&
                   frame.height == 7.0f,
               "a bay or a bust with no shape is refused");
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void)
{
    check_common();
    check_tall();
    check_short();
    check_flat();
    check_cast();
    check_swarm();
    check_swarm_measure();
    check_slide();
    check_weapon();
    check_legs();
    check_brow();
    check_horns();
    check_hump();
    check_lean();
    check_headless();
    check_wide();
    check_unseen();
    check_refusals();
    return 0;
}
