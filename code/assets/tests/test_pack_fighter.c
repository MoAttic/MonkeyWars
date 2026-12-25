/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the reader of a pack character (assets/pack_fighter.h) on the three joints of one that the test writes. */
#include "assets/pack_fighter.h"

#include <math.h>

#include "assets/pack_cast.h"
#include "pack_fixture.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 0.001f)
#define EDITED(name, from, into) ((Change){.file = (name), .find = (from), .put = (into)})
#define TURN "\"rotation\":[0,0,0,1]"
#define JOINT(name, parent, at) "{\"name\":\"" name "\",\"parent\":" parent ",\"position\":[" at "]," TURN "}"
#define TAG(tag, joint) "{\"tag\":\"" tag "\",\"joint\":\"" joint "\",\"position\":[0,0,0]," TURN "}"
#define BONE(name, parent, kind, half)                                                                              \
    "{\"bone\":\"" name "\",\"parent\":" parent ",\"kind\":\"" kind "\",\"radius\":0.1,\"half_length\":" half       \
    ",\"mass\":1,\"swing\":0.8,\"twist_min\":-0.4,\"twist_max\":0.4,\"strength\":0.5}"

static const char RIG[] = "{\"schema\":\"motech.rig/1\",\"joints\":[" JOINT("hips", "-1", "0,1,0") "," JOINT(
    "spine", "0", "0,0.5,0") "," JOINT("head", "1", "0.5,0,0") "],\"tags\":[" TAG("tag_weapon", "head") ","
    TAG("tag_muzzle", "head") "," TAG("tag_head", "head") "," TAG("tag_chest", "spine") "," TAG("tag_flag", "spine")
    "],\"upper\":[\"spine\",\"head\"],\"lower\":[\"hips\"]}";
static const char DOLL[] = "{\"schema\":\"motech.ragdoll/1\",\"joints\":[" BONE("hips", "-1", "ball", "0.15") ","
    BONE("spine", "0", "hinge", "0.15") "," BONE("head", "1", "hinge", "0") "]}";
static const char MODEL[] =
    "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":312}],"
    "\"bufferViews\":[{\"buffer\":0,\"byteLength\":60},{\"buffer\":0,\"byteOffset\":60,\"byteLength\":40},"
    "{\"buffer\":0,\"byteOffset\":100,\"byteLength\":18},{\"buffer\":0,\"byteOffset\":120,\"byteLength\":192}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":5,\"type\":\"VEC3\"},"
    "{\"bufferView\":1,\"componentType\":5123,\"count\":5,\"type\":\"VEC4\"},"
    "{\"bufferView\":2,\"componentType\":5123,\"count\":9,\"type\":\"SCALAR\"},"
    "{\"bufferView\":3,\"componentType\":5126,\"count\":3,\"type\":\"MAT4\"}],"
    "\"skins\":[{\"joints\":[0,1,2],\"inverseBindMatrices\":3}],"
    "\"materials\":[{\"extras\":{\"prim\":[255,255,255,255],\"env\":[0,0,0,255]}}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1},\"indices\":2,\"material\":0,"
    "\"extras\":{\"bone\":2}}]}]}";

static const char *const CLIPS[PACK_CLIP_COUNT] = {
    "portrait",  "idle_breath",  "run",   "run_back", "strafe_left", "strafe_right", "jump", "climb",
    "swim_idle", "swim_forward", "shoot", "pain",     "death"};

/* What one case changes in the good files. */
typedef struct {
    const char *file, *find, *put; /* one text of one JSON file */
    size_t cut;                    /* bytes taken from the end of the tracks */
    bool stretched;                /* the first turn of the tracks is not of unit length */
} Change;

static char root[64];
static Pack_Character scout = {.pack = "fixture", .id = "scout", .model = "models/fixture/scout.glb"};
static Pack_Additive taken;
static size_t taken_count;

size_t Pack_AdditiveCount(void)
{
    return taken_count;
}

const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index < taken_count ? &taken : nullptr;
}

static void write_text(const char *path, const char *name, const char *text, const Change *change)
{
    static char edited[8192];
    const char *hit = change->file && !strcmp(change->file, name) ? strstr(text, change->find) : nullptr;
    CHECK(hit || !change->file || strcmp(change->file, name) != 0);
    if (hit) {
        (void)snprintf(edited, sizeof edited, "%.*s%s%s", (int)(hit - text), text, change->put, hit + strlen(change->find));
        text = edited;
    }
    fx_write(root, "base", path, text, strlen(text));
}

/* clips.bin and clips.json: two frames each, three for run, in which the hips drift 1 metre a frame along x. */
static void write_clips(const Change *change)
{
    static const float at[3][3] = {{0, 1, 0}, {0, 0.5f, 0}, {0.5f, 0, 0}};
    static uint8_t tracks[4096];
    static char json[4096];
    size_t size = 16, head = 0;
    fx_le32(tracks, &head, 0x4C43544Du); /* MTCL */
    fx_le32(tracks, &head, 1);
    fx_le32(tracks, &head, 3);
    fx_le32(tracks, &head, PACK_CLIP_COUNT);
    int n = snprintf(json, sizeof json,
                     "{\"schema\":\"motech.clips/1\",\"tracks\":\"data/fixture/scout/clips.bin\",\"joints\":3,"
                     "\"clips\":[");
    for (int c = 0; c < PACK_CLIP_COUNT; ++c) {
        const int frames = c == PACK_CLIP_RUN ? 3 : 2;
        n += snprintf(json + n, sizeof json - (size_t)n,
                      "%s{\"name\":\"%s\",\"source_clip\":0,\"frames\":%d,\"rate\":30,\"loop\":%s,\"offset\":%zu}",
                      c ? "," : "", CLIPS[c], frames, c == PACK_CLIP_RUN ? "true" : "false", size);
        for (int f = 0; f < frames; ++f)
            for (int j = 0; j < 3; ++j) {
                float key[7] = {at[j][0], at[j][1], at[j][2], 0, 0, 0, 1};
                if (j == 0 && (c == PACK_CLIP_RUN || c == PACK_CLIP_DEATH)) key[0] += (float)f;
                memcpy(tracks + size, key, sizeof key);
                size += sizeof key;
            }
    }
    (void)snprintf(json + n, sizeof json - (size_t)n, "]}");
    const float off = 1.01f;
    if (change->stretched) memcpy(tracks + 16 + sizeof(float[6]), &off, sizeof off);
    fx_write(root, "base", "data/fixture/scout/clips.bin", tracks, size - change->cut);
    write_text("data/fixture/scout/clips.json", "clips", json, change);
}

static void write_model(const Change *change)
{
    static const float positions[15] = {0, 1, 0, 0, 1.5f, 0, 0.4f, 1.5f, 0, 0.6f, 1.5f, 0, 0.5f, 1.9f, 0};
    static const uint16_t joints[20] = {0, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0};
    static const uint16_t indices[9] = {2, 3, 4, 0, 1, 2, 0, 1, 3};
    uint8_t bin[312] = {0};
    static uint8_t glb[4096];
    memcpy(bin, positions, sizeof positions);
    memcpy(bin + 60, joints, sizeof joints);
    memcpy(bin + 100, indices, sizeof indices);
    for (size_t j = 0; j < 3; ++j)
        for (size_t i = 0; i < 4; ++i) {
            const float one = 1.0f;
            memcpy(bin + 120 + j * 64 + i * 20, &one, sizeof one);
        }
    static char json[2048];
    (void)snprintf(json, sizeof json, "%s", MODEL);
    const char *hit = change->file && !strcmp(change->file, "model") ? strstr(json, change->find) : nullptr;
    if (hit) memcpy(json + (hit - json), change->put, strlen(change->put));
    fx_write(root, "base", scout.model, glb, fx_glb(glb, json, bin, sizeof bin));
}

/* Writes the files with one change and loads them. */
static int load(Change change, Pack_Fighter *out, char *why, size_t capacity)
{
    write_text("data/fixture/scout/rig.json", "rig", RIG, &change);
    write_text("data/fixture/scout/ragdoll.json", "doll", DOLL, &change);
    write_clips(&change);
    write_model(&change);
    MoTechVfs *vfs = fx_mount(root, nullptr);
    const int status = Pack_FighterLoad(vfs, &scout, out, why, capacity);
    motech_vfs_destroy(vfs);
    return status;
}

static void refused(Change change, const char *reason)
{
    Pack_Fighter out;
    char why[256] = "";
    const int status = load(change, &out, why, sizeof why);
    if (status == MOTECH_OK || !strstr(why, reason) || out.storage) {
        (void)fprintf(stderr, "wanted \"%s\", got %d \"%s\"\n", reason, status, why);
        ++failures;
    }
    Pack_FighterFree(&out);
}

static void check_good(void)
{
    Pack_Fighter f;
    char why[256] = "";
    CHECK(load((Change){0}, &f, why, sizeof why) == MOTECH_OK);
    if (f.joint_count != 3) {
        (void)fprintf(stderr, "%s\n", why);
        ++failures;
        return;
    }
    CHECK(!strcmp(f.joints[2].name, "head") && f.joints[2].parent == 1 && NEAR(f.joints[1].rest.position.y, 0.5f));
    CHECK(NEAR(f.bind[2].position.x, 0.5f) && NEAR(f.bind[2].position.y, 1.5f));
    CHECK(f.upper[0] == 0.0f && f.upper[1] == 1.0f && f.upper[2] == 1.0f);
    CHECK(f.tags[PACK_TAG_WEAPON].joint == 2 && f.tags[PACK_TAG_FLAG].joint == 1);
    CHECK(f.clips[PACK_CLIP_RUN].frames == 3 && f.clips[PACK_CLIP_RUN].loop && !f.clips[PACK_CLIP_DEATH].loop);
    CHECK(NEAR(f.clips[PACK_CLIP_RUN].keys[3][0], 0) && NEAR(f.clips[PACK_CLIP_RUN].keys[6][0], 0));
    CHECK(NEAR(f.clips[PACK_CLIP_DEATH].keys[3][0], 1)); /* a fall keeps its way */
    CHECK(f.bone_count == 3 && f.bones[1].parent == 0 && f.bones[1].kind == MOTECH_JOINT_HINGE);
    CHECK(NEAR(f.bones[0].end.y, 0.5f) && NEAR(f.bones[1].end.x, 0.5f) && NEAR(f.bones[2].end.y, 0.2f));
    CHECK(NEAR(f.bones[0].hinge.x, 1) && NEAR(f.bones[1].hinge.z, -1) && NEAR(f.bones[2].hinge.z, 1));
    CHECK(f.model.bone_count == 3 && f.model.vertex_count == 5);
    Pack_FighterFree(&f);
}

int main(void)
{
    fx_tree(root, sizeof root);
    check_good();
    refused(EDITED("rig", "\"schema\"", "\"extra\":1,\"schema\""), "rig.json: not a motech.rig/1");
    refused(EDITED("rig", "\"parent\":0", "\"parent\":2"), "comes before its parent");
    refused(EDITED("rig", "tag_muzzle", "tag_weapon"), "tag_weapon stands twice");
    refused(EDITED("clips", "\"death\"", "\"pain\""), "clip pain stands twice");
    refused(EDITED("clips", "\"climb\"", "\"crouch\""), "crouch is no clip of a fighter");
    refused(EDITED("clips", "\"joints\":3", "\"joints\":2"), "2 joints where the rig has 3");
    refused((Change){.cut = 4}, "clip death has keys past the file");
    {
        /* A source move with only a number is read over, and the move that lacks then takes the first row. */
        Pack_Fighter out;
        char why[256] = "";
        CHECK(load(EDITED("clips", "\"climb\"", "\"move-0007\""), &out, why, sizeof why) == MOTECH_OK);
        CHECK(out.clips[PACK_CLIP_CLIMB].frames == out.clips[PACK_CLIP_PORTRAIT].frames &&
              out.clips[PACK_CLIP_CLIMB].loop == out.clips[PACK_CLIP_PORTRAIT].loop);
        Pack_FighterFree(&out);
    }
    refused((Change){.stretched = true}, "turn off unit length");
    refused(EDITED("model", "[0,1,2]", "[0,1]  "), "not a readable model");
    refused(EDITED("doll", "\"hips\"", "\"a_bone_name_of_thirty_two_bytes_\""), "bytes or more");
    refused(EDITED("doll", "\"parent\":0", "\"parent\":-1"), "two roots");
    refused(EDITED("doll", "\"half_length\":0.15", "\"half_length\":0.152"), "half_length of hips");

    MoTechVfs *vfs = fx_mount(root, nullptr);
    char why[256] = "";
    Pack_Fighter f;
    CHECK(load((Change){0}, &f, why, sizeof why) == MOTECH_OK);
    Pack_FighterFree(&f);
    Pack_Additive pack = {.id = "fixture", .characters = &scout, .character_count = 1};
    CHECK(Pack_FighterCheck(vfs, &pack, why, sizeof why));
    taken = (Pack_Additive){.id = "spare", .character_count = PACK_CAST_MAX};
    taken_count = 1;
    CHECK(!Pack_FighterCheck(vfs, &pack, why, sizeof why) && strstr(why, "character scout") && strstr(why, "past 123"));
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return failures ? 1 : 0;
}
