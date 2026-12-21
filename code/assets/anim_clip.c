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

long native_anim_live_blocks(void) {
    return atomic_load(&g_live_blocks);
}

static uint32_t rd32(const uint8_t *p, NativeAnimByteOrder order) {
    if (order == NATIVE_ANIM_ORDER_BIG) {
        return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
    }
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

static uint16_t rd16(const uint8_t *p, NativeAnimByteOrder order) {
    if (order == NATIVE_ANIM_ORDER_BIG) {
        return (uint16_t)(((uint32_t)p[0] << 8) | (uint32_t)p[1]);
    }
    uint16_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

static float rdf(const uint8_t *p, NativeAnimByteOrder order) {
    uint32_t bits = rd32(p, order);
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

/* A pack: word 0 = section count, word 1+i = offset of section i, word 1+count = end. On success *offsets holds count + 1
 * validated offsets (word aligned, ascending, inside length, past the table) read into the caller's array. */
static int pack_offsets(const uint8_t *data, size_t length, NativeAnimByteOrder order, uint32_t minCount, uint32_t maxCount,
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

void native_anim_clip_free(NativeAnimClip *clip) {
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

const char *native_anim_status_name(NativeAnimStatus status) {
    switch (status) {
    case NATIVE_ANIM_OK: return "ok";
    case NATIVE_ANIM_BAD_ARGUMENT: return "bad argument";
    case NATIVE_ANIM_BAD_PACK: return "resource pack table";
    case NATIVE_ANIM_BAD_BONES: return "bone index pairs";
    case NATIVE_ANIM_BAD_INITIAL: return "initial orientations";
    case NATIVE_ANIM_BAD_MOTION: return "motion pack";
    case NATIVE_ANIM_BAD_HEADER: return "motion header";
    case NATIVE_ANIM_BAD_CHANNELS: return "channel pack";
    case NATIVE_ANIM_BAD_REFERENCE: return "bone channel reference";
    case NATIVE_ANIM_OUT_OF_MEMORY: return "out of memory";
    }
    return "unknown";
}

/* One channel pack (count channels of frames records) at data[0, length): checks it and fills channels, copying the
 * samples to out, which has room for count * frames * 4 floats. */
static int decode_channels(const uint8_t *data, size_t length, NativeAnimByteOrder order, uint32_t count, uint32_t frames,
                           NativeAnimChannel *channels, float *out) {
    uint32_t offsets[NATIVE_ANIM_MAX_CHANNELS + 1u];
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

NativeAnimClip *native_anim_clip_decode(const uint8_t *data, size_t length, NativeAnimByteOrder order, NativeAnimStatus *status) {
    NativeAnimStatus st = NATIVE_ANIM_OK;
    NativeAnimClip *clip = NULL;
    uint32_t sec[PACK_MAX_SECTIONS + 1u];
    uint32_t n;

    if (data == NULL || (order != NATIVE_ANIM_ORDER_HOST && order != NATIVE_ANIM_ORDER_BIG)) {
        st = NATIVE_ANIM_BAD_ARGUMENT;
        goto fail;
    }
    if (!pack_offsets(data, length, order, 6u, PACK_MAX_SECTIONS, &n, sec)) {
        st = NATIVE_ANIM_BAD_PACK;
        goto fail;
    }
    const uint8_t *bones = data + sec[1];
    size_t boneLen = sec[2] - sec[1];
    const uint8_t *initial = data + sec[2];
    size_t initialLen = sec[3] - sec[2];
    const uint8_t *motion = data + sec[5];
    size_t motionLen = sec[6] - sec[5];

    if (boneLen < 8u || rd32(bones, order) != BONE_STRIDE) {
        st = NATIVE_ANIM_BAD_BONES;
        goto fail;
    }
    uint32_t joints = rd32(bones + 4, order);
    if (joints == 0 || joints > NATIVE_ANIM_MAX_JOINTS || 8u + (uint64_t)joints * BONE_STRIDE > boneLen) {
        st = NATIVE_ANIM_BAD_BONES;
        goto fail;
    }
    if (initialLen < 8u || rd32(initial, order) != INITIAL_STRIDE || rd32(initial + 4, order) != joints ||
        8u + (uint64_t)joints * INITIAL_STRIDE > initialLen) {
        st = NATIVE_ANIM_BAD_INITIAL;
        goto fail;
    }

    uint32_t moff[4];
    uint32_t mn;
    if (!pack_offsets(motion, motionLen, order, 3u, 3u, &mn, moff) || moff[1] - moff[0] < MOTION_HEADER_BYTES) {
        st = NATIVE_ANIM_BAD_MOTION;
        goto fail;
    }
    uint32_t frames = rd32(motion + moff[0] + 4, order);
    uint32_t rotations = rd32(motion + moff[0] + 16, order);
    uint32_t translations = rd32(motion + moff[0] + 20, order);
    if (frames == 0 || frames > NATIVE_ANIM_MAX_FRAMES || rotations > NATIVE_ANIM_MAX_CHANNELS ||
        translations > NATIVE_ANIM_MAX_CHANNELS) {
        st = NATIVE_ANIM_BAD_HEADER;
        goto fail;
    }
    uint64_t sampleBytes = ((uint64_t)rotations + translations) * frames * SAMPLE_RECORD_BYTES;
    if (sampleBytes > NATIVE_ANIM_MAX_SAMPLE_BYTES) {
        st = NATIVE_ANIM_BAD_HEADER;
        goto fail;
    }

    clip = counted_calloc(1, sizeof *clip);
    if (clip == NULL) {
        st = NATIVE_ANIM_OUT_OF_MEMORY;
        goto fail;
    }
    clip->jointCount = joints;
    clip->frameCount = frames;
    clip->translationCount = translations;
    clip->rotationCount = rotations;
    clip->bones = counted_calloc(joints, sizeof *clip->bones);
    clip->initial = counted_calloc(joints, sizeof *clip->initial);
    clip->translation = counted_calloc((size_t)translations + 1u, sizeof *clip->translation);
    clip->rotation = counted_calloc((size_t)rotations + 1u, sizeof *clip->rotation);
    clip->storage = counted_malloc((size_t)sampleBytes + sizeof(float));
    if (clip->bones == NULL || clip->initial == NULL || clip->translation == NULL || clip->rotation == NULL ||
        clip->storage == NULL) {
        st = NATIVE_ANIM_OUT_OF_MEMORY;
        goto fail;
    }

    for (uint32_t j = 0; j < joints; j++) {
        const uint8_t *b = bones + 8u + (size_t)j * BONE_STRIDE;
        int16_t t = (int16_t)rd16(b, order);
        int16_t r = (int16_t)rd16(b + 2, order);
        if (t < -1 || (t >= 0 && (uint32_t)t >= translations) || r < -1 || (r >= 0 && (uint32_t)r >= rotations)) {
            st = NATIVE_ANIM_BAD_REFERENCE;
            goto fail;
        }
        clip->bones[j].translation = t;
        clip->bones[j].rotation = r;
        const uint8_t *o = initial + 8u + (size_t)j * INITIAL_STRIDE;
        for (int c = 0; c < 3; c++) {
            clip->initial[j].position[c] = rdf(o + (size_t)c * 4u, order);
        }
        for (int c = 0; c < 4; c++) {
            clip->initial[j].rotation[c] = (int16_t)rd16(o + 12u + (size_t)c * 2u, order);
        }
    }

    size_t perChannel = (size_t)frames * 4u;
    if (!decode_channels(motion + moff[1], moff[2] - moff[1], order, translations, frames, clip->translation, clip->storage) ||
        !decode_channels(motion + moff[2], moff[3] - moff[2], order, rotations, frames, clip->rotation,
                         clip->storage + (size_t)translations * perChannel)) {
        st = NATIVE_ANIM_BAD_CHANNELS;
        goto fail;
    }
    if (status != NULL) {
        *status = NATIVE_ANIM_OK;
    }
    return clip;

fail:
    native_anim_clip_free(clip);
    if (status != NULL) {
        *status = st;
    }
    return NULL;
}

const float *native_anim_clip_translation(const NativeAnimClip *clip, int index, uint32_t frame) {
    if (clip == NULL || index < 0 || (uint32_t)index >= clip->translationCount || frame >= clip->frameCount) {
        return NULL;
    }
    return clip->translation[index].samples + (size_t)frame * 4u;
}

const float *native_anim_clip_rotation(const NativeAnimClip *clip, int index, uint32_t frame) {
    if (clip == NULL || index < 0 || (uint32_t)index >= clip->rotationCount || frame >= clip->frameCount) {
        return NULL;
    }
    return clip->rotation[index].samples + (size_t)frame * 4u;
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

int native_anim_frame_select(const NativeAnimClip *clip, const NativeAnimPlayState *state, NativeAnimFrames *out) {
    if (clip == NULL || state == NULL || out == NULL || clip->frameCount == 0) {
        return 0;
    }
    const float scale = 1.0f;
    float position = state->framePosition;
    float count = (float)state->frameCount;
    int32_t loopStart = state->loopStart;
    float floorPosition = (float)floor_frame(position);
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

int native_anim_object_info_decode(const uint8_t *data, size_t length, NativeAnimByteOrder order, NativeAnimObjectInfo *out) {
    uint32_t sec[PACK_MAX_SECTIONS + 1u];
    uint32_t n;
    if (data == NULL || out == NULL || (order != NATIVE_ANIM_ORDER_HOST && order != NATIVE_ANIM_ORDER_BIG) ||
        !pack_offsets(data, length, order, 1u, PACK_MAX_SECTIONS, &n, sec) || sec[1] - sec[0] < 0x20u) {
        return 0;
    }
    const uint8_t *record = data + sec[0];
    out->count = rd16(record + 0x1C, order);
    out->angle = rd16(record + 0x1E, order);
    return 1;
}
