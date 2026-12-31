#include <math.h>
#include <string.h>

#include "include_asm.h"
#include "COMMON/LONE/MOTION_TRACK_DECODE_RANGE_END.H"
#include "COMMON/STREAM.H"
#include "GAME/SOUNDINFO.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "SYSTEM/BITARRAY_SAMPLE_EVALUATION.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "RENDER/GETPACKSECTION.H"
#include "PORT/ANIM_CLIP.H"
#include "ENGINE/ANIM/POLYTRAK2/POLYTRAK2_SAMPLEROTATIONTRACK.H"

extern s32 GetPackSectionSize(s32 *table, s32 index);

extern void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 t, CQuatern *from, CQuatern *to);

/* The definition takes the range as one 12 byte struct. Passed as three scalars on x86_64 the callee finds start 0 and delta equal to the base, so every quantized sample decodes wrong. */
extern f32 Polytrak2_ReadQuantizedFloatAndAdvance(uint64_t *stream, Polytrak2QuantizationRange range);

/** Gives a key position as a number whose frame a 32 bit index holds; no number plays the first frame. */
static f32 play_position(f32 position) {
    if (!isfinite(position)) {
        return 0.0f;
    }
    return fminf(fmaxf(position, -16777216.0f), 16777216.0f);
}

/** Gives the frame a loop restarts on: the loop start in keys, rounded up. */
static s32 loop_frame(u32 span, f32 rate) {
    const f32 scaled = play_position((f32)span * rate);

    return (s32)(scaled <= 0.0f ? truncf(scaled) : ceilf(scaled));
}

/** Keeps a frame inside the records a channel holds. */
static s32 keep_inside(s32 frame, s32 records) {
    if (frame < 0) {
        return 0;
    }
    return frame < records ? frame : records - 1;
}

/* Fills a three-float sample for an animation track: either the stored constant vector or a linear blend
 * of the two keys around the time. */
void Polytrak2_SampleVectorTrack(struct Anim *anim, s32 index, f32 time, CVector3 *out) {
    void *root = *(void **)anim->resource;
    void *tracks = GetPackSection(root, 5);
    AnimTrack *track = GetPackSection(tracks, 0);
    AnimKeyTable *keys = GetPackSection(root, 1);
    const s32 key = keys->entries[index].position;
    const f32 rate = track->rate;
    const f32 length = track->length;
    const f32 position = play_position(time * rate);
    const f32 frac = position - floorf(position);
    void *channels;
    const f32 *frames;
    const f32 *from;
    const f32 *to;
    f32 unit;
    u32 span;
    s32 records;
    s32 first;
    s32 second;

    if (key == -1) {
        u8 *table = GetPackSection(root, 2);
        const s32 offset = index * *(s32 *)(void *)table + 8;

        memcpy(out, table + offset, sizeof *out);
        return;
    }
    channels = GetPackSection(tracks, 1);
    frames = GetPackSection(channels, key);
    records = GetPackSectionSize(channels, key) / 16;
    if (records <= 0) {
        out->x = out->y = out->z = 0.0f;
        return;
    }
    span = (u32)anim->length;
    if (span == 0xFFFF) {
        span = 0;
    }
    first = (s32)(floorf(position));
    if (length <= (f32)first) {
        first = loop_frame(span, rate);
    }
    second = first + 1;
    if (length <= (f32)second) {
        second = loop_frame(span, rate);
    }
    from = frames + (size_t)keep_inside(first, records) * 4U;
    to = frames + (size_t)keep_inside(second, records) * 4U;
    unit = g_rotationTrackInterpolationUnit;
    out->x = (unit - frac) * from[0] + frac * to[0];
    out->y = (unit - frac) * from[1] + frac * to[1];
    out->z = (unit - frac) * from[2] + frac * to[2];
}

/* Fills a four-float keyframe sample for an animation track: either the stored constant pose or an
 * interpolation between the two keys around the time. */
void Polytrak2_SampleRotationTrack(struct Anim *anim, s32 index, f32 time, CQuatern *out) {
    void *root = *(void **)anim->resource;
    void *tracks = GetPackSection(root, 5);
    AnimTrack *track = GetPackSection(tracks, 0);
    const s32 key = ((KeyIndex *)(void *)((u8 *)GetPackSection(root, 1) + (size_t)index * 4U))->rotation;
    const f32 rate = track->rate;
    const f32 length = track->length;
    const f32 position = play_position(time * rate);
    void *channels;
    CQuatern *frames;
    u32 span;
    s32 records;
    s32 first;
    s32 second;

    if (key == -1) {
        u8 *table = GetPackSection(root, 2);
        const s32 offset = index * *(s32 *)(void *)table + 8;
        const s16 *entry = (const s16 *)(void *)(table + offset);
        const f32 scale = g_rotationTrackQuantizedComponentScale;

        out->x = (f32)entry[6] * scale;
        out->y = (f32)entry[7] * scale;
        out->z = (f32)entry[8] * scale;
        out->w = (f32)entry[9] * scale;
        return;
    }
    channels = GetPackSection(tracks, 2);
    frames = GetPackSection(channels, key);
    records = GetPackSectionSize(channels, key) / 16;
    if (records <= 0) {
        out->x = out->y = out->z = 0.0f;
        out->w = 1.0f;
        return;
    }
    span = (u32)anim->length;
    first = (s32)(floorf(position));
    if (span == 0xFFFF) {
        if (length <= (f32)first) {
            first = 0;
        }
        second = first + 1;
        if (length <= (f32)second) {
            second = 0;
        }
    } else {
        if (length - g_rotationTrackFirstFrameEndBias <= (f32)first) {
            first = loop_frame(span, rate);
        }
        second = first + 1;
        if (length - g_rotationTrackSecondFrameEndBias <= (f32)second) {
            second = loop_frame(span, rate);
        }
    }
    Graphu64_InterpolateQuaternionArc(out, position - floorf(position), frames + keep_inside(first, records),
                                      frames + keep_inside(second, records));
}

/** Reads 32 stream bits as the float they hold. */
static f32 read_float(uint64_t *bits) {
    const u32 word = Polytrak2_ReadBitsAndAdvance(bits, 32);
    f32 value;

    memcpy(&value, &word, sizeof value);
    return value;
}

void Polytrak2_DecodeScalarSamples(uint64_t *stream, float *samples, s32 count) {
    ScalarSampleOutput *out = (ScalarSampleOutput *)samples;
    uint64_t cursor = *stream;
    Polytrak2QuantizationRange quant;
    f32 first;
    f32 second;
    s32 i;

    if (g_motionTrackDecodeTranslation != 0) {
        first = read_float(&cursor);
        second = read_float(&cursor);
    } else {
        first = Polytrak2_UnpackUnitValue((f32)(Polytrak2_ReadBitsAndAdvance(&cursor, 6)), 6);
        second = Polytrak2_UnpackUnitValue((f32)(Polytrak2_ReadBitsAndAdvance(&cursor, 6)), 6);
        first = Polytrak2_ScaleToRange(first, g_motionTrackDecodeRangeStart, g_motionTrackDecodeRangeEnd);
        second = Polytrak2_ScaleToRange(second, g_motionTrackDecodeRangeStart, g_motionTrackDecodeRangeEnd);
    }
    quant.start = first;
    quant.delta = second - first;
    quant.value = Polytrak2_ReadBitsAndAdvance(&cursor, 6);
    for (i = 0; i < count; i++) {
        out[i].value = Polytrak2_ReadQuantizedFloatAndAdvance(&cursor, quant);
    }
    *stream = cursor;
}

/* Expand each encoded track, optionally smooth its four channels in place,
 * then normalize quaternion samples. */
extern void Bitarray_ExpandCurveSamples(uint64_t *stream, float *samples, int count);

static int count_within(s32 count, s32 most) {
    return count >= 0 && count <= most;
}

/** Gives 1 when the request names a decoder's shape and the frame counts fit the buffer it sizes. */
static int expansion_valid(const void *source, const AnimationSampleTable *buffer, s32 tracks, s32 channels, s32 radius) {
    const s32 frames = g_motionTrackRotationFrameCount;

    if (source == NULL || buffer == NULL) {
        return 0;
    }
    if (channels < 1 || channels > 4) {
        return 0;
    }
    if (!count_within(tracks, (s32)PACK_ANIM_MAX_CHANNELS) || !count_within(radius, (s32)PACK_ANIM_MAX_FRAMES) ||
        !count_within(frames, (s32)PACK_ANIM_MAX_FRAMES)) {
        return 0;
    }
    return count_within(g_motionTrackSourceFrameCount, frames);
}

/** Averages each component of a looping track over the frames within a radius of it, in place. */
static void smooth_track(f32 *values, s32 frames, s32 radius) {
    s32 component;
    s32 j;
    s32 offset;

    for (component = 0; component < 4; component++) {
        for (j = 0; j < frames; j++) {
            f32 total = 0.0f;

            for (offset = -radius; offset <= radius; offset++) {
                s32 frame = (j + offset) % frames;

                if (frame < 0) {
                    frame += frames;
                }
                total += values[frame * 4 + component];
            }
            values[j * 4 + component] = total / (f32)(radius * 2 + 1);
        }
    }
}

s32 Polytrak2_ExpandAnimationTracks(const void *source, AnimationSampleTable *buffer, s32 tracks, s32 channels, s32 radius, s32 encoding) {
    TrackSampleDecoder *decode;
    uint64_t stream;
    s32 i, j, k, frames;

    switch (encoding) {
    case 0:
        decode = Bitarray_ExpandCurveSamples;
        break;
    case 1:
        decode = Polytrak2_DecodeScalarSamples;
        break;
    case 2:
        decode = Bitarray_ReadStridedFloatSamples;
        break;
    default:
        return 0;
    }
    if (!expansion_valid(source, buffer, tracks, channels, radius)) {
        return 0;
    }
    frames = g_motionTrackRotationFrameCount;
    buffer->count = tracks;
    buffer->offsets[0] = (s32)(((u32)tracks * 4U + 15U) & ~7U);
    for (i = 0; i < tracks; i++) {
        buffer->offsets[i + 1] = buffer->offsets[i] + frames * 16;
    }
    stream = Polytrak2_ByteAddressToBitAddress(source);
    for (i = 0; i < tracks; i++) {
        f32 *values = GetPackSection(buffer, i);

        for (j = 0; j < channels; j++) {
            Polytrak2_ReadBitsAndAdvance(&stream, 31);
            decode(&stream, values + j, g_motionTrackSourceFrameCount);
            /* A damaged stream may hold any float: one that is no number would spread through every pose. */
            for (k = 0; k < g_motionTrackSourceFrameCount; k++) {
                if (!isfinite(values[k * 4 + j])) {
                    values[k * 4 + j] = 0.0f;
                }
            }
        }
    }
    if (channels != 4) {
        return 1;
    }
    for (i = 0; i < tracks; i++) {
        f32 *values = GetPackSection(buffer, i);

        if (radius != 0 && frames > 0) {
            smooth_track(values, frames, radius);
        }
        for (j = 0; j < frames; j++) {
            Graphu64_NormalizeQuaternion(values + (size_t)j * 4U);
        }
    }
    return 1;
}
