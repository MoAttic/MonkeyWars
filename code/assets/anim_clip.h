/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native animation clip (Phase 2 Slice 2C): the expanded animation resource of an actor, decoded once into host order
 * descriptors on the native heap, so posing never walks the resource with raw pointer arithmetic.
 *
 * The input is the resource pack the game keeps after Polytrak2_RebuildExpandedAnimationResource, which is the buffer
 * Gastate_PrepareAnimationFrames used to walk:
 *   pack     word 0 = section count N, word 1+i = byte offset of section i, word 1+N = end; section i spans
 *            [offset i, offset i+1). At least six sections. Sections used here: 1, 2 and 5.
 *   section 1  strided table (stride 4, count joints) of bone index pairs: s16 translation channel, s16 rotation
 *              channel, -1 = no channel (the initial orientation is used)
 *   section 2  strided table (stride 20, count joints) of initial orientations: 3 floats position, 4 s16 rotation
 *              that read as value / 32767
 *   section 5  motion pack of three sections: 0 = 32 byte header (channels, frames, flags, duration, rotations,
 *              translations, frameCount, frameStep), 1 = translation channels, 2 = rotation channels.
 *              A channel pack is word 0 = channel count, word 1+k = byte offset of channel k (first offset
 *              ((count * 4 + 15) & ~7)), channel k = frames records of four floats (x y z pad, or x y z w).
 * Every length, alignment, count and offset is checked against the enclosing buffer before a field is written.
 * The pack is read in either host order (the game's resident copy) or big endian (bytes as the ROM stores them). */
#ifndef PACK_ASSETS_ANIM_CLIP_H
#define PACK_ASSETS_ANIM_CLIP_H
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PACK_ANIM_ORDER_HOST = 0,
    PACK_ANIM_ORDER_BIG = 1
} Pack_AnimByteOrder;

/* Caps that keep a corrupt count from asking for gigabytes. The largest clip of the game stays far below both. */
#define PACK_ANIM_MAX_JOINTS 256u
#define PACK_ANIM_MAX_CHANNELS 1024u
#define PACK_ANIM_MAX_FRAMES 8192u
#define PACK_ANIM_MAX_SAMPLE_BYTES (64u * 1024u * 1024u)

typedef struct {
    int16_t translation; /* index into Pack_AnimClip.translation, or -1 */
    int16_t rotation;    /* index into Pack_AnimClip.rotation, or -1 */
} Pack_AnimBonePair;

typedef struct {
    float position[3];
    int16_t rotation[4]; /* the quaternion times 32767 */
} Pack_AnimInitialOrientation;

typedef struct {
    float *samples; /* frameCount records of four floats, owned by the clip */
} Pack_AnimChannel;

typedef struct Pack_AnimClip {
    uint32_t jointCount;
    uint32_t frameCount;
    uint32_t translationCount;
    uint32_t rotationCount;
    Pack_AnimBonePair *bones;                /* jointCount */
    Pack_AnimInitialOrientation *initial;    /* jointCount */
    Pack_AnimChannel *translation;           /* translationCount */
    Pack_AnimChannel *rotation;              /* rotationCount */
    float *storage;                         /* every channel's samples in one block */
} Pack_AnimClip;

/* The reason a decode failed, for the load log. Zero means success. */
typedef enum {
    PACK_ANIM_OK = 0,
    PACK_ANIM_BAD_ARGUMENT,
    PACK_ANIM_BAD_PACK,
    PACK_ANIM_BAD_BONES,
    PACK_ANIM_BAD_INITIAL,
    PACK_ANIM_BAD_MOTION,
    PACK_ANIM_BAD_HEADER,
    PACK_ANIM_BAD_CHANNELS,
    PACK_ANIM_BAD_REFERENCE,
    PACK_ANIM_OUT_OF_MEMORY
} Pack_AnimStatus;

/* Decodes the pack at data. Returns NULL with every partial allocation freed when the pack is malformed or too large;
 * *status (when not NULL) says why. */
Pack_AnimClip *pack_anim_clip_decode(const uint8_t *data, size_t length, Pack_AnimByteOrder order, Pack_AnimStatus *status);
void pack_anim_clip_free(Pack_AnimClip *clip);
/* Heap blocks owned by live clips: 0 when every clip has been freed and every failed decode cleaned up. */
long pack_anim_live_blocks(void);
const char *pack_anim_status_name(Pack_AnimStatus status);

/* The samples of translation channel index at record frame, or NULL when either is out of range. */
const float *pack_anim_clip_translation(const Pack_AnimClip *clip, int index, uint32_t frame);
const float *pack_anim_clip_rotation(const Pack_AnimClip *clip, int index, uint32_t frame);

/* The two sample records and the blend a pose reads for one animation state. Frame arithmetic is the state's: see
 * pack_anim_frame_select. */
typedef struct {
    float blend;
    uint32_t rotationFirst, rotationNext;
    uint32_t translationFirst, translationNext;
} Pack_AnimFrames;

/* Animation state: the play head the game keeps next to the clip handle. */
typedef struct {
    float framePosition;
    int32_t frameCount;
    int32_t loopStart; /* 0xFFFF = does not loop */
} Pack_AnimPlayState;

/* The frame selection of Gastate_PrepareAnimationFrames, exactly as the original computes it, with the indices kept
 * inside [0, clip->frameCount). The original reads past the frame table when the play head is out of range, which is the
 * one place the result differs. Returns 0 (frames untouched) when clip is NULL or has no frames. */
int pack_anim_frame_select(const Pack_AnimClip *clip, const Pack_AnimPlayState *state, Pack_AnimFrames *frames);

/* Section 0 of the resource pack an animation object names: a 32 byte record whose last two halfwords are the effect
 * count (+0x1C) and the angle (+0x1E, a float in its high sixteen bits). data is the whole resource pack. */
typedef struct {
    uint16_t count;
    uint16_t angle;
} Pack_AnimObjectInfo;
int pack_anim_object_info_decode(const uint8_t *data, size_t length, Pack_AnimByteOrder order, Pack_AnimObjectInfo *out);
#endif
