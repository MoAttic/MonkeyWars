/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which skin a gib sheet gives to a part, what is wrong with a sheet that does not fit, and the sheets of the base characters. */
#include <math.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "fighter/gib_cast.h"
#include "gib_figure.h"
#include "motech/status.h"
#include "test_check.h"

/* A square tube of three storeys. Every side has corners of its own, as a texture seam makes them. The two lower rings are on the
 * chest and the upper ones on the head, whose skin so begins half a storey over its joint. */
enum { RINGS = 4, SIDES = 4, WALLS = (RINGS - 1) * SIDES, TUBE_VERTICES = WALLS * 4, TUBE_CORNERS = WALLS * 6 };
typedef struct Tube {
    MoTechVec3 places[TUBE_VERTICES];
    uint16_t bones[TUBE_VERTICES];
    uint16_t corners[TUBE_CORNERS];
    GibStand stand;
} Tube;

static void make_tube(Tube *tube) {
    static const float xs[SIDES + 1] = {-1, 1, 1, -1, -1}, zs[SIDES + 1] = {-1, -1, 1, 1, -1};
    static const uint16_t faces[6] = {0, 1, 2, 0, 2, 3};
    for (int w = 0; w < WALLS; ++w) {
        const int ring = w / SIDES, side = w % SIDES;
        for (int c = 0; c < 4; ++c) {
            const int up = ring + (c >= 2), at = side + (c == 1 || c == 2);
            tube->places[w * 4 + c] = motech_vec3(xs[at], (float)up, zs[at]);
            tube->bones[w * 4 + c] = up >= 2;
        }
        for (int i = 0; i < 6; ++i) {
            tube->corners[w * 6 + i] = (uint16_t)(w * 4 + faces[i]);
        }
    }
    tube->stand = (GibStand){tube->places, tube->bones, TUBE_VERTICES, tube->corners, TUBE_CORNERS};
}

/* A sheet whose head is cut at a height. The other parts have no joint. */
static GibSheet head_at(float height) {
    GibSheet sheet = {.owners = {[1] = GIB_HEAD}};
    for (int p = 0; p < GIB_PARTS; ++p) {
        sheet.regions[p] = (GibRegion){{-9, -9, -9}, {9, 9, 9}, {0, height, 0}, {0, 1, 0}};
    }
    return sheet;
}

/* Counts the rings that a label gave whole to the head, and refuses a ring that is torn. */
static int head_rings(const Tube *tube, const GibSheet *sheet) {
    uint8_t parts[TUBE_VERTICES];
    int counts[RINGS] = {0}, rings = 0;
    Test_Check(Pack_GibLabel(&tube->stand, sheet, parts) == MOTECH_OK, "a sound sheet labels a skin");
    for (int v = 0; v < TUBE_VERTICES; ++v) {
        Test_Check(parts[v] == GIB_HEAD || parts[v] == GIB_TORSO, "no part without a joint takes skin");
        counts[(int)tube->places[v].y] += parts[v] == GIB_HEAD;
    }
    for (int r = 0; r < RINGS; ++r) {
        const int whole = r == 0 || r == RINGS - 1 ? 2 * SIDES : 4 * SIDES;
        Test_Check(counts[r] == 0 || counts[r] == whole, "a ring goes one way");
        rings += counts[r] != 0;
    }
    return rings;
}

/* The plane says where the head ends and not the joint its skin is on. */
static void check_plane(void) {
    static Tube tube;
    make_tube(&tube);
    GibSheet sheet = head_at(1.5f);
    Test_Check(head_rings(&tube, &sheet) == 2, "the skin of the head goes with it");
    sheet = head_at(2.5f);
    Test_Check(head_rings(&tube, &sheet) == 1, "skin of its joint under the cut stays on the torso");
    sheet = head_at(0.5f);
    Test_Check(head_rings(&tube, &sheet) == 3, "skin of the chest over the cut goes with the head it hangs on");
    sheet = head_at(1.5f);
    sheet.regions[GIB_HEAD].low.x = 5;
    Test_Check(head_rings(&tube, &sheet) == 0, "skin out of the bounds is no head");
    sheet = head_at(0.5f);
    sheet.owners[1] = GIB_TORSO;
    Test_Check(head_rings(&tube, &sheet) == 0, "nor is skin that hangs on no joint of it");
}

static void expect(const GibStand *stand, const GibSheet *sheet, GibPartName part, GibFault fault, const char *what) {
    GibPartName found = GIB_PARTS;
    GibFault wrong = GIB_SOUND;
    Test_Check(Pack_GibCheck(stand, sheet, &found, &wrong) == MOTECH_OK, "a skin is looked at");
    Test_Check(wrong == fault && (fault == GIB_SOUND || found == part), what);
}

static void check_faults(void) {
    static Tube tube;
    make_tube(&tube);
    GibSheet sheet = head_at(1.5f);
    expect(&tube.stand, &sheet, GIB_LEFT_ARM, GIB_NO_SKIN, "the first part without skin is named");
    sheet = head_at(-1.0f);
    expect(&tube.stand, &sheet, GIB_HEAD, GIB_NO_CUT, "a cut that misses the skin");
    sheet = head_at(0.5f);
    sheet.regions[GIB_HEAD].low.y = 1.5f;
    expect(&tube.stand, &sheet, GIB_HEAD, GIB_PAST_BOUNDS, "skin that goes on past the bounds");
    sheet = head_at(1.5f);
    sheet.owners[0] = GIB_LEFT_ARM;
    sheet.regions[GIB_LEFT_ARM].point.y = 0.5f;
    expect(&tube.stand, &sheet, GIB_LEFT_ARM, GIB_SHARED, "skin of two parts");

    static GibFigure figure;
    static MoTechVec3 places[FIGURE_BONES * FIGURE_CORNERS];
    static uint16_t bones[FIGURE_BONES * FIGURE_CORNERS];
    GibFigure_Make(&figure, 0.0f, 0.0f);
    for (uint32_t v = 0; v < FIGURE_BONES * FIGURE_CORNERS; ++v) {
        bones[v] = (uint16_t)(v / FIGURE_CORNERS);
        places[v] = Pack_GibPlace(figure.standing[bones[v]], figure.vertices[v].position);
    }
    GibStand stand = {places, bones, FIGURE_BONES * FIGURE_CORNERS, figure.indices, FIGURE_BONES * FIGURE_SIDES};
    expect(&stand, &figure.sheet, GIB_TORSO, GIB_SOUND, "the sheet of the figure fits it");
    figure.sheet.regions[GIB_TORSO].high.y = 1.2f;
    expect(&stand, &figure.sheet, GIB_TORSO, GIB_PAST_BOUNDS, "the torso has bounds too");

    uint8_t parts[FIGURE_BONES * FIGURE_CORNERS];
    bones[0] = MOTECH_SKELETON_MAX_JOINTS;
    Test_Check(Pack_GibLabel(&stand, &figure.sheet, parts) == MOTECH_ERR_INVALID, "a joint out of range is refused");
    bones[0] = 0;
    places[0].x = NAN;
    Test_Check(Pack_GibLabel(&stand, &figure.sheet, parts) == MOTECH_ERR_INVALID, "and a place that is no number");
    Test_Check(Pack_GibLabel(nullptr, &figure.sheet, parts) == MOTECH_ERR_INVALID, "and no skin");
}

static bool in_order(MoTechVec3 low, MoTechVec3 high) {
    return low.x < high.x && low.y < high.y && low.z < high.z;
}

/* Every body has a sheet in every costume: bounds, planes of unit length on the right side of it and joints for each part. */
static void check_cast(void) {
    static float standing[GIB_RAPTOR_JOINTS][16];
    GibSheet sheet;
    for (int32_t row = 0; row <= GIB_CAST_BODIES; ++row) {
        const bool raptor = row == GIB_CAST_BODIES;
        GibWho who = {.joints = raptor ? GIB_RAPTOR_JOINTS : GIB_CAST_JOINTS, .body = raptor ? 0 : row};
        for (; who.costume < GIB_COSTUMES; ++who.costume) {
            Test_Check(GibCast_Sheet(&who, &sheet, standing), "a base character has a sheet");
            Test_Check(sheet.skin.texture[0] != '\0', "and a picture for its cuts");
        }
        bool owned[GIB_PARTS] = {false};
        for (uint32_t j = 0; j < who.joints; ++j) {
            owned[sheet.owners[j]] = true;
            const float *m = standing[j];
            const MoTechVec3 x = {m[0], m[1], m[2]}, y = {m[4], m[5], m[6]}, z = {m[8], m[9], m[10]};
            Test_Check(fabsf(motech_vec3_dot(motech_vec3_cross(x, y), z) + 1.0f) < 0.001f, "the game draws a model in its mirror");
        }
        for (int p = 0; p < GIB_PARTS; ++p) {
            const GibRegion *region = &sheet.regions[p];
            Test_Check(owned[p] && in_order(region->low, region->high), "each part has joints and bounds");
            Test_Check(p == GIB_TORSO || fabsf(motech_vec3_length(region->normal) - 1.0f) < 0.001f, "and a cut");
        }
        Test_Check(sheet.regions[GIB_RIGHT_ARM].normal.x > 0 && sheet.regions[GIB_LEFT_ARM].normal.x < 0 &&
                       sheet.regions[GIB_RIGHT_LEG].point.x > 0 && sheet.regions[GIB_LEFT_LEG].point.x < 0,
                   "right is at +x");
        Test_Check(sheet.regions[GIB_HEAD].point.y > sheet.regions[GIB_LEFT_LEG].point.y, "the head over the legs");
    }
}

/* The German cartridge has machines for two bodies, told by their mesh. */
static void check_machines(void) {
    static float standing[GIB_CAST_JOINTS][16];
    static const int32_t bodies[] = {2, 12};
    for (size_t i = 0; i < sizeof bodies / sizeof bodies[0]; ++i) {
        GibSheet woman, machine;
        GibWho who = {.joints = GIB_CAST_JOINTS, .body = bodies[i], .triangles = 402};
        Test_Check(GibCast_Sheet(&who, &woman, standing) && !woman.skin.oil, "a woman is flesh");
        who.triangles = 410;
        Test_Check(GibCast_Sheet(&who, &machine, standing) && machine.skin.oil, "the machine in her place is metal");
        Test_Check(machine.regions[GIB_HEAD].point.y != woman.regions[GIB_HEAD].point.y, "and has a sheet of its own");
    }
}

static GibSkin skin_of(int32_t body, uint32_t costume) {
    static float standing[GIB_CAST_JOINTS][16];
    GibSheet sheet;
    const GibWho who = {.joints = GIB_CAST_JOINTS, .body = body, .costume = costume};
    Test_Check(GibCast_Sheet(&who, &sheet, standing), "a base character has a sheet");
    GibSkin skin;
    Test_Check(GibCast_Skin(&who, &skin) && skin.oil == sheet.skin.oil && !strcmp(skin.texture, sheet.skin.texture),
               "and its skin alone is the same");
    return skin;
}

static void check_skins(void) {
    enum { TUROK = 1, FIREBORN = 5, ELITE_GUARD = 8, BASTILLE = 11 };
    const GibSkin turok = skin_of(TUROK, 0), bastille = skin_of(BASTILLE, 2);
    Test_Check(strcmp(turok.texture, BUILTIN_FLESH_PICTURE) == 0 && !turok.colored && !turok.oil, "flesh takes the blood color");
    Test_Check(strcmp(bastille.texture, BUILTIN_METAL_PICTURE) == 0 && bastille.oil, "a machine is metal and runs with oil");
    Test_Check(!skin_of(ELITE_GUARD, 0).oil && skin_of(ELITE_GUARD, 1).oil && skin_of(ELITE_GUARD, 2).oil, "two costumes are machines");
    const GibSkin fire = skin_of(FIREBORN, 0), ice = skin_of(FIREBORN, 1);
    Test_Check(fire.colored && ice.colored && fire.color[0] > fire.color[2] && ice.color[2] > ice.color[0], "embers and ice");
    Test_Check(!skin_of(FIREBORN, 2).colored, "and flesh again");

    static float standing[GIB_RAPTOR_JOINTS][16];
    GibSheet sheet;
    const GibWho strangers[] = {{.joints = GIB_CAST_JOINTS, .body = GIB_CAST_BODIES},
                                {.joints = GIB_CAST_JOINTS, .body = -1},
                                {.joints = GIB_CAST_JOINTS, .costume = GIB_COSTUMES},
                                {.joints = GIB_RAPTOR_JOINTS, .body = 1},
                                {.joints = 6}};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; ++i) {
        Test_Check(!GibCast_Sheet(&strangers[i], &sheet, standing) && !GibCast_Skin(&strangers[i], &sheet.skin),
                   "nobody else has a sheet");
    }
}

int main(void) {
    check_plane();
    check_faults();
    check_cast();
    check_machines();
    check_skins();
    return 0;
}
