/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "anim_clip.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#define PACK_MAX_SECTIONS 64u
#define BONE_STRIDE 4u
#define INITIAL_STRIDE 20u
#define MOTION_HEADER_BYTES 32u
#define SAMPLE_RECORD_BYTES 16u

/* Every block a clip owns is counted, so a test can prove a failed decode left nothing behind. */
static atomic_long g_live_blocks;

static void *counted_calloc(size_t count, size_t size) {
    void *p = calloc(count, size);
    if (p != NULL) {
        atomic_fetch_add(&g_live_blocks, 1);
    }
    return p;
}

static void *counted_malloc(size_t size) {
    void *p = malloc(size);
    if (p != NULL) {
        atomic_fetch_add(&g_live_blocks, 1);
    }
    return p;
}

static void counted_free(void *p) {
    if (p != NULL) {
        atomic_fetch_sub(&g_live_blocks, 1);
        free(p);
    }
}

long pack_anim_live_blocks(void) {
    return atomic_load(&g_live_blocks);
}

static uint32_t rd32(const uint8_t *p, Pack_AnimByteOrder order) {
    if (order == PACK_ANIM_ORDER_BIG) {
        return ((uint32_t)p[0] << 24u) | ((uint32_t)p[1] << 16u) | ((uint32_t)p[2] << 8u) | (uint32_t)p[3];
    }
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

static uint16_t rd16(const uint8_t *p, Pack_AnimByteOrder order) {
    if (order == PACK_ANIM_ORDER_BIG) {
        return (uint16_t)(((uint32_t)p[0] << 8u) | (uint32_t)p[1]);
    }
    uint16_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

static float rdf(const uint8_t *p, Pack_AnimByteOrder order) {
    uint32_t bits = rd32(p, order);
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

/* A pack: word 0 = section count, word 1+i = offset of section i, word 1+count = end. On success *offsets holds count + 1
 * validated offsets (word aligned, ascending, inside length, past the table) read into the caller's array. */
static int pack_offsets(const uint8_t *data, size_t length, Pack_AnimByteOrder order, uint32_t minCount, uint32_t maxCount,
                        uint32_t *count, uint32_t *offsets) {
    if (length < 8u || length > UINT32_MAX) {
        return 0;
    }
    uint32_t n = rd32(data, order);
    if (n < minCount || n > maxCount) {
        return 0;
    }
    uint64_t table = ((uint64_t)n + 2u) * 4u;
    if (table > length) {
        return 0;
    }
    uint32_t previous = (uint32_t)table;
    for (uint32_t i = 0; i <= n; i++) {
        uint32_t offset = rd32(data + 4u + (size_t)i * 4u, order);
        if ((offset & 3u) != 0 || offset < previous || offset > length) {
            return 0;
        }
        offsets[i] = offset;
        previous = offset;
    }
    *count = n;
    return 1;
}

void pack_anim_clip_free(Pack_AnimClip *clip) {
    if (clip == NULL) {
        return;
    }
    counted_free(clip->bones);
    counted_free(clip->initial);
    counted_free(clip->translation);
    counted_free(clip->rotation);
    counted_free(clip->storage);
    counted_free(clip);
}

const char *pack_anim_status_name(Pack_AnimStatus status) {
    switch (status) {
    case PACK_ANIM_OK: return "ok";
    case PACK_ANIM_BAD_ARGUMENT: return "bad argument";
    case PACK_ANIM_BAD_PACK: return "resource pack table";
    case PACK_ANIM_BAD_BONES: return "bone index pairs";
    case PACK_ANIM_BAD_INITIAL: return "initial orientations";
    case PACK_ANIM_BAD_MOTION: return "motion pack";
    case PACK_ANIM_BAD_HEADER: return "motion header";
    case PACK_ANIM_BAD_CHANNELS: return "channel pack";
    case PACK_ANIM_BAD_REFERENCE: return "bone channel reference";
    case PACK_ANIM_OUT_OF_MEMORY: return "out of memory";
    }
    return "unknown";
}

/* One channel pack (count channels of frames records) at data[0, length): checks it and fills channels, copying the
 * samples to out, which has room for count * frames * 4 floats. */
static int decode_channels(const uint8_t *data, size_t length, Pack_AnimByteOrder order, uint32_t count, uint32_t frames,
                           Pack_AnimChannel *channels, float *out) {
    uint32_t offsets[PACK_ANIM_MAX_CHANNELS + 1u];
    if (length < 4u || rd32(data, order) != count) {
        return 0;
    }
    if (count == 0) {
        /* an empty pack still carries its table */
        return length >= 8u;
    }
    uint32_t n;
    if (!pack_offsets(data, length, order, count, count, &n, offsets)) {
        return 0;
    }
    uint64_t span = (uint64_t)frames * SAMPLE_RECORD_BYTES;
    for (uint32_t k = 0; k < count; k++) {
        if ((uint64_t)offsets[k] + span > offsets[k + 1u]) {
            return 0; /* the channel does not fit before the next one or the end */
        }
        float *samples = out + (size_t)k * frames * 4u;
        const uint8_t *src = data + offsets[k];
        for (size_t i = 0; i < (size_t)frames * 4u; i++) {
            samples[i] = rdf(src + i * 4u, order);
        }
        channels[k].samples = samples;
    }
    return 1;
}

/* What a clip file holds and where, checked against its length. */
typedef struct {
    Pack_AnimByteOrder order;
    const uint8_t *bones;   /* the records of the joints */
    const uint8_t *initial; /* the records of the initial orientations */
    const uint8_t *motion;
    uint32_t motionOffsets[4];
    uint32_t joints, frames, rotations, translations;
} ClipLayout;

static bool order_known(Pack_AnimByteOrder order) {
    return order == PACK_ANIM_ORDER_HOST || order == PACK_ANIM_ORDER_BIG;
}

/* A table of count records of stride bytes behind a header of the two numbers. */
static bool table_fits(const uint8_t *table, size_t length, Pack_AnimByteOrder order, uint32_t stride, uint32_t count) {
    return rd32(table, order) == stride && rd32(table + 4, order) == count && 8u + (uint64_t)count * stride <= length;
}

static Pack_AnimStatus read_tables(const uint8_t *data, const uint32_t *sec, ClipLayout *layout) {
    const uint8_t *bones = data + sec[1];
    const uint8_t *initial = data + sec[2];
    const size_t boneLength = sec[2] - sec[1];
    const size_t initialLength = sec[3] - sec[2];
    if (boneLength < 8u) {
        return PACK_ANIM_BAD_BONES;
    }
    const uint32_t joints = rd32(bones + 4, layout->order);
    if (joints == 0 || joints > PACK_ANIM_MAX_JOINTS ||
        !table_fits(bones, boneLength, layout->order, BONE_STRIDE, joints)) {
        return PACK_ANIM_BAD_BONES;
    }
    if (initialLength < 8u || !table_fits(initial, initialLength, layout->order, INITIAL_STRIDE, joints)) {
        return PACK_ANIM_BAD_INITIAL;
    }
    layout->joints = joints;
    layout->bones = bones + 8u;
    layout->initial = initial + 8u;
    return PACK_ANIM_OK;
}

/* The bytes of every sample of a clip. */
static uint64_t sample_bytes(const ClipLayout *layout) {
    return ((uint64_t)layout->rotations + layout->translations) * layout->frames * SAMPLE_RECORD_BYTES;
}

static Pack_AnimStatus read_motion(const uint8_t *motion, size_t length, ClipLayout *layout) {
    uint32_t *offsets = layout->motionOffsets;
    uint32_t count;
    if (!pack_offsets(motion, length, layout->order, 3u, 3u, &count, offsets) ||
        offsets[1] - offsets[0] < MOTION_HEADER_BYTES) {
        return PACK_ANIM_BAD_MOTION;
    }
    const uint8_t *header = motion + offsets[0];
    layout->motion = motion;
    layout->frames = rd32(header + 4, layout->order);
    layout->rotations = rd32(header + 16, layout->order);
    layout->translations = rd32(header + 20, layout->order);
    const bool timed = layout->frames > 0 && layout->frames <= PACK_ANIM_MAX_FRAMES;
    const bool counted =
        layout->rotations <= PACK_ANIM_MAX_CHANNELS && layout->translations <= PACK_ANIM_MAX_CHANNELS;
    if (!timed || !counted || sample_bytes(layout) > (uint64_t)PACK_ANIM_MAX_SAMPLE_BYTES) {
        return PACK_ANIM_BAD_HEADER;
    }
    return PACK_ANIM_OK;
}

static Pack_AnimStatus read_layout(const uint8_t *data, size_t length, Pack_AnimByteOrder order, ClipLayout *layout) {
    uint32_t sec[PACK_MAX_SECTIONS + 1u];
    uint32_t count;
    if (data == NULL || !order_known(order)) {
        return PACK_ANIM_BAD_ARGUMENT;
    }
    if (!pack_offsets(data, length, order, 6u, PACK_MAX_SECTIONS, &count, sec)) {
        return PACK_ANIM_BAD_PACK;
    }
    layout->order = order;
    const Pack_AnimStatus status = read_tables(data, sec, layout);
    return status == PACK_ANIM_OK ? read_motion(data + sec[5], sec[6] - sec[5], layout) : status;
}

/* A clip with room for everything the layout names, NULL when there is no memory. */
static Pack_AnimClip *make_clip(const ClipLayout *layout) {
    Pack_AnimClip *clip = counted_calloc(1, sizeof *clip);
    if (clip == NULL) {
        return NULL;
    }
    clip->jointCount = layout->joints;
    clip->frameCount = layout->frames;
    clip->translationCount = layout->translations;
    clip->rotationCount = layout->rotations;
    clip->bones = counted_calloc(layout->joints, sizeof *clip->bones);
    clip->initial = counted_calloc(layout->joints, sizeof *clip->initial);
    clip->translation = counted_calloc((size_t)layout->translations + 1u, sizeof *clip->translation);
    clip->rotation = counted_calloc((size_t)layout->rotations + 1u, sizeof *clip->rotation);
    clip->storage = counted_malloc((size_t)sample_bytes(layout) + sizeof(float));
    const bool joints = clip->bones != NULL && clip->initial != NULL;
    const bool channels = clip->translation != NULL && clip->rotation != NULL;
    if (!joints || !channels || clip->storage == NULL) {
        pack_anim_clip_free(clip);
        return NULL;
    }
    return clip;
}

/* A bone names a channel of its kind, or -1 for none. */
static bool channel_known(int16_t channel, uint32_t count) {
    const bool held = channel >= 0 && (uint32_t)channel < count;
    return held || channel == -1;
}

static Pack_AnimStatus read_joints(const ClipLayout *layout, Pack_AnimClip *clip) {
    const Pack_AnimByteOrder order = layout->order;
    for (uint32_t j = 0; j < layout->joints; j++) {
        const uint8_t *b = layout->bones + (size_t)j * BONE_STRIDE;
        int16_t t = (int16_t)rd16(b, order);
        int16_t r = (int16_t)rd16(b + 2, order);
        if (!channel_known(t, layout->translations) || !channel_known(r, layout->rotations)) {
            return PACK_ANIM_BAD_REFERENCE;
        }
        clip->bones[j].translation = t;
        clip->bones[j].rotation = r;
        const uint8_t *o = layout->initial + (size_t)j * INITIAL_STRIDE;
        for (int c = 0; c < 3; c++) {
            clip->initial[j].position[c] = rdf(o + (size_t)c * 4u, order);
        }
        for (int c = 0; c < 4; c++) {
            clip->initial[j].rotation[c] = (int16_t)rd16(o + 12u + (size_t)c * 2u, order);
        }
    }
    return PACK_ANIM_OK;
}

static Pack_AnimStatus read_channels(const ClipLayout *layout, Pack_AnimClip *clip) {
    const uint8_t *motion = layout->motion;
    const uint32_t *at = layout->motionOffsets;
    float *rotations = clip->storage + (size_t)layout->translations * layout->frames * 4u;
    if (!decode_channels(motion + at[1], at[2] - at[1], layout->order, layout->translations, layout->frames,
                         clip->translation, clip->storage) ||
        !decode_channels(motion + at[2], at[3] - at[2], layout->order, layout->rotations, layout->frames,
                         clip->rotation, rotations)) {
        return PACK_ANIM_BAD_CHANNELS;
    }
    return PACK_ANIM_OK;
}

Pack_AnimClip *pack_anim_clip_decode(const uint8_t *data, size_t length, Pack_AnimByteOrder order, Pack_AnimStatus *status) {
    ClipLayout layout = {0};
    Pack_AnimClip *clip = NULL;
    Pack_AnimStatus st = read_layout(data, length, order, &layout);
    if (st == PACK_ANIM_OK) {
        clip = make_clip(&layout);
        st = clip != NULL ? read_joints(&layout, clip) : PACK_ANIM_OUT_OF_MEMORY;
    }
    if (st == PACK_ANIM_OK) {
        st = read_channels(&layout, clip);
    }
    if (status != NULL) {
        *status = st;
    }
    if (st != PACK_ANIM_OK) {
        pack_anim_clip_free(clip);
        return NULL;
    }
    return clip;
}

/* The samples of one frame of a channel, NULL for a channel or a frame that the clip does not have. */
static const float *channel_frame(const Pack_AnimClip *clip, const Pack_AnimChannel *channels, uint32_t count, int index,
                                  uint32_t frame) {
    if (index < 0 || (uint32_t)index >= count || frame >= clip->frameCount) {
        return NULL;
    }
    return channels[index].samples + (size_t)frame * 4u;
}

const float *pack_anim_clip_translation(const Pack_AnimClip *clip, int index, uint32_t frame) {
    return clip != NULL ? channel_frame(clip, clip->translation, clip->translationCount, index, frame) : NULL;
}

const float *pack_anim_clip_rotation(const Pack_AnimClip *clip, int index, uint32_t frame) {
    return clip != NULL ? channel_frame(clip, clip->rotation, clip->rotationCount, index, frame) : NULL;
}

/* Truncation to a frame number. A value no frame can hold (or NaN) becomes 0 or a bound well past every clip, which
 * keep_inside then pulls in, where the original's cast would be undefined. */
static int32_t truncate_frame(float value) {
    if (!(value > -1.0e9f)) {
        return value != value ? 0 : -1000000000;
    }
    return value >= 1.0e9f ? 1000000000 : (int32_t)value;
}

/* floor of a float as the original computes it: truncation, one lower for a negative value with a fraction */
static int32_t floor_frame(float position) {
    if (position >= 0.0f) {
        return truncate_frame(position);
    }
    int32_t truncated = truncate_frame(position);
    return ((float)truncated == position) ? truncated : truncated - 1;
}

/* the original's round up of a loop start: truncation, one higher for a positive value with a fraction */
static int32_t loop_frame(float scaled) {
    if (scaled <= 0.0f) {
        return truncate_frame(scaled);
    }
    int32_t truncated = truncate_frame(scaled);
    return ((float)truncated == scaled) ? truncated : truncated + 1;
}

static uint32_t keep_inside(int32_t frame, uint32_t frames) {
    if (frame < 0) {
        return 0;
    }
    return (uint32_t)frame >= frames ? frames - 1u : (uint32_t)frame;
}

int pack_anim_frame_select(const Pack_AnimClip *clip, const Pack_AnimPlayState *state, Pack_AnimFrames *out) {
    const bool asked = state != NULL && out != NULL;
    if (!asked || clip == NULL || clip->frameCount == 0) {
        return 0;
    }
    const float scale = 1.0f;
    float position = state->framePosition;
    float count = (float)state->frameCount;
    int32_t loopStart = state->loopStart;
    float floorPosition = (float)(floor_frame(position));
    out->blend = position - floorPosition;

    int32_t current, next;
    if (loopStart == 0xFFFF) {
        loopStart = 0;
        current = floor_frame(position);
        if (count <= (float)current) {
            current = 0;
        }
        next = current + 1;
        if (count <= (float)next) {
            next = 0;
        }
    } else {
        current = floor_frame(position);
        if ((count - 1.0f) <= (float)current) {
            current = loop_frame((float)(uint32_t)loopStart * scale);
        }
        next = current + 1;
        if ((count - 1.0f) <= (float)next) {
            next = loop_frame((float)(uint32_t)loopStart * scale);
        }
    }
    out->rotationFirst = keep_inside(current, clip->frameCount);
    out->rotationNext = keep_inside(next, clip->frameCount);

    current = floor_frame(position);
    if (count <= (float)current) {
        current = loop_frame((float)loopStart * scale);
        next = current + 1;
    } else {
        next = current + 1;
    }
    if (count <= (float)next) {
        next = loop_frame((float)loopStart * scale);
    }
    out->translationFirst = keep_inside(current, clip->frameCount);
    out->translationNext = keep_inside(next, clip->frameCount);
    return 1;
}

int pack_anim_object_info_decode(const uint8_t *data, size_t length, Pack_AnimByteOrder order, Pack_AnimObjectInfo *out) {
    uint32_t sec[PACK_MAX_SECTIONS + 1u];
    uint32_t n;
    if (data == NULL || out == NULL || !order_known(order)) {
        return 0;
    }
    if (!pack_offsets(data, length, order, 1u, PACK_MAX_SECTIONS, &n, sec) || sec[1] - sec[0] < 0x20u) {
        return 0;
    }
    const uint8_t *record = data + sec[0];
    out->count = rd16(record + 0x1C, order);
    out->angle = rd16(record + 0x1E, order);
    return 1;
}
