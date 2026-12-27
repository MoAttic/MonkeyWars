/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_portrait_frame.c
 * @brief The bust of any fighter is framed by its head: a common build, a short bust, a head wider than the bay, a head under a
 * raised weapon, a body with no head of its own and a whole body with legs, in the bay of the cartridge and in wider ones.
 */
#include <math.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../portrait_frame.h"
#include "motech/status.h"

/** The line and the panel of the first seat, in heights of the picture, and the shape of its bay. */
static constexpr float AXIS = 0.164f, PANEL = 0.16f, NARROW = 0.444f;
/** The free room over a head, and the share of a bust that stays under the floor of the bay. */
static constexpr float SKY = 0.09f, RIM = 0.04f;
/** The bones of the busts. */
enum { TORSO, HEAD, JAW, WEAPON, BOXES_MAX };

/** A bust made of upright boxes, each on a bone. */
typedef struct Boxes {
    PortraitPoint points[4 * BOXES_MAX];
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
            (PortraitPoint){.x = x + (i % 2 ? 0.5f : -0.5f) * width, .y = i / 2 ? bottom : top, .bone = bone};
}

/**
 * Measures a bust and places it.
 * @param bust the bust
 * @param aspect the shape of the bay
 * @param shape receives the shape
 * @return the frame
 */
static PortraitFrame frame_of(const Boxes *bust, float aspect, PortraitShape *shape)
{
    PortraitFrame frame = {0};
    Test_Check(Portrait_Measure(bust->points, bust->count, bust->indices, bust->index_count, AXIS, PANEL, shape) == MOTECH_OK &&
                   Portrait_Place(shape, aspect, &frame) == MOTECH_OK,
               "the bust is measured and placed");
    return frame;
}

/** Tells whether two lengths are the same to a thousandth of the picture. */
static bool near(float a, float b)
{
    return fabsf(a - b) < 1e-3f;
}

/** Checks what holds for every bust: the end of it never shows, and the free room over the head is there. */
static void check_always(const PortraitShape *shape, PortraitFrame frame, float aspect, const char *what)
{
    Test_Check(frame.y + 0.5f * frame.height <= shape->floor - RIM * (shape->floor - shape->top) + 1e-4f, what);
    Test_Check(shape->top - (frame.y - 0.5f * frame.height) >= SKY * frame.height - 1e-4f, what);
    Test_Check(fabsf(frame.x - shape->middle) <= 0.5f * fmaxf(frame.height * aspect - shape->width, 0.0f) + 1e-4f, what);
}

/** A common build: the bay is 2.4 heads tall, and the jaw is a part of the head. */
static void check_common(void)
{
    Boxes bust = {0};
    PortraitShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.01f, 0.06f, 0.18f, 0.30f);
    add(&bust, JAW, 0.03f, 0.04f, 0.26f, 0.29f);
    const PortraitFrame frame = frame_of(&bust, NARROW, &shape);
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
    PortraitShape shape;
    add(&bust, TORSO, 0.0f, 0.12f, 0.30f, 0.36f);
    add(&bust, HEAD, 0.0f, 0.10f, 0.18f, 0.30f);
    const PortraitFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 2.0f * NARROW, &shape);
    Test_Check(near(narrow.y + 0.5f * narrow.height, 0.36f - RIM * 0.18f), "a short bust stands on the floor, its ragged end under it");
    Test_Check(wide.height <= narrow.height && near(wide.height, (1.0f - RIM) * 0.18f / (1.0f - SKY)), "a wider bay shows it as large as its height allows");
    check_always(&shape, narrow, NARROW, "a short bust keeps the rules");
    check_always(&shape, wide, 2.0f * NARROW, "and in a wider bay");
}

/** A head wider than the bay loses a little at each side, only where the bay would else stand empty. */
static void check_wide_head(void)
{
    Boxes bust = {0};
    PortraitShape shape;
    add(&bust, TORSO, 0.0f, 0.10f, 0.30f, 0.34f);
    add(&bust, HEAD, 0.0f, 0.40f, 0.18f, 0.30f);
    const PortraitFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 8.0f * NARROW, &shape);
    Test_Check(near(narrow.height * NARROW, 0.7f * shape.width), "at most 15 percent goes at each side");
    Test_Check(wide.height * 8.0f * NARROW >= shape.width, "a bay with the room for it shows the whole head");
    Test_Check(near(narrow.y, shape.top + 0.5f * 0.96f * (shape.floor - shape.top)), "and one that leaves most of the bay empty stands in its middle");

    Boxes tall = {0};
    add(&tall, TORSO, 0.0f, 0.10f, 0.30f, 0.60f);
    add(&tall, HEAD, 0.0f, 0.18f, 0.18f, 0.30f);
    const PortraitFrame whole = frame_of(&tall, NARROW, &shape);
    Test_Check(whole.height * NARROW >= shape.width, "a head that leaves less than a third of the bay empty loses nothing");
}

/** The bay of the pause and of the narrow select pages, 34 by 79 cells of the menu. */
static constexpr float CELLS = 34.0f / 79.0f;

/** Fighters of the cartridge as the narrow bay showed them in the captures of all 17, in heights of that bay. */
static void check_fighters(void)
{
    static const struct {
        const char *name;
        PortraitShape shape;
        bool fills; /* the bust reaches from the top of the bay to its floor */
    } fighters[] = {
        {"Mantid Drone", {.top = 0.03f, .chin = 0.44f, .floor = 1.30f, .middle = 0.22f, .width = 0.42f}, true},
        {"Mantid Soldier", {.top = 0.34f, .chin = 0.90f, .floor = 1.03f, .middle = 0.22f, .width = 0.63f}, false},
        {"Oblivion Spawn", {.top = 0.36f, .chin = 0.67f, .floor = 1.03f, .middle = 0.22f, .width = 0.63f}, false},
        {"Symbiont", {.top = 0.05f, .chin = 0.47f, .floor = 1.50f, .middle = 0.22f, .width = 0.42f}, true},
        {"Mantid Mites", {.top = 0.68f, .chin = 0.98f, .floor = 1.01f, .middle = 0.22f, .width = 0.63f}, false},
    };
    for (size_t i = 0; i < sizeof fighters / sizeof fighters[0]; ++i) {
        const PortraitShape *shape = &fighters[i].shape;
        PortraitFrame frame = {0};
        Test_Check(Portrait_Place(shape, CELLS, &frame) == MOTECH_OK, fighters[i].name);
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
    const PortraitShape mites = {.top = 0.68f, .chin = 0.98f, .floor = 1.01f, .middle = 0.22f, .width = 0.63f};
    PortraitFrame before = {0};
    for (int step = 0; step <= 200; ++step) {
        PortraitFrame frame = {0};
        Test_Check(Portrait_Place(&mites, CELLS * (1.0f + (float)step / 200.0f), &frame) == MOTECH_OK, "every width has a frame");
        const float over = (mites.top - frame.y) / frame.height, last = step ? (mites.top - before.y) / before.height : over;
        Test_Check(fabsf(over - last) < 0.01f, "the head moves by less than a hundredth of the bay a step");
        before = frame;
    }
}

/** A weapon beside the head is not the head, however high it stands. */
static void check_weapon(void)
{
    Boxes bust = {0};
    PortraitShape shape;
    add(&bust, TORSO, 0.0f, 0.30f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.08f, 0.18f, 0.30f);
    add(&bust, WEAPON, 0.12f, 0.06f, 0.02f, 0.40f);
    (void)frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.18f) && near(shape.width, 0.08f), "the weapon beside it does not count");
}

/** A bust that leans to one side stands in the middle of a bay that nearly holds it, and by its head in a narrower one. */
static void check_lean(void)
{
    Boxes bust = {0};
    PortraitShape shape;
    add(&bust, TORSO, -0.03f, 0.24f, 0.30f, 0.70f);
    add(&bust, HEAD, 0.0f, 0.06f, 0.18f, 0.30f);
    const PortraitFrame narrow = frame_of(&bust, NARROW, &shape), wide = frame_of(&bust, 2.0f * NARROW, &shape);
    Test_Check(near(shape.left, AXIS - 0.15f) && near(shape.right, AXIS + 0.09f), "the sides of the bust are found");
    Test_Check(near(narrow.x, AXIS), "a bay it is far too wide for stands on the head");
    Test_Check(near(wide.x, AXIS - 0.03f), "a bay that holds it stands on the whole");
    check_always(&shape, wide, 2.0f * NARROW, "and the head stays inside");
}

/** A body with no head of its own takes its upper part for the head. */
static void check_headless(void)
{
    Boxes bust = {0};
    PortraitShape shape;
    add(&bust, TORSO, 0.07f, 0.22f, 0.10f, 0.50f); /* its middle is beside the axis, and it covers the axis */
    add(&bust, HEAD, 0.0f, 0.08f, 0.30f, 0.36f);   /* a mouth low on the body */
    const PortraitFrame frame = frame_of(&bust, NARROW, &shape);
    Test_Check(near(shape.top, 0.10f) && near(shape.chin, 0.10f + 0.38f * 0.40f), "the upper 38 percent are the head");
    check_always(&shape, frame, NARROW, "a body with no head keeps the rules");
}

/** A wide bay moves in on a part of its frame: the whole way when it is open, and as far as it is open before. */
static void check_crop(void)
{
    const float aspect = 2.0f * NARROW;
    const PortraitCrop crop = {0.1f, 0.05f, 0.8f};
    const PortraitFrame whole = {0.5f, 0.4f, 0.3f};
    PortraitFrame frame = whole;
    Test_Check(Portrait_Crop(&frame, &crop, aspect, 1.0f) == MOTECH_OK && near(frame.height, 0.8f * 0.3f), "the part fills the bay");
    const float left = whole.x - 0.5f * whole.height * aspect, top = whole.y - 0.5f * whole.height;
    Test_Check(near(frame.x - 0.5f * frame.height * aspect, left + 0.1f * whole.height * aspect) &&
                   near(frame.y - 0.5f * frame.height, top + 0.05f * whole.height),
               "its corner is the corner of the bay");
    frame = whole;
    Test_Check(Portrait_Crop(&frame, &crop, aspect, 0.0f) == MOTECH_OK && near(frame.x, whole.x) && near(frame.height, whole.height),
               "a bay that is not wide keeps its frame");
    Test_Check(Portrait_Crop(&frame, &crop, aspect, 0.5f) == MOTECH_OK && near(frame.height, 0.9f * 0.3f), "half open is half the way");
    const PortraitCrop bad[] = {{0.1f, 0.0f, 0.0f}, {-0.1f, 0.0f, 0.5f}, {0.6f, 0.0f, 0.5f}, {0.0f, 0.6f, 0.5f}, {NAN, 0.0f, 0.5f}};
    frame = whole;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(Portrait_Crop(&frame, &bad[i], aspect, 1.0f) == MOTECH_ERR_INVALID, "a part outside the bay is refused");
    Test_Check(Portrait_Crop(nullptr, &crop, aspect, 1.0f) == MOTECH_ERR_INVALID && Portrait_Crop(&frame, nullptr, aspect, 1.0f) == MOTECH_ERR_INVALID &&
                   Portrait_Crop(&frame, &crop, 0.0f, 1.0f) == MOTECH_ERR_INVALID && Portrait_Crop(&frame, &crop, aspect, 1.5f) == MOTECH_ERR_INVALID &&
                   Portrait_Crop(&frame, &crop, aspect, NAN) == MOTECH_ERR_INVALID && near(frame.height, whole.height),
               "so is no bay, and a refusal writes nothing");
}

/** Says what is refused, and that a refusal writes nothing. */
static void check_refusals(void)
{
    Boxes bust = {0};
    add(&bust, HEAD, 0.0f, 0.1f, 0.2f, 0.3f);
    PortraitShape shape, kept;
    memset(&shape, 7, sizeof shape);
    memcpy(&kept, &shape, sizeof kept);
    const PortraitPoint *points = bust.points;
    const uint16_t *indices = bust.indices;
    Test_Check(Portrait_Measure(nullptr, 4, indices, 6, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   Portrait_Measure(points, 4, nullptr, 6, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   Portrait_Measure(points, 4, indices, 2, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   Portrait_Measure(points, 3, indices, 6, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   Portrait_Measure(points, 4, indices, 6, NAN, PANEL, &shape) == MOTECH_ERR_INVALID &&
                   Portrait_Measure(points, 4, indices, 6, AXIS, 0.0f, &shape) == MOTECH_ERR_INVALID &&
                   Portrait_Measure(points, 4, indices, 6, AXIS, PANEL, nullptr) == MOTECH_ERR_INVALID,
               "a bust that cannot be read is refused");
    Test_Check(Portrait_Measure(points, 4, indices, 6, 9.0f, PANEL, &shape) == MOTECH_ERR_NOT_FOUND, "nothing near the axis is no bust");
    bust.points[1].bone = PORTRAIT_BONES;
    Test_Check(Portrait_Measure(points, 4, indices, 6, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID, "a bone out of range is refused");
    bust.points[1] = (PortraitPoint){.x = INFINITY, .bone = HEAD};
    Test_Check(Portrait_Measure(points, 4, indices, 6, AXIS, PANEL, &shape) == MOTECH_ERR_INVALID, "a point at no place is refused");
    Test_Check(shape.top == kept.top && shape.width == kept.width, "a refusal writes nothing");

    const PortraitShape good = {.top = 0.1f, .chin = 0.2f, .floor = 0.4f, .middle = AXIS, .width = 0.1f};
    PortraitFrame frame = {7.0f, 7.0f, 7.0f};
    const PortraitShape flat = {.top = 0.1f, .chin = 0.1f, .floor = 0.4f, .middle = AXIS, .width = 0.1f};
    Test_Check(Portrait_Place(&good, 0.0f, &frame) == MOTECH_ERR_INVALID && Portrait_Place(&good, NAN, &frame) == MOTECH_ERR_INVALID &&
                   Portrait_Place(&flat, NARROW, &frame) == MOTECH_ERR_INVALID &&
                   Portrait_Place(nullptr, NARROW, &frame) == MOTECH_ERR_INVALID &&
                   Portrait_Place(&good, NARROW, nullptr) == MOTECH_ERR_INVALID && frame.height == 7.0f,
               "a bay or a bust with no shape is refused");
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
    check_lean();
    check_headless();
    check_crop();
    check_refusals();
    return 0;
}
