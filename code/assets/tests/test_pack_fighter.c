/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the reader of a pack character (assets/pack_fighter.h) on the three joints of one that the test writes. */
#include "assets/builtin_art.h"
#include "assets/pack_fighter.h"

#include <math.h>

#include "pack_fixture.h"
#include "qcommon/com_format.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 0.001f)
#define EDITED(name, from, into) ((Change){.file = (name), .find = (from), .put = (into)})
#define TURN "\"rotation\":[0,0,0,1]"
#define JOINT(name, parent, at) "{\"name\":\"" name "\",\"parent\":" parent ",\"position\":[" at "]," TURN "}"
#define SOCKET(name, joint) "{\"name\":\"" name "\",\"joint\":\"" joint "\",\"position\":[0,0,0]," TURN "}"
#define BONE(name, parent, anatomy)                                                                                    \
    "{\"bone\":\"" name "\",\"parent\":" parent ",\"anatomy\":\"" anatomy "\",\"mass\":1,\"strength\":0.5}"

/** Answers for the art in the program, which this test builds without and never asks for. */
bool Builtin_HasImage(const char *path)
{
    (void)path;
    return false;
}

static const char RIG[] = "{\"schema\":\"motech.rig/1\",\"joints\":[" JOINT("hips", "-1", "0,1,0") "," JOINT(
    "spine", "0", "0,0.5,0") "," JOINT("head", "1", "0.5,0,0") "],\"sockets\":["
    "{\"name\":\"tag_weapon\",\"joint\":\"head\",\"position\":[0.1,0.2,0.3],\"rotation\":[0.5,0.5,0.5,0.5]},"
    SOCKET("tag_muzzle", "head") "," SOCKET("tag_head", "head") "," SOCKET("tag_chest", "spine") ","
    SOCKET("tag_flag", "spine") "],\"masks\":[{\"name\":\"upper\",\"joints\":[\"spine\",\"head\"]}]}";
static const char DOLL[] = "{\"schema\":\"motech.ragdoll/1\",\"joints\":[" BONE("hips", "-1", "root") ","
    BONE("spine", "0", "spine") "," BONE("head", "1", "neck") "]}";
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
    "swim_idle", "swim_forward", "shoot", "swing",    "stab",        "throw",        "pain", "death"};

/* What one case changes in the good files. */
typedef struct {
    const char *file, *find, *put; /* one text of one JSON file */
    size_t cut;                    /* bytes taken from the end of the tracks */
    bool stretched;                /* the first turn of the tracks is not of unit length */
    bool shifted;                  /* the head of the preview model is bound elsewhere */
} Change;

static char root[64];
static Pack_Character scout = {.pack = "fixture", .id = "scout", .model = "models/fixture/scout.glb"};
static void write_text(const char *path, const char *name, const char *text, const Change *change)
{
    static char edited[8192];
    const char *hit = change->file && !strcmp(change->file, name) ? strstr(text, change->find) : nullptr;
    CHECK(hit || !change->file || strcmp(change->file, name) != 0);
    if (hit) {
        Com_Text(edited, sizeof edited, "%.*s%s%s", (int)(hit - text), text, change->put, hit + strlen(change->find));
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
                if (j == 0 && c == PACK_CLIP_RUN_BACK) key[2] += 2.0f - (float)f; /* a run played backwards */
                memcpy(tracks + size, key, sizeof key);
                size += sizeof key;
            }
    }
    Com_Text(json + n, sizeof json - (size_t)n, "]}");
    const float off = 1.01f;
    if (change->stretched) memcpy(tracks + 16 + sizeof(float[6]), &off, sizeof off);
    fx_write(root, "base", "data/fixture/scout/clips.bin", tracks, size - change->cut);
    write_text("data/fixture/scout/clips.json", "clips", json, change);
}

/* The document of a preview: one clip of three frames, in which the hips stand at 2 metres. */
static void write_show(const Change *change)
{
    static const float at[3][3] = {{0, 2, 0}, {0, 0.5f, 0}, {0.5f, 0, 0}};
    uint8_t tracks[16 + 3 * 3 * sizeof(float[7])];
    size_t head = 0, size = 16;
    fx_le32(tracks, &head, 0x4C43544Du);
    fx_le32(tracks, &head, 1);
    fx_le32(tracks, &head, 3);
    fx_le32(tracks, &head, 1);
    for (int row = 0; row < 9; ++row) {
        const float *place = at[row % 3];
        const float key[7] = {place[0], place[1], place[2], 0, 0, 0, 1};
        memcpy(tracks + size, key, sizeof key);
        size += sizeof key;
    }
    fx_write(root, "base", "data/fixture/scout/show.bin", tracks, size);
    write_text("data/fixture/scout/show.json", "show",
               "{\"schema\":\"motech.clips/1\",\"tracks\":\"data/fixture/scout/show.bin\",\"joints\":3,\"clips\":["
               "{\"name\":\"portrait\",\"source_clip\":0,\"frames\":3,\"rate\":30,\"loop\":true,\"offset\":16}]}",
               change);
}

/* A model under a name that a change may give, whose crown is top metres high. */
static void write_model(const char *path, const char *name, float top, const Change *change)
{
    const float positions[15] = {0, 1, 0, 0, 1.5f, 0, 0.4f, 1.5f, 0, 0.6f, 1.5f, 0, 0.5f, top, 0};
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
    /* the inverse bind matrix of the head moves it back in x */
    const float aside = change->shifted && !strcmp(name, "high") ? -0.7f : -0.5f;
    memcpy(bin + 296, &aside, sizeof aside); /* element 12 of the third matrix */
    static char json[2048];
    Com_Text(json, sizeof json, "%s", MODEL);
    const char *hit = change->file && !strcmp(change->file, name) ? strstr(json, change->find) : nullptr;
    if (hit) memcpy(json + (hit - json), change->put, strlen(change->put));
    fx_write(root, "base", path, glb, fx_glb(glb, json, bin, sizeof bin));
}

/* Writes the files with one change and loads them. */
static int load(Change change, Pack_Fighter *out, char *why, size_t capacity)
{
    write_text("data/fixture/scout/rig.json", "rig", RIG, &change);
    write_text("data/fixture/scout/ragdoll.json", "doll", DOLL, &change);
    write_clips(&change);
    write_show(&change);
    write_model(scout.model, "model", 1.9f, &change);
    write_model("models/fixture/scout_high.glb", "high", 2.5f, &change);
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

/* How far the skin of a fighter stands out of the boxes that carry it, in metres. 0 or less keeps all of it inside. */
static float skin_outside(const Pack_Fighter *f)
{
    uint32_t carriers[MOTECH_SKELETON_MAX_JOINTS];
    Pack_FighterCarriers(f, carriers);
    float most = -INFINITY;
    for (uint32_t v = 0; v < f->model.vertex_count; ++v) {
        const Pack_DollBone *bone = &f->bones[carriers[f->model.vertex_bones[v]]];
        const MoTechPose *joint = &f->bind[bone->joint];
        const float *at = f->model.vertices[v].position;
        const MoTechVec3 local = motech_quat_rotate(motech_quat_inverse(joint->rotation),
                                                    motech_vec3_sub(motech_vec3(at[0], at[1], at[2]), joint->position));
        const MoTechVec3 in_box = motech_quat_rotate(motech_quat_inverse(bone->box.rotation),
                                                     motech_vec3_sub(local, bone->box.position));
        most = fmaxf(most, fmaxf(fabsf(in_box.x) - bone->half.x,
                                 fmaxf(fabsf(in_box.y) - bone->half.y, fabsf(in_box.z) - bone->half.z)));
    }
    return most;
}

/* Loads fighters of real packs, unpacked to <root>/base, and says whether their boxes hold all of their skin. */
static int check_real(int count, char **names, const char *folder)
{
    MoTechVfs *vfs = fx_mount(folder, nullptr);
    for (int i = 0; i + 1 < count; i += 2) {
        Pack_Character character = {0};
        const int pack = snprintf(character.pack, sizeof character.pack, "%s", names[i]);
        const int id = snprintf(character.id, sizeof character.id, "%s", names[i + 1]);
        const int model = snprintf(character.model, sizeof character.model, "models/%s/%s.glb", names[i], names[i + 1]);
        CHECK(pack > 0 && pack < (int)sizeof character.pack && id > 0 && id < (int)sizeof character.id &&
              model > 0 && model < (int)sizeof character.model);
        Pack_Fighter f;
        char why[256] = "";
        if (Pack_FighterLoad(vfs, &character, &f, why, sizeof why) != MOTECH_OK) {
            (void)fprintf(stderr, "%s\n", why);
            ++failures;
            continue;
        }
        const float out = skin_outside(&f);
        (void)printf("%s %s: %u corners in %u boxes, the farthest one stands %.4f m out\n", names[i], names[i + 1],
                     (unsigned)f.model.vertex_count, (unsigned)f.bone_count, (double)out);
        CHECK(out < 0.0005f);
        Pack_FighterFree(&f);
    }
    motech_vfs_destroy(vfs);
    return failures ? 1 : 0;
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
    /* The game is the mirror of the pack in x. */
    CHECK(NEAR(f.bind[2].position.x, -0.5f) && NEAR(f.bind[2].position.y, 1.5f));
    const Pack_Tag *gun = &f.tags[PACK_TAG_WEAPON];
    CHECK(NEAR(gun->position.x, -0.1f) && NEAR(gun->position.y, 0.2f) && NEAR(gun->position.z, 0.3f));
    CHECK(NEAR(gun->rotation.x, 0.5f) && NEAR(gun->rotation.y, -0.5f) && NEAR(gun->rotation.z, -0.5f) &&
          NEAR(gun->rotation.w, 0.5f));
    CHECK(NEAR(f.model.vertices[2].position[0], -0.4f) && NEAR(f.model.bind[2][12], 0.5f) && NEAR(f.model.bind[2][0], 1));
    CHECK(f.model.indices[0] == 2 && f.model.indices[1] == 4 && f.model.indices[2] == 3); /* the face keeps its front */
    CHECK(f.bones[0].anatomy == 0 && f.bones[1].anatomy == MOTECH_ANATOMY_SPINE && f.bones[2].anatomy == MOTECH_ANATOMY_NECK);
    CHECK(NEAR(f.stance[2].position.x, -0.5f) && NEAR(f.stance[2].position.y, 1.5f)); /* the places of the rig, mirrored */
    CHECK(f.upper[0] == 0.0f && f.upper[1] == 1.0f && f.upper[2] == 1.0f);
    CHECK(f.tags[PACK_TAG_WEAPON].joint == 2 && f.tags[PACK_TAG_FLAG].joint == 1);
    CHECK(f.clips[PACK_CLIP_RUN].frames == 3 && f.clips[PACK_CLIP_RUN].loop && !f.clips[PACK_CLIP_DEATH].loop);
    CHECK(NEAR(f.clips[PACK_CLIP_RUN].keys[3][0], 0) && NEAR(f.clips[PACK_CLIP_RUN].keys[6][0], 0));
    CHECK(NEAR(f.clips[PACK_CLIP_RUN_BACK].keys[0][2], 0) && NEAR(f.clips[PACK_CLIP_RUN_BACK].keys[3][2], 0));
    CHECK(NEAR(f.clips[PACK_CLIP_DEATH].keys[3][0], -1)); /* a fall keeps its way */
    CHECK(f.bone_count == 3 && f.bones[1].parent == 0);
    CHECK(NEAR(f.bones[0].end.y, 0.5f) && NEAR(f.bones[1].end.x, -0.5f) && NEAR(f.bones[2].end.y, 0.2f));
    CHECK(f.model.bone_count == 3 && f.model.vertex_count == 5);
    CHECK(NEAR(f.bones[0].box.position.y, 0.25f) && NEAR(f.bones[0].half.y, 0.25f) && NEAR(f.bones[0].half.x, 0.02f));
    CHECK(NEAR(f.bones[1].box.position.x, -0.25f) && NEAR(f.bones[1].half.y, 0.25f));
    /* The head is flat and its box has a least side, so a box turned a little about the bone is the smallest one. */
    const MoTechVec3 head = f.bones[2].half;
    const float width = fmaxf(head.x, head.z);
    CHECK(NEAR(f.bones[2].box.position.y, 0.2f) && NEAR(head.y, 0.2f) && width > 0.095f && width < 0.101f &&
          NEAR(fminf(head.x, head.z), 0.02f));
    CHECK(skin_outside(&f) < 0.0005f);
    CHECK(!f.gibs); /* it has no gibs.json, so it never comes apart */
    Pack_FighterFree(&f);
}

/* Names the files of the preview of the scout. An empty path leaves one out. */
static void show(const char *model, const char *clips)
{
    Com_Text(scout.preview_model, sizeof scout.preview_model, "%s", model);
    Com_Text(scout.preview_clips, sizeof scout.preview_clips, "%s", clips);
}

/* What a bay shows: the model and the portrait of the matches, until the character names others for it. */
static void check_preview(void)
{
    static const char HIGH[] = "models/fixture/scout_high.glb", SHOW[] = "data/fixture/scout/show.json";
    static const struct {
        const char *model, *clips;
        uint32_t vertices, frames;
        float hips;
    } rows[] = {{"", "", 0, 2, 1}, {HIGH, "", 5, 2, 1}, {HIGH, SHOW, 5, 3, 2}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        Pack_Fighter f;
        char why[256] = "";
        show(rows[i].model, rows[i].clips);
        CHECK(load((Change){0}, &f, why, sizeof why) == MOTECH_OK);
        CHECK(f.preview_model.vertex_count == rows[i].vertices);
        if (rows[i].vertices && f.preview_model.vertex_count == rows[i].vertices) {
            CHECK(NEAR(f.preview_model.vertices[4].position[1], 2.5f) && NEAR(f.preview_model.vertices[2].position[0], -0.4f));
        }
        if (f.storage) {
            const Pack_Clip *portrait = &f.clips[PACK_CLIP_PORTRAIT];
            CHECK(portrait->frames == rows[i].frames && NEAR(portrait->keys[0][1], rows[i].hips));
            /* the matches keep their model, their clips and their rest */
            CHECK(f.model.vertex_count == 5 && NEAR(f.model.vertices[4].position[1], 1.9f));
            CHECK(f.clips[PACK_CLIP_IDLE_BREATH].frames == 2 && NEAR(f.clips[PACK_CLIP_IDLE_BREATH].keys[0][1], 1));
            CHECK(f.clips[PACK_CLIP_RUN].frames == 3 && NEAR(f.bind[0].position.y, 1) && NEAR(f.bones[2].end.y, 0.2f));
        } else {
            (void)fprintf(stderr, "%s\n", why);
            ++failures;
        }
        Pack_FighterFree(&f);
        CHECK(!f.preview_model.vertices);
    }
    show("models/fixture/lost.glb", "");
    refused((Change){0}, "models/fixture/lost.glb: not a readable model");
    show(HIGH, "data/fixture/scout/lost.json");
    refused((Change){0}, "data/fixture/scout/lost.json: cannot be read");
    show(HIGH, SHOW);
    refused((Change){.shifted = true}, "scout_high.glb: its joint head is not bound as in the model of the matches");
    refused(EDITED("high", "[0,1,2]", "[0,1]  "), "scout_high.glb: not a readable model");
    refused(EDITED("show", "\"portrait\"", "\"run\""), "show.json: a preview plays portrait and not run");
    refused(EDITED("show", "\"joints\":3", "\"joints\":2"), "2 joints where the rig has 3");
    refused(EDITED("clips", "\"portrait\"", "\"move-0007\""), "clips.json: the clip portrait is missing");
    show("", "");
}

int main(int argc, char **argv)
{
    if (argc > 1) return check_real(argc - 2, argv + 2, argv[1]);
    fx_tree(root, sizeof root);
    check_good();
    check_preview();
    refused(EDITED("rig", "\"schema\"", "\"extra\":1,\"schema\""), "rig.json: not a motech.rig/1");
    refused(EDITED("rig", "\"parent\":0", "\"parent\":2"), "comes before its parent");
    refused(EDITED("rig", "tag_muzzle", "tag_weapon"), "tag_weapon stands twice");
    refused(EDITED("clips", "\"death\"", "\"pain\""), "clip pain stands twice");
    refused(EDITED("clips", "\"climb\"", "\"crouch\""), "crouch is no clip of a fighter");
    refused(EDITED("clips", "\"joints\":3", "\"joints\":2"), "2 joints where the rig has 3");
    refused((Change){.cut = 4}, "clip death has keys past the file");
    /* A source move with only a number is read over, and no other clip stands in for the move that lacks then. */
    refused(EDITED("clips", "\"climb\"", "\"move-0007\""), "clips.json: the clip climb is missing, install the pack again");
    refused(EDITED("clips", "\"swing\"", "\"move-0007\""), "the clip swing is missing");
    refused(EDITED("clips", "\"stab\"", "\"move-0007\""), "the clip stab is missing");
    refused(EDITED("clips", "\"throw\"", "\"move-0007\""), "the clip throw is missing");
    refused((Change){.stretched = true}, "turn off unit length");
    refused(EDITED("model", "[0,1,2]", "[0,1]  "), "not a readable model");
    refused(EDITED("doll", "\"hips\"", "\"a_bone_name_of_thirty_two_bytes_\""), "bytes or more");
    refused(EDITED("doll", "\"parent\":0", "\"parent\":-1"), "two roots");
    refused(EDITED("doll", "motech.ragdoll/1", "motech.ragdoll/2"),
            "ragdoll.json: is motech.ragdoll/2 and the game reads motech.ragdoll/1, install the pack again");
    refused(EDITED("doll", "\"mass\":1", "\"radius\":0.1,\"mass\":1"), "bone 0 is malformed");
    refused(EDITED("doll", "\"anatomy\":\"root\"", "\"anatomy\":\"spine\""), "spine is no anatomy of bone hips");
    refused(EDITED("doll", "\"anatomy\":\"neck\"", "\"anatomy\":\"wing\""), "wing is no anatomy of bone head");
    refused(EDITED("doll", "\"anatomy\":\"neck\"", "\"anatomy\":\"knee\""), "bone head does not bend as its anatomy does");

    MoTechVfs *vfs = fx_mount(root, nullptr);
    char why[256] = "";
    Pack_Fighter f;
    CHECK(load((Change){0}, &f, why, sizeof why) == MOTECH_OK);
    Pack_FighterFree(&f);
    CHECK(Pack_FighterThere(vfs, &scout, why, sizeof why));
    const Pack_Character lost = {.pack = "fixture", .id = "lost", .model = "models/fixture/scout.glb"};
    CHECK(!Pack_FighterThere(vfs, &lost, why, sizeof why) && !strcmp(why, "data/fixture/lost/rig.json: is not there"));
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return failures ? 1 : 0;
}
