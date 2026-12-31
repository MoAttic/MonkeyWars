/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The reader of one pack character: data/<pack>/<id>/rig.json, clips.json, its tracks, ragdoll.json and gibs.json beside the
 * model. MoTech reads motech.rig/1, motech.clips/1 and motech.ragdoll/1, and monkeywars.gibs/1 is read here. A character without
 * a gibs.json never comes apart. One with a preview_model shows that in the bays of the menu, and with preview_clips it plays the
 * portrait of that document there. Every other defect refuses the character.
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

#include "motech/character_doll.h"
#include "motech/character_rig.h"
#include "qcommon/com_json.h"

enum { BOX_TURNS = 24 }; /* the turns about a bone that its box is tried in, over a quarter circle */
enum { KEY_FLOATS = 7, FILE_BYTES = 256 };

#define UNIT_SLACK 0.001f
#define BIND_SLACK 0.001f
#define BOX_LEAST_HALF 0.02f        /* metres, so a flat piece of skin still gets a solid box */

static_assert((int)PACK_CLIP_COUNT == (int)PACK_MOVE_NAMES, "a clip for each named move");
static_assert(MOTECH_CLIP_KEY_FLOATS == KEY_FLOATS && MOTECH_RIG_NAME_MAX <= PACK_ID_BYTES, "the keys and the names of a rig");

/* The sockets in the order of Pack_TagId and the one mask that a rig must have. */
static const char *const SOCKETS[PACK_TAG_COUNT] = {"tag_weapon", "tag_muzzle", "tag_head", "tag_chest", "tag_flag"};
static const char *const MASKS[] = {"upper"};
static const MoTechRigNames NAMES = {SOCKETS, PACK_TAG_COUNT, MASKS, 1};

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

static bool numbers(const Com_Json *list, float *out, size_t count)
{
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != count) return false;
    for (size_t i = 0; i < count; ++i)
        if (!number(Com_JsonAt(list, i), -1e6, 1e6, &out[i])) return false;
    return true;
}

/** A place of a pack in the space of the game. */
static MoTechVec3 game_place(const float p[3])
{
    return motech_vec3(-p[0], p[1], p[2]);
}

/** A place and a turn that MoTech read, in the space of the game. */
static MoTechPose game_pose(MoTechVec3 position, MoTechQuat rotation)
{
    return (MoTechPose){motech_vec3(-position.x, position.y, position.z),
                        motech_quat_normalize(motech_quat(rotation.x, -rotation.y, -rotation.z, rotation.w))};
}

/** The bytes of a file. The caller frees them with motech_vfs_free. A refusal names the file. */
static int slurp(Reader *r, void **bytes, size_t *size)
{
    const int status = motech_vfs_read(r->vfs, r->file, bytes, size);
    if (status != MOTECH_OK) (void)refuse(r, "cannot be read (%s)", motech_status_name(status));
    return status;
}

/** Names the document of a character that is read next. */
static void turn_to(Reader *r, const char *directory, const char *name)
{
    format_text(r->file, sizeof r->file, "%s/%s", directory, name);
}

/** Passes on the reason that MoTech gave for a refusal. */
static int told(Reader *r, int status, const MoTechPackFault *fault)
{
    if (status == MOTECH_OK || status == MOTECH_ERR_NOMEM) return status;
    return refuse(r, "%s", fault->text[0] ? fault->text : motech_status_name(status));
}

/** Reads one document of the character and checks its schema and its members. The last member may be spare, null for none. */
static int document(Reader *r, const char *directory, const char *name, const char *schema, const char *const *keys,
                    size_t count, const char *spare, Com_Json **out)
{
    turn_to(r, directory, name);
    void *bytes = nullptr;
    size_t size = 0;
    const int status = slurp(r, &bytes, &size);
    if (status != MOTECH_OK) return status;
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

/** Takes the joints as the fighter stands straight, the tags and the half of the body that aims. The names stay with the rig until
 *  the storage holds them. */
static int take_rig(Reader *r, const MoTechRig *rig)
{
    Pack_Fighter *f = r->out;
    if (rig->joint_count > MOTECH_SKELETON_MAX_JOINTS) return refuse(r, "needs 1 to %d joints", MOTECH_SKELETON_MAX_JOINTS);
    f->joints = calloc(rig->joint_count, sizeof *f->joints);
    f->bind = calloc(rig->joint_count, sizeof *f->bind);
    f->stance = calloc(rig->joint_count, sizeof *f->stance);
    f->upper = calloc(rig->joint_count, sizeof *f->upper);
    const bool placed_all = f->joints && f->bind && f->stance;
    if (!placed_all || !f->upper) return MOTECH_ERR_NOMEM;
    f->joint_count = (uint32_t)rig->joint_count;
    for (size_t i = 0; i < rig->joint_count; ++i) {
        const MoTechRigJoint *joint = &rig->joints[i];
        const MoTechPose own = game_pose(joint->position, joint->rotation);
        f->joints[i] = (MoTechSkeletonJoint){.name = joint->name, .parent = joint->parent};
        f->stance[i] = joint->parent < 0 ? own : placed(f->stance[joint->parent], own.position, own.rotation);
        f->upper[i] = (joint->masks & 1u) ? 1.0f : 0.0f;
    }
    for (size_t t = 0; t < PACK_TAG_COUNT; ++t) {
        const MoTechRigSocket *socket = &rig->sockets[t];
        const MoTechPose own = game_pose(socket->position, socket->rotation);
        f->tags[t] = (Pack_Tag){socket->joint, own.position, own.rotation};
    }
    return MOTECH_OK;
}

static int read_rig(Reader *r, const char *directory, MoTechRig *rig)
{
    void *bytes = nullptr;
    size_t size = 0;
    turn_to(r, directory, "rig.json");
    int status = slurp(r, &bytes, &size);
    if (status != MOTECH_OK) return status;
    MoTechPackFault fault = {0};
    status = told(r, motech_rig_read(bytes, size, &NAMES, rig, &fault), &fault);
    motech_vfs_free(bytes);
    return status == MOTECH_OK ? take_rig(r, rig) : status;
}

/* ---- clips.json and its tracks ---- */

/** Puts the names of the joints and the keys of the named moves into one block, in the space of the game. */
static int store(Reader *r, const MoTechClip *const sources[PACK_CLIP_COUNT])
{
    Pack_Fighter *f = r->out;
    size_t rows = 0;
    for (size_t c = 0; c < PACK_CLIP_COUNT; ++c) rows += (size_t)sources[c]->frames * f->joint_count;
    f->storage = malloc(rows * sizeof(float[KEY_FLOATS]) + (size_t)f->joint_count * PACK_ID_BYTES);
    if (!f->storage) return MOTECH_ERR_NOMEM;
    float (*keys)[KEY_FLOATS] = f->storage;
    for (size_t c = 0; c < PACK_CLIP_COUNT; ++c) {
        f->clips[c] = (Pack_Clip){sources[c]->frames, sources[c]->rate, sources[c]->loop, (const float (*)[KEY_FLOATS])keys};
        const size_t poses = (size_t)sources[c]->frames * f->joint_count;
        for (size_t k = 0; k < poses; ++k, ++keys) {
            const float *from = sources[c]->keys + k * KEY_FLOATS;
            const MoTechPose pose = game_pose(motech_vec3(from[0], from[1], from[2]), motech_quat(from[3], from[4], from[5], from[6]));
            memcpy(*keys, &pose.position, sizeof pose.position);
            memcpy(*keys + 3, &pose.rotation, sizeof pose.rotation);
        }
    }
    char (*names)[PACK_ID_BYTES] = (char (*)[PACK_ID_BYTES])keys;
    for (uint32_t j = 0; j < f->joint_count; ++j) {
        format_text(names[j], PACK_ID_BYTES, "%s", f->joints[j].name);
        f->joints[j].name = names[j];
    }
    return MOTECH_OK;
}

/** Finds the clip of each named move. A source move with only a number is no move of the game. A fighter that lacks a named one is
 *  refused, for no other clip shows that move. */
static int take_clips(Reader *r, const MoTechClips *clips, const MoTechClip *sources[PACK_CLIP_COUNT])
{
    for (size_t i = 0; i < clips->clip_count; ++i) {
        const int slot = Pack_MoveSlot(clips->clips[i].name);
        if (slot < 0) return refuse(r, "%s is no clip of a fighter", clips->clips[i].name);
        if (slot < PACK_CLIP_COUNT) sources[slot] = &clips->clips[i];
    }
    for (size_t c = 0; c < PACK_CLIP_COUNT; ++c)
        if (!sources[c]) return refuse(r, "the clip %s is missing, install the pack again", Pack_MoveNames[c]);
    return MOTECH_OK;
}

/** Finds the one clip that a bay plays. A preview document with another one is refused, for no page would show it. */
static int take_preview(Reader *r, const MoTechClips *clips, const MoTechClip **portrait)
{
    const char *name = Pack_MoveNames[PACK_CLIP_PORTRAIT];
    const MoTechClip *found = nullptr;
    for (size_t i = 0; i < clips->clip_count; ++i) {
        if (strcmp(clips->clips[i].name, name) != 0) return refuse(r, "a preview plays %s and not %s", name, clips->clips[i].name);
        found = &clips->clips[i];
    }
    if (!found) return refuse(r, "the clip %s is missing", name);
    *portrait = found;
    return MOTECH_OK;
}

/** Reads the tracks that a clip document names and then its clips, which the caller frees. */
static int read_tracks(Reader *r, const MoTechRig *rig, const void *document, size_t size, MoTechClips *clips)
{
    char tracks[MOTECH_RIG_PATH_MAX], listing[FILE_BYTES];
    int status = motech_clips_tracks(document, size, tracks, sizeof tracks);
    void *keys = nullptr;
    size_t keys_size = 0;
    format_text(listing, sizeof listing, "%s", r->file);
    if (status == MOTECH_OK) {
        format_text(r->file, sizeof r->file, "%s", tracks);
        status = slurp(r, &keys, &keys_size);
        if (status != MOTECH_OK) return status;
        format_text(r->file, sizeof r->file, "%s", listing);
    }
    /* A document that names no track file is refused for its own fault. An empty run of its bytes stands in for the tracks then. */
    MoTechClipFiles files = {document, size, document, 0};
    if (keys) {
        files.tracks = keys;
        files.tracks_size = keys_size;
    }
    MoTechPackFault fault = {0};
    status = told(r, motech_clips_read(&files, rig, clips, &fault), &fault);
    motech_vfs_free(keys);
    return status;
}

/** Reads the clip document that the reader names. */
static int read_listing(Reader *r, const MoTechRig *rig, MoTechClips *clips)
{
    void *bytes = nullptr;
    size_t size = 0;
    int status = slurp(r, &bytes, &size);
    if (status != MOTECH_OK) return status;
    status = read_tracks(r, rig, bytes, size, clips);
    motech_vfs_free(bytes);
    return status;
}

/** Reads the clips of the character. The portrait of its preview document, if it has one, takes the place of its own. */
static int read_clips(Reader *r, const char *directory, const char *preview, const MoTechRig *rig)
{
    const MoTechClip *sources[PACK_CLIP_COUNT] = {0};
    MoTechClips own = {0}, shown = {0};
    turn_to(r, directory, "clips.json");
    int status = read_listing(r, rig, &own);
    if (status == MOTECH_OK) status = take_clips(r, &own, sources);
    if (status == MOTECH_OK && preview[0]) {
        format_text(r->file, sizeof r->file, "%s", preview);
        status = read_listing(r, rig, &shown);
        if (status == MOTECH_OK) status = take_preview(r, &shown, &sources[PACK_CLIP_PORTRAIT]);
    }
    if (status == MOTECH_OK) status = store(r, sources);
    motech_clips_free(&shown);
    motech_clips_free(&own);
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

/** Takes the bones that MoTech read. Their shape comes from the model. */
static int take_bones(Pack_Fighter *f, const MoTechDoll *doll)
{
    f->bones = calloc(doll->bone_count, sizeof *f->bones);
    if (!f->bones) return MOTECH_ERR_NOMEM;
    f->bone_count = (uint32_t)doll->bone_count;
    for (size_t i = 0; i < doll->bone_count; ++i) {
        const MoTechDollBone *bone = &doll->bones[i];
        f->bones[i] = (Pack_DollBone){.joint = bone->joint, .parent = bone->parent, .anatomy = bone->anatomy, .mass = bone->mass,
                                      .strength = bone->strength};
    }
    return MOTECH_OK;
}

/** Reads ragdoll.json. */
static int read_doll(Reader *r, const char *directory, const MoTechRig *rig)
{
    void *bytes = nullptr;
    size_t size = 0;
    turn_to(r, directory, "ragdoll.json");
    int status = slurp(r, &bytes, &size);
    if (status != MOTECH_OK) return status;
    MoTechPackFault fault = {0};
    MoTechDoll doll = {0};
    status = told(r, motech_doll_read(bytes, size, rig, &doll, &fault), &fault);
    motech_vfs_free(bytes);
    return status == MOTECH_OK ? take_bones(r->out, &doll) : status;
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
    return Builtin_HasImage(path) || motech_vfs_exists(vfs, path);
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
    int status = document(r, directory, "gibs.json", "monkeywars.gibs/1", skinned, 3, "skin", &gibs);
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

static int read_model(Reader *r, const char *path, Pack_Model *model)
{
    format_text(r->file, sizeof r->file, "%s", path);
    const int status = Pack_ModelLoadPath(r->vfs, path, model);
    if (status != MOTECH_OK) {
        (void)refuse(r, "not a readable model (%s)", motech_status_name(status));
        return status;
    }
    if (model->bone_count != r->out->joint_count || !model->vertex_bones)
        return refuse(r, "its skin has %u joints where the rig has %u", (unsigned)model->bone_count, (unsigned)r->out->joint_count);
    model_to_game(model);
    return MOTECH_OK;
}

/** Reads the model of the bays, if the character has one. The rig draws both models with the bind of the first. */
static int read_preview(Reader *r, const char *path)
{
    if (!path[0]) return MOTECH_OK;
    const Pack_Model *model = &r->out->model;
    Pack_Model *shown = &r->out->preview_model;
    const int status = read_model(r, path, shown);
    if (status != MOTECH_OK) return status;
    if (!shown->vertex_count) return refuse(r, "it shows nothing");
    for (uint32_t b = 0; b < model->bone_count; ++b)
        for (size_t k = 0; k < 16; ++k)
            if (fabsf(shown->bind[b][k] - model->bind[b][k]) > BIND_SLACK)
                return refuse(r, "its joint %s is not bound as in the model of the matches", r->out->joints[b].name);
    return MOTECH_OK;
}

int Pack_FighterLoad(const MoTechVfs *vfs, const Pack_Character *character, Pack_Fighter *out, char *why, size_t capacity)
{
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Fighter){0};
    const bool told = why && capacity;
    if (!vfs || !character || !told) return MOTECH_ERR_INVALID;
    Reader r = {.vfs = vfs, .why = why, .capacity = capacity, .out = out};
    char directory[2 * PACK_ID_BYTES + 8];
    format_text(directory, sizeof directory, "data/%s/%s", character->pack, character->id);
    MoTechRig rig = {0};
    int status = read_rig(&r, directory, &rig);
    if (status == MOTECH_OK) status = read_clips(&r, directory, character->preview_clips, &rig);
    if (status == MOTECH_OK) status = read_rest(&r);
    if (status == MOTECH_OK) status = read_model(&r, character->model, &out->model);
    if (status == MOTECH_OK) status = read_preview(&r, character->preview_model);
    if (status == MOTECH_OK) status = read_doll(&r, directory, &rig);
    if (status == MOTECH_OK) status = read_body(&r, directory);
    if (status == MOTECH_OK) still(out);
    motech_rig_free(&rig);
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
    Pack_ModelFree(&fighter->preview_model);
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
