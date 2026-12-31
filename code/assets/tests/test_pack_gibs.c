/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the gib sheet of a pack character (gibs.json, monkeywars.gibs/1) on a figure of six joints that the test writes: the hips and a
 * joint for each part that is cut from them, with one triangle of skin from the hips to each. */
#include "assets/pack_gibs.h"
#include "assets/pack_moves.h"

#include <math.h>
#include <stdarg.h>

#include "assets/builtin_art.h"
#include "pack_fixture.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 0.001f)

enum { JOINTS = 6, CORNERS = 15, MODEL_BYTES = CORNERS * 12 + CORNERS * 8 + CORNERS * 2 + 2 + JOINTS * 64 };

/* In the space of a pack, where the left hand is at +x. Each joint stands where the tip of its triangle is. */
/** Answers for the art in the program, which this test builds without: it carries the three skins of a cut. */
bool Builtin_HasImage(const char *path)
{
    static const char *const cuts[] = {BUILTIN_FLESH_PICTURE, BUILTIN_METAL_PICTURE, BUILTIN_EMBER_PICTURE};
    for (size_t i = 0; i < sizeof cuts / sizeof cuts[0]; ++i)
        if (!strcmp(path, cuts[i])) return true;
    return false;
}

static const char *const NAMES[JOINTS] = {"hips", "head", "hand_l", "hand_r", "foot_l", "foot_r"};
static const float PLACES[JOINTS][3] = {{0, 1, 0}, {0, 1.8f, 0}, {0.7f, 1.2f, 0}, {-0.7f, 1.2f, 0}, {0.2f, 0, 0}, {-0.2f, 0, 0}};

static char root[64];
static const Pack_Character figure = {.pack = "fixture", .id = "figure", .model = "models/fixture/figure.glb"};

/* The parts of the good sheet. */
#define HEAD "{\"part\":\"head\",\"joints\":[\"head\"],\"low\":[-0.3,1.3,-0.3],\"high\":[0.3,2,0.3],\"point\":[0,1.5,0],\"normal\":[0,1,0]}"
#define ARM(side, joint, low, high, x, way)                                                                            \
    "{\"part\":\"" side "\",\"joints\":[\"" joint "\"],\"low\":[" low ",0.8,-0.3],\"high\":[" high ",1.5,0.3],"          \
    "\"point\":[" x ",1.2,0],\"normal\":[" way ",0,0]}"
#define LEG(side, joint, low, high)                                                                                    \
    "{\"part\":\"" side "\",\"joints\":[\"" joint "\"],\"low\":[" low ",-0.1,-0.3],\"high\":[" high ",0.8,0.3],"        \
    "\"point\":[0,0.6,0],\"normal\":[0,-1,0]}"
#define TORSO "{\"part\":\"torso\",\"low\":[-0.5,0.5,-0.5],\"high\":[0.5,1.6,0.5]}"
static const char PARTS[] = HEAD "," ARM("left_arm", "hand_l", "0.2", "0.9", "0.4", "1") "," ARM(
    "right_arm", "hand_r", "-0.9", "-0.2", "-0.4", "-1") "," LEG("left_leg", "foot_l", "0", "0.4") "," LEG("right_leg", "foot_r", "-0.4", "0") "," TORSO;

/* Formats a text that has to fit. */
[[gnu::format(printf, 3, 4)]] static void format_text(char *out, size_t capacity, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out, capacity, format, args);
    va_end(args);
    CHECK(length >= 0 && (size_t)length < capacity);
}

static void write_text(const char *name, const char *text)
{
    char path[128];
    format_text(path, sizeof path, "data/fixture/figure/%s", name);
    fx_write(root, "base", path, text, strlen(text));
}

static void write_rig(void)
{
    static const char *const sockets[] = {"tag_weapon", "tag_muzzle", "tag_head", "tag_chest", "tag_flag"};
    char text[4096];
    int n = snprintf(text, sizeof text,
                     "{\"schema\":\"motech.rig/1\",\"masks\":[{\"name\":\"upper\",\"joints\":[\"head\"]}],\"joints\":[");
    for (int j = 0; j < JOINTS; ++j) {
        const float *hips = PLACES[0], *at = PLACES[j];
        n += snprintf(text + n, sizeof text - (size_t)n,
                      "%s{\"name\":\"%s\",\"parent\":%d,\"position\":[%g,%g,%g],\"rotation\":[0,0,0,1]}", j ? "," : "", NAMES[j],
                      j ? 0 : -1, (double)(at[0] - (j ? hips[0] : 0)), (double)(at[1] - (j ? hips[1] : 0)), (double)at[2]);
    }
    n += snprintf(text + n, sizeof text - (size_t)n, "],\"sockets\":[");
    for (int t = 0; t < 5; ++t)
        n += snprintf(text + n, sizeof text - (size_t)n,
                      "%s{\"name\":\"%s\",\"joint\":\"head\",\"position\":[0,0,0],\"rotation\":[0,0,0,1]}", t ? "," : "", sockets[t]);
    format_text(text + n, sizeof text - (size_t)n, "]}");
    write_text("rig.json", text);
    write_text("ragdoll.json", "{\"schema\":\"motech.ragdoll/1\",\"joints\":[{\"bone\":\"hips\",\"parent\":-1,\"anatomy\":\"root\","
                               "\"mass\":1,\"strength\":0.5}]}");
}

/* One frame, which every move plays. */
static void write_clip(void)
{
    static uint8_t tracks[16 + JOINTS * 28];
    static char json[4096];
    size_t at = 0;
    fx_le32(tracks, &at, 0x4C43544Du); /* MTCL */
    fx_le32(tracks, &at, 1);
    fx_le32(tracks, &at, JOINTS);
    fx_le32(tracks, &at, PACK_MOVE_NAMES);
    for (int j = 0; j < JOINTS; ++j, at += 28) {
        const float key[7] = {PLACES[j][0], PLACES[j][1] - (j ? PLACES[0][1] : 0), PLACES[j][2], 0, 0, 0, 1};
        memcpy(tracks + at, key, sizeof key);
    }
    fx_write(root, "base", "data/fixture/figure/clips.bin", tracks, at);
    format_text(json, sizeof json, "{\"schema\":\"motech.clips/1\",\"tracks\":\"data/fixture/figure/clips.bin\",\"joints\":6,\"clips\":[");
    for (int m = 0; m < PACK_MOVE_NAMES; ++m) {
        const size_t used = strlen(json);
        format_text(json + used, sizeof json - used, "%s{\"name\":\"%s\",\"source_clip\":0,\"frames\":1,\"rate\":30,\"loop\":true,\"offset\":16}",
                    m ? "," : "", Pack_MoveNames[m]);
    }
    const size_t used = strlen(json);
    format_text(json + used, sizeof json - used, "]}");
    write_text("clips.json", json);
}

static void write_skin(void)
{
    static uint8_t bin[MODEL_BYTES], glb[8192];
    static char json[2048];
    const size_t corners_all = CORNERS;
    const size_t of_bones = corners_all * 12, of_indices = of_bones + corners_all * 8, of_bind = of_indices + corners_all * 2 + 2;
    for (int limb = 1; limb < JOINTS; ++limb) {
        const uint16_t part = (uint16_t)limb;
        const size_t first = (size_t)(part - 1) * 3;
        const float corners[3][3] = {{-0.1f, 1, 0}, {0.1f, 1.1f, 0}, {PLACES[part][0], PLACES[part][1], PLACES[part][2]}};
        memcpy(bin + first * 12, corners, sizeof corners);
        memcpy(bin + of_bones + (first + 2) * 8, &part, sizeof part); /* the two others stay on the hips */
        for (uint16_t k = 0; k < 3; ++k) {
            const uint16_t index = (uint16_t)(first + k);
            memcpy(bin + of_indices + (first + k) * 2, &index, sizeof index);
        }
    }
    for (size_t j = 0; j < JOINTS; ++j) {
        const float bind[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -PLACES[j][0], -PLACES[j][1], -PLACES[j][2], 1};
        memcpy(bin + of_bind + j * 64, bind, sizeof bind);
    }
    format_text(json, sizeof json,
                   "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":%d}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":%zu},"
                   "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%d},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%d},"
                   "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%d}],\"accessors\":["
                   "{\"bufferView\":0,\"componentType\":5126,\"count\":%d,\"type\":\"VEC3\"},"
                   "{\"bufferView\":1,\"componentType\":5123,\"count\":%d,\"type\":\"VEC4\"},"
                   "{\"bufferView\":2,\"componentType\":5123,\"count\":%d,\"type\":\"SCALAR\"},"
                   "{\"bufferView\":3,\"componentType\":5126,\"count\":%d,\"type\":\"MAT4\"}],"
                   "\"skins\":[{\"joints\":[0,1,2,3,4,5],\"inverseBindMatrices\":3}],\"materials\":[{\"extras\":{\"prim\":[255,255,255,255],\"env\":[0,0,0,255]}}],\"meshes\":[{\"primitives\":["
                   "{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1},\"indices\":2,\"material\":0,\"extras\":{\"bone\":0}}]}]}",
                   MODEL_BYTES, of_bones, of_bones, CORNERS * 8, of_indices, CORNERS * 2, of_bind, JOINTS * 64, CORNERS, CORNERS,
                   CORNERS, JOINTS);
    fx_write(root, "base", figure.model, glb, fx_glb(glb, json, bin, sizeof bin));
}

/* The schema that the sheet of the next load carries. */
static const char *sheet_schema = "monkeywars.gibs/1";

/* Loads the figure with a sheet of some parts and what else its document holds. */
static int load(const char *parts, const char *more, Pack_Fighter *out, char *why, size_t capacity)
{
    static char text[4096];
    format_text(text, sizeof text, "{\"schema\":\"%s\",\"parts\":[%s]%s}", sheet_schema, parts, more);
    write_text("gibs.json", text);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    const int status = Pack_FighterLoad(vfs, &figure, out, why, capacity);
    motech_vfs_destroy(vfs);
    return status;
}

static void check_good(void)
{
    Pack_Fighter f;
    char why[256] = "";
    const int status = load(PARTS, "", &f, why, sizeof why);
    if (status != MOTECH_OK || !f.gibs) {
        (void)fprintf(stderr, "the good sheet: %d %s\n", status, why);
        ++failures;
        return;
    }
    const GibSheet *sheet = f.gibs;
    CHECK(sheet->owners[0] == GIB_TORSO && sheet->owners[1] == GIB_HEAD && sheet->owners[2] == GIB_LEFT_ARM && sheet->owners[5] == GIB_RIGHT_LEG);
    /* The game is the mirror of the pack in x, so the left hand is at -x there. */
    const GibRegion *left = &sheet->regions[GIB_LEFT_ARM];
    CHECK(NEAR(left->low.x, -0.9f) && NEAR(left->high.x, -0.2f) && NEAR(left->point.x, -0.4f) && NEAR(left->normal.x, -1));
    CHECK(!strcmp(sheet->skin.texture, BUILTIN_FLESH_PICTURE) && !sheet->skin.colored && !sheet->skin.oil);
    float stance[JOINTS][16];
    Pack_GibStance(&f, &f.model, stance);
    const MoTechVec3 hand = Pack_GibPlace(stance[2], f.model.vertices[5].position);
    CHECK(NEAR(hand.x, -0.7f) && NEAR(hand.y, 1.2f)); /* the clip stands as the rig does, so the skin is where it is */
    Pack_FighterFree(&f);

    CHECK(load(PARTS, ",\"skin\":{\"texture\":\"" BUILTIN_METAL_PICTURE "\",\"color\":[0.1,0.2,0.3],\"oil\":true}", &f, why, sizeof why) == MOTECH_OK);
    CHECK(f.gibs && !strcmp(f.gibs->skin.texture, BUILTIN_METAL_PICTURE) && f.gibs->skin.colored && NEAR(f.gibs->skin.color[2], 0.3f) &&
          f.gibs->skin.oil);
    Pack_FighterFree(&f);
    fx_write(root, "base", "textures/fixture/cut.png", "x", 1);
    CHECK(load(PARTS, ",\"skin\":{\"texture\":\"textures/fixture/cut.png\"}", &f, why, sizeof why) == MOTECH_OK);
    CHECK(f.gibs && !strcmp(f.gibs->skin.texture, "textures/fixture/cut.png") && !f.gibs->skin.colored);
    Pack_FighterFree(&f);
}

/* The good parts with one text changed. */
static const char *edited(const char *from, const char *into)
{
    static char text[4096];
    const char *hit = strstr(PARTS, from);
    CHECK(hit);
    if (hit) format_text(text, sizeof text, "%.*s%s%s", (int)(hit - PARTS), PARTS, into, hit + strlen(from));
    return text;
}

static void refused(const char *parts, const char *more, const char *reason)
{
    Pack_Fighter f;
    char why[256] = "";
    if (load(parts, more, &f, why, sizeof why) == MOTECH_OK || !strstr(why, reason) || !strstr(why, "gibs.json") || f.gibs) {
        (void)fprintf(stderr, "wanted \"%s\", got \"%s\"\n", reason, why);
        ++failures;
    }
    Pack_FighterFree(&f);
}

static void check_refusals(void)
{
    refused(HEAD, "", "torso is missing");
    refused(edited("left_arm", "tail"), "", "is none of a body");
    refused(edited("left_arm", "right_arm"), "", "right_arm stands twice");
    refused(edited("\"joints\":[\"head\"],", ""), "", "head is malformed");
    refused(edited("[\"head\"]", "[]"), "", "head names no joints");
    refused(edited("[\"head\"]", "[\"horn\"]"), "", "head names no joint at 0");
    refused(edited("[\"head\"]", "[\"head\",\"hand_l\"]"), "", "joint hand_l belongs to two parts");
    refused(edited("[-0.3,1.3,-0.3]", "[0.3,1.3,-0.3]"), "", "the bounds of head hold nothing");
    refused(edited("[0,1,0]", "[0,2,0]"), "", "the cut of head is no plane");
    refused(edited("[0,1.5,0]", "[0,1.9,0]"), "", "head has no skin of its joints");
    refused(edited("[0,1.5,0]", "[0,1.05,0]"), "", "head has skin past its bounds");
    refused(edited("[0.5,1.6,0.5]", "[0.5,1.05,0.5]"), "", "torso has skin past its bounds");
    refused(PARTS, ",\"skins\":{}", "not a monkeywars.gibs/1 document");
    refused(PARTS, ",\"skin\":{\"glow\":1}", "and no other");
    sheet_schema = "motech.gibs/1";
    refused(PARTS, "", "is motech.gibs/1 and the game reads monkeywars.gibs/1");
    sheet_schema = "monkeywars.gibs/1";
    refused(PARTS, ",\"skin\":{\"texture\":\"textures/none.png\"}", "the texture of the skin is not there");
    refused(PARTS, ",\"skin\":{\"color\":[0,0,2]}", "the color of the skin");
    refused(PARTS, ",\"skin\":{\"oil\":1}", "the oil of the skin");
}

int main(void)
{
    fx_tree(root, sizeof root);
    write_rig();
    write_clip();
    write_skin();
    check_good();
    check_refusals();
    fx_drop(root);
    return failures ? 1 : 0;
}
