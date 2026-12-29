/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The reader of one pack character: data/<pack>/<id>/rig.json, clips.json, its tracks, ragdoll.json and gibs.json beside the
 * model. The forms are those of motech.rig/2, motech.clips/1, motech.ragdoll/3 and motech.gibs/1. A character without a
 * gibs.json never comes apart. Every other defect refuses the character.
 *
 * A pack is right handed, as glTF is: a character faces +z and its left is +x. The space of the game is the mirror of that,
 * since its camera turns x over. So everything is read with x turned over, and the right hand stays the right hand.
 */
#include "assets/pack_fighter.h"
#include "assets/builtin_art.h"
#include "assets/pack_doll.h"
#include "assets/pack_gibs.h"
#include "assets/pack_moves.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_json.h"

enum { BOX_TURNS = 24 }; /* the turns about a bone that its box is tried in, over a quarter circle */
enum { KEY_FLOATS = 7, KEY_BYTES = KEY_FLOATS * 4, TRACK_HEADER_BYTES = 16, FILE_BYTES = 256 };

#define UNIT_SLACK 0.001f
#define BOX_LEAST_HALF 0.02f        /* metres, so a flat piece of skin still gets a solid box */

static_assert((int)PACK_CLIP_COUNT == (int)PACK_MOVE_NAMES, "a clip for each named move");
static const char *const tag_names[PACK_TAG_COUNT] = {"tag_weapon", "tag_muzzle", "tag_head", "tag_chest", "tag_flag"};

typedef struct {
    const MoTechVfs *vfs;
    char *why;
    size_t capacity;
    char file[FILE_BYTES]; /* the file that a refusal names */
    Pack_Fighter *out;
} Reader;

/** Formats a text. A long one is cut, and one that cannot be formatted is empty. */
[[gnu::format(printf, 3, 0)]] static void format_list(char *out, size_t capacity, const char *format, va_list args)
{
    if (vsnprintf(out, capacity, format, args) < 0 && capacity) out[0] = '\0';
}

/** Formats a text as format_list does. */
[[gnu::format(printf, 3, 4)]] static void format_text(char *out, size_t capacity, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    format_list(out, capacity, format, args);
    va_end(args);
}

/** Names the file and the reason. */
[[gnu::format(printf, 2, 3)]] static int refuse(Reader *r, const char *format, ...)
{
    char reason[192];
    va_list args;
    va_start(args, format);
    format_list(reason, sizeof reason, format, args);
    va_end(args);
    format_text(r->why, r->capacity, "%s: %s", r->file, reason);
    return MOTECH_ERR_FORMAT;
}

/* ---- JSON members ---- */

static bool exactly(const Com_Json *object, const char *const *keys, size_t count)
{
    if (!Com_JsonIsObject(object) || Com_JsonSize(object) != count) return false;
    for (size_t i = 0; i < count; ++i)
        if (!Com_JsonContains(object, keys[i])) return false;
    return true;
}

/** An object that holds some of the keys, any of them, and nothing else. */
static bool some_of(const Com_Json *object, const char *const *keys, size_t count)
{
    size_t held = 0;
    for (size_t i = 0; i < count; ++i) held += Com_JsonContains(object, keys[i]);
    return Com_JsonIsObject(object) && Com_JsonSize(object) == held;
}

/** A string of 1 to capacity - 1 bytes, else nullptr. */
static const char *string(const Com_Json *value, size_t capacity)
{
    size_t bytes = 0;
    const char *text = Com_JsonGetString(value, &bytes);
    if (!text || !bytes || bytes >= capacity) return nullptr;
    return strlen(text) == bytes ? text : nullptr;
}

static bool number(const Com_Json *value, double low, double high, float *out)
{
    const double got = Com_JsonIsNumber(value) ? Com_JsonGetNumber(value) : (double)NAN;
    if (!(got >= low && got <= high)) return false;
    *out = (float)got;
    return isfinite(*out);
}

static bool integer(const Com_Json *value, long long low, long long high, long long *out)
{
    if (!Com_JsonIsInteger(value)) return false;
    *out = Com_JsonGetInteger(value);
    return *out >= low && *out <= high;
}

static bool numbers(const Com_Json *list, float *out, size_t count)
{
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != count) return false;
    for (size_t i = 0; i < count; ++i)
        if (!number(Com_JsonAt(list, i), -1e6, 1e6, &out[i])) return false;
    return true;
}

static bool is_unit(const float q[4])
{
    const float norm = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    return fabsf(norm - 1.0f) <= UNIT_SLACK;
}

/** A place and a turn of a pack in the space of the game. */
static MoTechVec3 game_place(const float p[3])
{
    return motech_vec3(-p[0], p[1], p[2]);
}

static MoTechQuat game_turn(const float q[4])
{
    return motech_quat_normalize(motech_quat(q[0], -q[1], -q[2], q[3]));
}

/** An object that places something: its two own members, a position and a turn of unit length, and no other. */
static bool place(const Com_Json *object, const char *first, const char *second, MoTechVec3 *position,
                  MoTechQuat *rotation)
{
    const char *const keys[] = {first, second, "position", "rotation"};
    float p[3], q[4];
    if (!exactly(object, keys, 4) || !numbers(Com_JsonMember(object, "position"), p, 3)) return false;
    if (!numbers(Com_JsonMember(object, "rotation"), q, 4) || !is_unit(q)) return false;
    *position = game_place(p);
    *rotation = game_turn(q);
    return true;
}

/** Reads one document of the character and checks its schema and its members. The last member may be spare, null for none. */
static int document(Reader *r, const char *directory, const char *name, const char *schema, const char *const *keys,
                    size_t count, const char *spare, Com_Json **out)
{
    format_text(r->file, sizeof r->file, "%s/%s", directory, name);
    void *bytes = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(r->vfs, r->file, &bytes, &size);
    if (status != MOTECH_OK) {
        (void)refuse(r, "cannot be read (%s)", motech_status_name(status));
        return status;
    }
    *out = Com_JsonParse(bytes, size);
    motech_vfs_free(bytes);
    const char *held = string(Com_JsonMember(*out, "schema"), 64);
    if (held && strcmp(held, schema) != 0)
        return refuse(r, "is %s and the game reads %s, install the pack again", held, schema);
    const bool without = spare && !Com_JsonContains(*out, spare);
    if (!exactly(*out, keys, without ? count - 1 : count) || !held)
        return refuse(r, "not a %s document with its members and no other", schema);
    return MOTECH_OK;
}

/* ---- rig.json ---- */

static int joint_index(const Pack_Fighter *f, const Com_Json *name)
{
    const char *text = string(name, PACK_ID_BYTES);
    for (uint32_t i = 0; text && i < f->joint_count; ++i)
        if (!strcmp(f->joints[i].name, text)) return (int)i;
    return -1;
}

/** The place of a joint in the space that holds its parent. */
static MoTechPose placed(MoTechPose parent, MoTechVec3 position, MoTechQuat rotation)
{
    return (MoTechPose){motech_vec3_add(parent.position, motech_quat_rotate(parent.rotation, position)),
                        motech_quat_normalize(motech_quat_mul(parent.rotation, rotation))};
}

/** The joints as the fighter stands straight, with their names, which point into the document until the storage holds them. */
static int read_joints(Reader *r, const Com_Json *list)
{
    Pack_Fighter *f = r->out;
    const size_t listed = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (!listed || listed > MOTECH_SKELETON_MAX_JOINTS) return refuse(r, "needs 1 to %d joints", MOTECH_SKELETON_MAX_JOINTS);
    f->joints = calloc(listed, sizeof *f->joints);
    f->bind = calloc(listed, sizeof *f->bind);
    f->stance = calloc(listed, sizeof *f->stance);
    f->upper = calloc(listed, sizeof *f->upper);
    const bool placed_all = f->joints && f->bind && f->stance;
    if (!placed_all || !f->upper) return MOTECH_ERR_NOMEM;
    f->joint_count = (uint32_t)listed;
    for (size_t i = 0; i < listed; ++i) {
        const Com_Json *joint = Com_JsonAt(list, i);
        const char *name = string(Com_JsonMember(joint, "name"), PACK_ID_BYTES);
        long long parent = 0;
        MoTechVec3 position;
        MoTechQuat rotation;
        if (!name || !place(joint, "name", "parent", &position, &rotation) ||
            !integer(Com_JsonMember(joint, "parent"), -1, MOTECH_SKELETON_MAX_JOINTS - 1, &parent))
            return refuse(r, "joint %zu is malformed or its turn is not of unit length", i);
        if (parent >= (long long)i) return refuse(r, "joint %s comes before its parent", name);
        f->joints[i] = (MoTechSkeletonJoint){.name = name, .parent = (int32_t)parent};
        f->stance[i] = parent < 0 ? (MoTechPose){position, rotation} : placed(f->stance[parent], position, rotation);
    }
    return MOTECH_OK;
}

static int read_tags(Reader *r, const Com_Json *list)
{
    bool held[PACK_TAG_COUNT] = {0};
    for (size_t i = 0; i < Com_JsonSize(list); ++i) {
        const Com_Json *item = Com_JsonAt(list, i);
        const char *name = string(Com_JsonMember(item, "tag"), 32);
        size_t t = 0;
        while (name && t < PACK_TAG_COUNT && strcmp(name, tag_names[t]) != 0) ++t;
        if (!name || t == PACK_TAG_COUNT) return refuse(r, "tag %zu is malformed", i);
        if (held[t]) return refuse(r, "%s stands twice", tag_names[t]);
        const int joint = joint_index(r->out, Com_JsonMember(item, "joint"));
        Pack_Tag *tag = &r->out->tags[t];
        if (joint < 0 || !place(item, "tag", "joint", &tag->position, &tag->rotation))
            return refuse(r, "%s names no joint or its place is malformed", tag_names[t]);
        tag->joint = (uint32_t)joint;
        held[t] = true;
    }
    for (size_t t = 0; t < PACK_TAG_COUNT; ++t)
        if (!held[t]) return refuse(r, "%s is missing", tag_names[t]);
    return MOTECH_OK;
}

static int read_half(Reader *r, const Com_Json *rig, const char *key, float *weights)
{
    const Com_Json *list = Com_JsonMember(rig, key);
    if (!Com_JsonIsArray(list)) return refuse(r, "%s is no list", key);
    for (size_t i = 0; i < Com_JsonSize(list); ++i) {
        const int joint = joint_index(r->out, Com_JsonAt(list, i));
        if (joint < 0) return refuse(r, "%s names no joint at %zu", key, i);
        if (weights) weights[joint] = 1.0f;
    }
    return MOTECH_OK;
}

static int read_rig(Reader *r, const Com_Json *rig)
{
    int status = read_joints(r, Com_JsonMember(rig, "joints"));
    if (status == MOTECH_OK) status = read_tags(r, Com_JsonMember(rig, "tags"));
    if (status == MOTECH_OK) status = read_half(r, rig, "upper", r->out->upper);
    if (status == MOTECH_OK) status = read_half(r, rig, "lower", nullptr);
    return status;
}

/* ---- clips.json and its tracks ---- */

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u | (uint32_t)p[2] << 16u | (uint32_t)p[3] << 24u;
}

/** Puts the names of the joints and all keys into one block. offsets are those of the clips in the tracks. */
static int store(Reader *r, const uint8_t *tracks, const size_t offsets[PACK_CLIP_COUNT])
{
    Pack_Fighter *f = r->out;
    size_t rows = 0;
    for (size_t c = 0; c < PACK_CLIP_COUNT; ++c) rows += (size_t)f->clips[c].frames * f->joint_count;
    f->storage = malloc(rows * KEY_BYTES + (size_t)f->joint_count * PACK_ID_BYTES);
    if (!f->storage) return MOTECH_ERR_NOMEM;
    float (*keys)[KEY_FLOATS] = f->storage;
    for (size_t c = 0; c < PACK_CLIP_COUNT; ++c) {
        f->clips[c].keys = (const float (*)[KEY_FLOATS])keys;
        const size_t poses = (size_t)f->clips[c].frames * f->joint_count;
        for (size_t k = 0; k < poses; ++k, ++keys) {
            float *key = *keys;
            memcpy(key, tracks + offsets[c] + k * KEY_BYTES, KEY_BYTES);
            const bool placed = isfinite(key[0]) && isfinite(key[1]) && isfinite(key[2]);
            if (!placed || !is_unit(key + 3))
                return refuse(r, "a key of %s has a turn off unit length", Pack_MoveNames[c]);
            const MoTechVec3 at = game_place(key);
            const MoTechQuat turn = game_turn(key + 3);
            memcpy(key, &at, sizeof at);
            memcpy(key + 3, &turn, sizeof turn);
        }
    }
    char (*names)[PACK_ID_BYTES] = (char (*)[PACK_ID_BYTES])keys;
    for (uint32_t j = 0; j < f->joint_count; ++j) {
        format_text(names[j], PACK_ID_BYTES, "%s", f->joints[j].name);
        f->joints[j].name = names[j];
    }
    return MOTECH_OK;
}

/** One row of clips.json. */
typedef struct {
    Pack_Clip clip;
    size_t offset; /* of its keys in the tracks */
    int slot;      /* its PACK_CLIP, or PACK_CLIP_COUNT and up for a move that the game does not play by itself */
} Row;

/** Reads row i of clips.json against tracks of size bytes. */
static int read_row(Reader *r, const Com_Json *row, size_t i, size_t size, Row *out)
{
    static const char *const keys[] = {"name", "source_clip", "frames", "rate", "loop", "offset"};
    const size_t frame_bytes = (size_t)r->out->joint_count * KEY_BYTES;
    const Com_Json *loop = Com_JsonMember(row, "loop");
    const char *name = string(Com_JsonMember(row, "name"), 32);
    const int slot = name ? Pack_MoveSlot(name) : -1;
    long long source = 0, frames = 0, offset = 0;
    float rate = 0;
    if (name && slot < 0) return refuse(r, "%s is no clip of a fighter", name);
    const bool counted = integer(Com_JsonMember(row, "source_clip"), 0, INT32_MAX, &source) &&
                         integer(Com_JsonMember(row, "frames"), 1, INT32_MAX, &frames) &&
                         integer(Com_JsonMember(row, "offset"), TRACK_HEADER_BYTES, INT32_MAX, &offset);
    const bool timed = Com_JsonIsBool(loop) && number(Com_JsonMember(row, "rate"), 1, 240, &rate);
    if (!name || !counted || !timed) return refuse(r, "clip %zu is malformed", i);
    if (!exactly(row, keys, 6)) return refuse(r, "clip %zu is malformed", i);
    if (slot < PACK_CLIP_COUNT && r->out->clips[slot].frames) return refuse(r, "clip %s stands twice", name);
    if ((size_t)offset > size || (size_t)frames > (size - (size_t)offset) / frame_bytes)
        return refuse(r, "clip %s has keys past the file", name);
    *out = (Row){.clip = {.frames = (uint32_t)frames, .rate = rate, .loop = Com_JsonGetBool(loop)},
                 .offset = (size_t)offset,
                 .slot = slot};
    return MOTECH_OK;
}

/** Reads the rows of clips.json against tracks of size bytes. A move that the fighter lacks takes its first row. */
static int read_rows(Reader *r, const Com_Json *list, size_t size, size_t offsets[PACK_CLIP_COUNT])
{
    Row first = {0};
    for (size_t i = 0; i < Com_JsonSize(list); ++i) {
        Row row = {0};
        const int status = read_row(r, Com_JsonAt(list, i), i, size, &row);
        if (status != MOTECH_OK) return status;
        if (i == 0) first = row;
        if (row.slot < PACK_CLIP_COUNT) {
            r->out->clips[row.slot] = row.clip;
            offsets[row.slot] = row.offset;
        }
    }
    if (!first.clip.frames) return refuse(r, "%s", "a fighter has at least one clip");
    for (size_t c = 0; c < PACK_CLIP_COUNT; ++c)
        if (!r->out->clips[c].frames) {
            r->out->clips[c] = first.clip;
            offsets[c] = first.offset;
        }
    return MOTECH_OK;
}

static int read_clips(Reader *r, const Com_Json *clips)
{
    const Com_Json *list = Com_JsonMember(clips, "clips");
    const char *path = string(Com_JsonMember(clips, "tracks"), FILE_BYTES);
    long long joints = 0;
    if (!path || !Com_JsonIsArray(list) ||
        !integer(Com_JsonMember(clips, "joints"), 1, MOTECH_SKELETON_MAX_JOINTS, &joints))
        return refuse(r, "tracks, joints or clips is malformed");
    if (joints != r->out->joint_count)
        return refuse(r, "%lld joints where the rig has %u", joints, (unsigned)r->out->joint_count);
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(r->vfs, path, &bytes, &size);
    if (status != MOTECH_OK) {
        (void)refuse(r, "%s cannot be read (%s)", path, motech_status_name(status));
        return status;
    }
    const uint8_t *tracks = bytes;
    size_t offsets[PACK_CLIP_COUNT] = {0};
    const bool headed = size >= TRACK_HEADER_BYTES && memcmp(tracks, "MTCL", 4) == 0 && le32(tracks + 4) == 1;
    if (!headed || le32(tracks + 8) != r->out->joint_count || le32(tracks + 12) != Com_JsonSize(list))
        status = refuse(r, "%s is no MTCL version 1 file of these joints and clips", path);
    if (status == MOTECH_OK) status = read_rows(r, list, size, offsets);
    if (status == MOTECH_OK) status = store(r, tracks, offsets);
    motech_vfs_free(bytes);
    return status;
}

/* ---- the poses ---- */

/** The place of a joint in the space of the model, from one frame of keys. */
static MoTechPose posed(const Pack_Fighter *f, const float (*frame)[KEY_FLOATS], uint32_t joint)
{
    MoTechPose out = {motech_vec3(frame[joint][0], frame[joint][1], frame[joint][2]),
                      motech_quat(frame[joint][3], frame[joint][4], frame[joint][5], frame[joint][6])};
    for (int32_t up = f->joints[joint].parent; up >= 0; up = f->joints[up].parent) {
        const MoTechQuat turn = motech_quat(frame[up][3], frame[up][4], frame[up][5], frame[up][6]);
        out.position = motech_vec3_add(motech_vec3(frame[up][0], frame[up][1], frame[up][2]),
                                       motech_quat_rotate(turn, out.position));
        out.rotation = motech_quat_normalize(motech_quat_mul(turn, out.rotation));
    }
    return out;
}

/** The rest pose is frame 0 of idle_breath. */
static int read_rest(Reader *r)
{
    Pack_Fighter *f = r->out;
    const float (*frame)[KEY_FLOATS] = f->clips[PACK_CLIP_IDLE_BREATH].keys;
    for (uint32_t j = 0; j < f->joint_count; ++j) {
        f->joints[j].rest = (MoTechTransform){motech_vec3(frame[j][0], frame[j][1], frame[j][2]),
                                              motech_quat(frame[j][3], frame[j][4], frame[j][5], frame[j][6]),
                                              motech_vec3(1.0f, 1.0f, 1.0f)};
        f->bind[j] = posed(f, frame, j);
    }
    const MoTechSkeletonDesc desc = {f->joints, f->joint_count};
    const int status = motech_skeleton_validate(&desc);
    if (status != MOTECH_OK) (void)refuse(r, "the joints are no skeleton (%s)", motech_status_name(status));
    return status;
}

/** Keeps the doll root of a moving fighter over the place he stands at in idle, by way of joint 0. A source walks away from
 *  that place in its clip, or starts far from it when it plays the clip backwards. */
static void still(Pack_Fighter *f)
{
    static const Pack_ClipId moving[] = {PACK_CLIP_RUN, PACK_CLIP_RUN_BACK, PACK_CLIP_STRAFE_LEFT,
                                         PACK_CLIP_STRAFE_RIGHT, PACK_CLIP_JUMP};
    const uint32_t root = f->bones[0].joint;
    for (size_t m = 0; m < sizeof moving / sizeof *moving; ++m) {
        const Pack_Clip *clip = &f->clips[moving[m]];
        if (clip->frames < 2) continue;
        const size_t first = (size_t)(clip->keys - (const float (*)[KEY_FLOATS])f->storage);
        float (*keys)[KEY_FLOATS] = (float (*)[KEY_FLOATS])f->storage + first;
        const uint32_t last = clip->frames - 1;
        const MoTechPose from = posed(f, clip->keys, root);
        const MoTechVec3 off = motech_vec3_sub(from.position, f->bind[root].position);
        const MoTechPose to = posed(f, clip->keys + (size_t)last * f->joint_count, root);
        for (uint32_t frame = 0; frame <= last; ++frame) {
            const float share = (float)frame / (float)last;
            keys[(size_t)frame * f->joint_count][0] -= off.x + (to.position.x - from.position.x) * share;
            keys[(size_t)frame * f->joint_count][2] -= off.z + (to.position.z - from.position.z) * share;
        }
    }
}

/* ---- ragdoll.json ---- */

/** Reads bone i, which must stand after its parent. */
static int read_bone(Reader *r, const Com_Json *item, size_t i)
{
    static const char *const keys[] = {"bone", "parent", "anatomy", "mass", "strength"};
    Pack_Fighter *f = r->out;
    Pack_DollBone *bone = &f->bones[i];
    const char *name = string(Com_JsonMember(item, "bone"), PACK_ID_BYTES);
    if (name && strlen(name) >= MOTECH_RAGDOLL_BONE_BYTES)
        return refuse(r, "the bone name %s has %d bytes or more", name, MOTECH_RAGDOLL_BONE_BYTES);
    const int joint = joint_index(f, Com_JsonMember(item, "bone"));
    const char *anatomy = string(Com_JsonMember(item, "anatomy"), 16);
    long long parent = 0;
    const bool linked = joint >= 0 && integer(Com_JsonMember(item, "parent"), -1, MOTECH_RAGDOLL_MAX_JOINTS - 1, &parent);
    const bool measured = number(Com_JsonMember(item, "mass"), 0.001, 1e6, &bone->mass) &&
                          number(Com_JsonMember(item, "strength"), 0, 1, &bone->strength);
    const bool formed = exactly(item, keys, 5) && anatomy && measured;
    if (!linked || !formed) return refuse(r, "bone %zu is malformed or names no joint", i);
    if (i && parent < 0) return refuse(r, "the doll has two roots, %s is the second", name);
    if (parent >= (long long)i) return refuse(r, "bone %s comes before its parent", name);
    for (size_t k = 0; k < i; ++k)
        if (f->bones[k].joint == (uint32_t)joint) return refuse(r, "bone %s stands twice", name);
    bone->joint = (uint32_t)joint;
    bone->parent = (int32_t)parent;
    bone->anatomy = Pack_DollAnatomy(anatomy);
    const bool known = parent < 0 ? strcmp(anatomy, "root") == 0 : bone->anatomy != 0;
    if (!known) return refuse(r, "%s is no anatomy of bone %s", anatomy, name);
    return MOTECH_OK;
}

static int read_bones(Reader *r, const Com_Json *list)
{
    Pack_Fighter *f = r->out;
    const size_t listed = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (!listed || listed > MOTECH_RAGDOLL_MAX_JOINTS) return refuse(r, "needs 1 to %d bones", MOTECH_RAGDOLL_MAX_JOINTS);
    f->bones = calloc(listed, sizeof *f->bones);
    if (!f->bones) return MOTECH_ERR_NOMEM;
    f->bone_count = (uint32_t)listed;
    for (size_t i = 0; i < listed; ++i) {
        const int status = read_bone(r, Com_JsonAt(list, i), i);
        if (status != MOTECH_OK) return status;
    }
    return MOTECH_OK;
}

/** Reads ragdoll.json. */
static int read_doll(Reader *r, const char *directory)
{
    static const char *const keys[] = {"schema", "joints"};
    Com_Json *doll = nullptr;
    int status = document(r, directory, "ragdoll.json", "motech.ragdoll/3", keys, 2, nullptr, &doll);
    if (status == MOTECH_OK) status = read_bones(r, Com_JsonMember(doll, "joints"));
    Com_JsonFree(doll);
    return status;
}

/** The middle of the box of the vertices that follow a joint, the joint itself when none does. */
static MoTechVec3 middle(const Pack_Fighter *f, uint32_t joint)
{
    float low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY};
    for (uint32_t v = 0; v < f->model.vertex_count; ++v) {
        if (f->model.vertex_bones[v] != joint) continue;
        for (int k = 0; k < 3; ++k) {
            low[k] = fminf(low[k], f->model.vertices[v].position[k]);
            high[k] = fmaxf(high[k], f->model.vertices[v].position[k]);
        }
    }
    if (low[0] > high[0]) return f->bind[joint].position;
    return motech_vec3((low[0] + high[0]) / 2, (low[1] + high[1]) / 2, (low[2] + high[2]) / 2);
}

/** The turn that lays the y axis along a bone. A bone without length keeps the axes of its joint. */
static MoTechQuat lengthwise(MoTechVec3 end)
{
    const MoTechVec3 up = motech_vec3(0.0f, 1.0f, 0.0f), along = motech_vec3_normalize(end);
    if (motech_vec3_length(along) == 0.0f) return motech_quat_identity();
    const float cosine = motech_vec3_dot(up, along);
    if (cosine < -0.9999f) return motech_quat(1.0f, 0.0f, 0.0f, 0.0f);
    const MoTechVec3 axis = motech_vec3_cross(up, along);
    return motech_quat_normalize(motech_quat(axis.x, axis.y, axis.z, 1.0f + cosine));
}

typedef struct {
    MoTechVec3 low, high;
} Span;

static void widen(Span *span, MoTechVec3 p)
{
    span->low = motech_vec3(fminf(span->low.x, p.x), fminf(span->low.y, p.y), fminf(span->low.z, p.z));
    span->high = motech_vec3(fmaxf(span->high.x, p.x), fmaxf(span->high.y, p.y), fmaxf(span->high.z, p.z));
}

/** The span of a bone and the skin it carries, in axes that stand turned in the space of its joint. */
static Span span_of(const Pack_Fighter *f, const uint32_t *carriers, uint32_t index, MoTechQuat turn)
{
    const Pack_DollBone *bone = &f->bones[index];
    const MoTechPose *start = &f->bind[bone->joint];
    const MoTechQuat back = motech_quat_inverse(motech_quat_mul(start->rotation, turn));
    Span span = {0}; /* the joint itself */
    widen(&span, motech_quat_rotate(motech_quat_inverse(turn), bone->end));
    for (uint32_t v = 0; v < f->model.vertex_count; ++v) {
        if (carriers[f->model.vertex_bones[v]] != index) continue;
        const float *at = f->model.vertices[v].position;
        widen(&span, motech_quat_rotate(back, motech_vec3_sub(motech_vec3(at[0], at[1], at[2]), start->position)));
    }
    return span;
}

/** Gives a bone the smallest box along it that holds the bone and its skin, so no skin can sink into the ground. */
static void box_bone(Pack_Fighter *f, const uint32_t *carriers, uint32_t index)
{
    Pack_DollBone *bone = &f->bones[index];
    const MoTechQuat along = lengthwise(bone->end);
    float least = INFINITY;
    for (int i = 0; i < BOX_TURNS; ++i) {
        const float angle = (float)i * (3.14159265f / 4.0f) / (float)BOX_TURNS; /* half of the turn */
        const MoTechQuat turn = motech_quat_normalize(motech_quat_mul(along, motech_quat(0.0f, sinf(angle), 0.0f, cosf(angle))));
        const Span span = span_of(f, carriers, index, turn);
        const MoTechVec3 size = motech_vec3_scale(motech_vec3_sub(span.high, span.low), 0.5f);
        const MoTechVec3 half = motech_vec3(fmaxf(size.x, BOX_LEAST_HALF), fmaxf(size.y, BOX_LEAST_HALF), fmaxf(size.z, BOX_LEAST_HALF));
        const float volume = half.x * half.y * half.z;
        if (!(volume < least)) continue;
        least = volume;
        bone->half = half;
        bone->box = (MoTechPose){motech_quat_rotate(turn, motech_vec3_scale(motech_vec3_add(span.low, span.high), 0.5f)), turn};
    }
}

/** Sets end and box of every bone. */
static void shape_bones(Pack_Fighter *f)
{
    uint32_t carriers[MOTECH_SKELETON_MAX_JOINTS];
    Pack_FighterCarriers(f, carriers);
    for (uint32_t i = 0; i < f->bone_count; ++i) {
        Pack_DollBone *bone = &f->bones[i];
        const MoTechPose *start = &f->bind[bone->joint];
        uint32_t below = i + 1;
        while (below < f->bone_count && f->bones[below].parent != (int32_t)i) ++below;
        const MoTechVec3 end = below < f->bone_count ? f->bind[f->bones[below].joint].position : middle(f, bone->joint);
        bone->end = motech_quat_rotate(motech_quat_inverse(start->rotation), motech_vec3_sub(end, start->position));
        box_bone(f, carriers, i);
    }
}

/** Shapes the bones and refuses a doll with a joint that could bend as no body does. */
static int bind_bones(Reader *r)
{
    Pack_Fighter *f = r->out;
    shape_bones(f);
    const uint32_t wrong = Pack_DollCheck(f);
    if (wrong < f->bone_count) return refuse(r, "bone %s does not bend as its anatomy does", f->joints[f->bones[wrong].joint].name);
    return MOTECH_OK;
}

/* ---- gibs.json ---- */

static const char *const part_names[GIB_PARTS] = {"torso", "head", "left_arm", "right_arm", "left_leg", "right_leg"};

/** The bounds of a part. The sides of x change places as x is turned over. */
static bool read_bounds(const Com_Json *item, GibRegion *region)
{
    float low[3], high[3];
    if (!numbers(Com_JsonMember(item, "low"), low, 3) || !numbers(Com_JsonMember(item, "high"), high, 3)) return false;
    if (!(low[0] < high[0]) || !(low[1] < high[1]) || !(low[2] < high[2])) return false;
    region->low = motech_vec3(-high[0], low[1], low[2]);
    region->high = motech_vec3(-low[0], high[1], high[2]);
    return true;
}

/** The plane that cuts a part from the torso. */
static bool read_cut(const Com_Json *item, GibRegion *region)
{
    float point[3], normal[3];
    if (!numbers(Com_JsonMember(item, "point"), point, 3) || !numbers(Com_JsonMember(item, "normal"), normal, 3)) return false;
    region->point = game_place(point);
    region->normal = game_place(normal);
    return fabsf(motech_vec3_length(region->normal) - 1.0f) <= UNIT_SLACK;
}

/** Gives the joints of a list to a part. A joint belongs to one part alone. */
static int read_owned(Reader *r, const Com_Json *list, size_t part, GibSheet *sheet)
{
    if (!Com_JsonIsArray(list) || !Com_JsonSize(list)) return refuse(r, "%s names no joints", part_names[part]);
    for (size_t i = 0; i < Com_JsonSize(list); ++i) {
        const int joint = joint_index(r->out, Com_JsonAt(list, i));
        if (joint < 0) return refuse(r, "%s names no joint at %zu", part_names[part], i);
        if (sheet->owners[joint] != GIB_TORSO) return refuse(r, "joint %s belongs to two parts", r->out->joints[joint].name);
        sheet->owners[joint] = (uint8_t)part;
    }
    return MOTECH_OK;
}

/** The torso has bounds alone. Any other part has joints and a cut too. */
static int read_part(Reader *r, const Com_Json *item, size_t part, GibSheet *sheet)
{
    static const char *const outer_keys[] = {"part", "joints", "low", "high", "point", "normal"};
    static const char *const torso_keys[] = {"part", "low", "high"};
    const bool torso = part == GIB_TORSO;
    const bool formed = torso ? exactly(item, torso_keys, 3) : exactly(item, outer_keys, 6);
    const char *name = part_names[part];
    GibRegion *region = &sheet->regions[part];
    if (!formed) return refuse(r, "%s is malformed", name);
    if (!read_bounds(item, region)) return refuse(r, "the bounds of %s hold nothing", name);
    if (torso) return MOTECH_OK;
    if (!read_cut(item, region)) return refuse(r, "the cut of %s is no plane with a unit normal", name);
    return read_owned(r, Com_JsonMember(item, "joints"), part, sheet);
}

static int read_parts(Reader *r, const Com_Json *list, GibSheet *sheet)
{
    bool held[GIB_PARTS] = {0};
    for (size_t i = 0; i < Com_JsonSize(list); ++i) {
        const Com_Json *item = Com_JsonAt(list, i);
        const char *name = string(Com_JsonMember(item, "part"), 16);
        size_t part = 0;
        while (name && part < GIB_PARTS && strcmp(name, part_names[part]) != 0) ++part;
        if (!name || part == GIB_PARTS) return refuse(r, "part %zu is none of a body", i);
        if (held[part]) return refuse(r, "%s stands twice", name);
        const int status = read_part(r, item, part, sheet);
        if (status != MOTECH_OK) return status;
        held[part] = true;
    }
    for (size_t part = 0; part < GIB_PARTS; ++part)
        if (!held[part]) return refuse(r, "%s is missing", part_names[part]);
    return MOTECH_OK;
}

/** A picture that a layer or the program holds. */
static bool picture_there(const MoTechVfs *vfs, const char *path)
{
    static const char *const carried[] = {BUILTIN_FLESH_PICTURE, BUILTIN_METAL_PICTURE, BUILTIN_EMBER_PICTURE};
    for (size_t i = 0; i < sizeof carried / sizeof *carried; ++i)
        if (!strcmp(path, carried[i])) return true;
    return motech_vfs_exists(vfs, path);
}

static bool read_color(const Com_Json *color, float out[3])
{
    if (!Com_JsonIsArray(color) || Com_JsonSize(color) != 3) return false;
    for (size_t i = 0; i < 3; ++i)
        if (!number(Com_JsonAt(color, i), 0, 1, &out[i])) return false;
    return true;
}

/** What the cuts show. A member that is not there leaves the flesh of the program in the BLOOD COLOR of the match. */
static int read_skin(Reader *r, const Com_Json *skin, GibSkin *out)
{
    static const char *const keys[] = {"texture", "color", "oil"};
    if (!some_of(skin, keys, 3)) return refuse(r, "the skin holds a texture, a color and oil, and no other");
    if (Com_JsonContains(skin, "texture")) {
        const char *path = string(Com_JsonMember(skin, "texture"), sizeof out->texture);
        if (!path || !picture_there(r->vfs, path)) return refuse(r, "the texture of the skin is not there");
        format_text(out->texture, sizeof out->texture, "%s", path);
    }
    out->colored = Com_JsonContains(skin, "color");
    if (out->colored && !read_color(Com_JsonMember(skin, "color"), out->color))
        return refuse(r, "the color of the skin is not three numbers from 0 to 1");
    const Com_Json *oil = Com_JsonMember(skin, "oil");
    if (oil && !Com_JsonIsBool(oil)) return refuse(r, "the oil of the skin is neither true nor false");
    out->oil = oil && Com_JsonGetBool(oil);
    return MOTECH_OK;
}

/** Refuses a sheet that does not fit the skin of the character. */
static int fit_gibs(Reader *r)
{
    static const char *const faults[] = {
        [GIB_NO_SKIN] = "has no skin of its joints beyond its cut and in its bounds", [GIB_NO_CUT] = "is cut where it has no skin",
        [GIB_PAST_BOUNDS] = "has skin past its bounds", [GIB_SHARED] = "shares skin with another part"};
    const Pack_Fighter *f = r->out;
    float (*stance)[16] = calloc(f->joint_count, sizeof *stance);
    MoTechVec3 *places = calloc(f->model.vertex_count, sizeof *places);
    int status = stance && places ? MOTECH_OK : MOTECH_ERR_NOMEM;
    GibPartName part = GIB_TORSO;
    GibFault fault = GIB_SOUND;
    if (status == MOTECH_OK) {
        Pack_GibStance(f, &f->model, stance);
        for (uint32_t v = 0; v < f->model.vertex_count; ++v)
            places[v] = Pack_GibPlace(stance[f->model.vertex_bones[v]], f->model.vertices[v].position);
        const GibStand stand = {places, f->model.vertex_bones, f->model.vertex_count, f->model.indices, f->model.index_count};
        status = Pack_GibCheck(&stand, f->gibs, &part, &fault);
    }
    free(places);
    free(stance);
    if (status == MOTECH_OK && fault != GIB_SOUND) return refuse(r, "%s %s", part_names[part], faults[fault]);
    return status;
}

static int read_gibs(Reader *r, const char *directory)
{
    static const char *const bare[] = {"schema", "parts"}, *const skinned[] = {"schema", "parts", "skin"};
    format_text(r->file, sizeof r->file, "%s/gibs.json", directory);
    if (!motech_vfs_exists(r->vfs, r->file)) return MOTECH_OK;
    Com_Json *gibs = nullptr;
    int status = document(r, directory, "gibs.json", "motech.gibs/1", skinned, 3, "skin", &gibs);
    r->out->gibs = calloc(1, sizeof *r->out->gibs);
    if (status == MOTECH_OK && !r->out->gibs) status = MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK) {
        format_text(r->out->gibs->skin.texture, sizeof r->out->gibs->skin.texture, "%s", BUILTIN_FLESH_PICTURE);
        status = read_parts(r, Com_JsonMember(gibs, "parts"), r->out->gibs);
    }
    if (status == MOTECH_OK && !exactly(gibs, bare, 2)) status = read_skin(r, Com_JsonMember(gibs, "skin"), &r->out->gibs->skin);
    if (status == MOTECH_OK) status = fit_gibs(r);
    Com_JsonFree(gibs);
    return status;
}

/* ---- the whole character ---- */

/** Binds the bones of the ragdoll, then reads where the character comes apart. */
static int read_body(Reader *r, const char *directory)
{
    const int status = bind_bones(r);
    return status == MOTECH_OK ? read_gibs(r, directory) : status;
}

/** Turns x of the model over. Its triangles turn around with it, so that they keep their front. */
static void model_to_game(Pack_Model *model)
{
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        model->vertices[v].position[0] = -model->vertices[v].position[0];
        model->normals[v][0] = -model->normals[v][0];
    }
    for (uint32_t i = 0; i + 2 < model->index_count; i += 3) {
        const uint16_t second = model->indices[i + 1];
        model->indices[i + 1] = model->indices[i + 2];
        model->indices[i + 2] = second;
    }
    static const int turned[] = {1, 2, 4, 8, 12}; /* what a column major matrix holds of x once, not twice */
    for (uint32_t b = 0; b < model->bone_count; ++b)
        for (size_t k = 0; k < sizeof turned / sizeof turned[0]; ++k)
            model->bind[b][turned[k]] = -model->bind[b][turned[k]];
}

static int read_model(Reader *r, const char *path)
{
    format_text(r->file, sizeof r->file, "%s", path);
    const int status = Pack_ModelLoadPath(r->vfs, path, &r->out->model);
    if (status != MOTECH_OK) {
        (void)refuse(r, "not a readable model (%s)", motech_status_name(status));
        return status;
    }
    if (r->out->model.bone_count != r->out->joint_count || !r->out->model.vertex_bones)
        return refuse(r, "its skin has %u joints where the rig has %u", (unsigned)r->out->model.bone_count,
                      (unsigned)r->out->joint_count);
    model_to_game(&r->out->model);
    return MOTECH_OK;
}

int Pack_FighterLoad(const MoTechVfs *vfs, const Pack_Character *character, Pack_Fighter *out, char *why, size_t capacity)
{
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Fighter){0};
    const bool told = why && capacity;
    if (!vfs || !character || !told) return MOTECH_ERR_INVALID;
    static const char *const rig_keys[] = {"schema", "joints", "tags", "upper", "lower"};
    static const char *const clip_keys[] = {"schema", "tracks", "joints", "clips"};
    Reader r = {.vfs = vfs, .why = why, .capacity = capacity, .out = out};
    char directory[2 * PACK_ID_BYTES + 8];
    format_text(directory, sizeof directory, "data/%s/%s", character->pack, character->id);
    Com_Json *rig = nullptr, *clips = nullptr;
    int status = document(&r, directory, "rig.json", "motech.rig/2", rig_keys, 5, nullptr, &rig);
    if (status == MOTECH_OK) status = read_rig(&r, rig);
    if (status == MOTECH_OK) status = document(&r, directory, "clips.json", "motech.clips/1", clip_keys, 4, nullptr, &clips);
    if (status == MOTECH_OK) status = read_clips(&r, clips);
    if (status == MOTECH_OK) status = read_rest(&r);
    if (status == MOTECH_OK) status = read_model(&r, character->model);
    if (status == MOTECH_OK) status = read_doll(&r, directory);
    if (status == MOTECH_OK) status = read_body(&r, directory);
    if (status == MOTECH_OK) still(out);
    Com_JsonFree(rig);
    Com_JsonFree(clips);
    if (status == MOTECH_ERR_NOMEM) format_text(why, capacity, "%s: out of memory", directory);
    if (status != MOTECH_OK) Pack_FighterFree(out);
    return status;
}

void Pack_FighterFree(Pack_Fighter *fighter)
{
    if (!fighter) return;
    free(fighter->joints);
    free(fighter->bind);
    free(fighter->stance);
    free(fighter->upper);
    free(fighter->bones);
    free(fighter->gibs);
    free(fighter->storage);
    Pack_ModelFree(&fighter->model);
    *fighter = (Pack_Fighter){0};
}

bool Pack_FighterThere(const MoTechVfs *vfs, const Pack_Character *character, char *why, size_t capacity)
{
    static const char *const names[] = {"rig.json", "clips.json", "ragdoll.json"};
    Reader r = {.vfs = vfs, .why = why, .capacity = capacity};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        const int length = snprintf(r.file, sizeof r.file, "data/%s/%s/%s", character->pack, character->id, names[i]);
        if (length < 0 || length >= FILE_BYTES || !motech_vfs_exists(vfs, r.file)) {
            (void)refuse(&r, "is not there");
            return false;
        }
    }
    return true;
}
