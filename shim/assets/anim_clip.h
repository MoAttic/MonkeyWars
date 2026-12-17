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
#ifndef N64C_ASSETS_ANIM_CLIP_H
#define N64C_ASSETS_ANIM_CLIP_H
#include <stddef.h>
#include <stdint.h>

typedef enum {
    N64C_ANIM_ORDER_HOST = 0,
    N64C_ANIM_ORDER_BIG = 1
} N64cAnimByteOrder;

/* Caps that keep a corrupt count from asking for gigabytes. The largest clip of the game stays far below both. */
#define N64C_ANIM_MAX_JOINTS 256u
#define N64C_ANIM_MAX_CHANNELS 1024u
#define N64C_ANIM_MAX_FRAMES 8192u
#define N64C_ANIM_MAX_SAMPLE_BYTES (64u * 1024u * 1024u)

typedef struct {
    int16_t translation; /* index into N64cAnimClip.translation, or -1 */
    int16_t rotation;    /* index into N64cAnimClip.rotation, or -1 */
} N64cAnimBonePair;

typedef struct {
    float position[3];
    int16_t rotation[4]; /* the quaternion times 32767 */
} N64cAnimInitialOrientation;

typedef struct {
    float *samples; /* frameCount records of four floats, owned by the clip */
} N64cAnimChannel;

typedef struct N64cAnimClip {
    uint32_t jointCount;
    uint32_t frameCount;
    uint32_t translationCount;
    uint32_t rotationCount;
    N64cAnimBonePair *bones;                /* jointCount */
    N64cAnimInitialOrientation *initial;    /* jointCount */
    N64cAnimChannel *translation;           /* translationCount */
    N64cAnimChannel *rotation;              /* rotationCount */
    float *storage;                         /* every channel's samples in one block */
} N64cAnimClip;

/* The reason a decode failed, for the load log. Zero means success. */
typedef enum {
    N64C_ANIM_OK = 0,
    N64C_ANIM_BAD_ARGUMENT,
    N64C_ANIM_BAD_PACK,
    N64C_ANIM_BAD_BONES,
    N64C_ANIM_BAD_INITIAL,
    N64C_ANIM_BAD_MOTION,
    N64C_ANIM_BAD_HEADER,
    N64C_ANIM_BAD_CHANNELS,
    N64C_ANIM_BAD_REFERENCE,
    N64C_ANIM_OUT_OF_MEMORY
} N64cAnimStatus;

/* Decodes the pack at data. Returns NULL with every partial allocation freed when the pack is malformed or too large;
 * *status (when not NULL) says why. */
N64cAnimClip *n64c_anim_clip_decode(const uint8_t *data, size_t length, N64cAnimByteOrder order, N64cAnimStatus *status);
void n64c_anim_clip_free(N64cAnimClip *clip);
/* Heap blocks owned by live clips: 0 when every clip has been freed and every failed decode cleaned up. */
long n64c_anim_live_blocks(void);
const char *n64c_anim_status_name(N64cAnimStatus status);

/* The samples of translation channel index at record frame, or NULL when either is out of range. */
const float *n64c_anim_clip_translation(const N64cAnimClip *clip, int index, uint32_t frame);
const float *n64c_anim_clip_rotation(const N64cAnimClip *clip, int index, uint32_t frame);

/* The two sample records and the blend a pose reads for one animation state. Frame arithmetic is the state's: see
 * n64c_anim_frame_select. */
typedef struct {
    float blend;
    uint32_t rotationFirst, rotationNext;
    uint32_t translationFirst, translationNext;
} N64cAnimFrames;

/* Animation state: the play head the game keeps next to the clip handle. */
typedef struct {
    float framePosition;
    int32_t frameCount;
    int32_t loopStart; /* 0xFFFF = does not loop */
} N64cAnimPlayState;

/* The frame selection of Gastate_PrepareAnimationFrames, exactly as the original computes it, with the indices kept
 * inside [0, clip->frameCount). The original reads past the frame table when the play head is out of range, which is the
 * one place the result differs. Returns 0 (frames untouched) when clip is NULL or has no frames. */
int n64c_anim_frame_select(const N64cAnimClip *clip, const N64cAnimPlayState *state, N64cAnimFrames *frames);

/* Section 0 of the resource pack an animation object names: a 32 byte record whose last two halfwords are the effect
 * count (+0x1C) and the angle (+0x1E, a float in its high sixteen bits). data is the whole resource pack. */
typedef struct {
    uint16_t count;
    uint16_t angle;
} N64cAnimObjectInfo;
int n64c_anim_object_info_decode(const uint8_t *data, size_t length, N64cAnimByteOrder order, N64cAnimObjectInfo *out);
#endif
