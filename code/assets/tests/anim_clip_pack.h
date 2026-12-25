/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Test builder for the expanded animation resource pack that code/assets/anim_clip.h decodes: seven sections, the
 * layout Polytrak2_RebuildExpandedAnimationResource and Polytrak2_ExpandAnimationTracks write. */
#ifndef N64C_TESTS_ANIM_CLIP_PACK_H
#define N64C_TESTS_ANIM_CLIP_PACK_H
#include "assets/anim_clip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef CHECK
#define CHECK(condition) do { \
    if (!(condition)) { (void)fprintf(stderr, "line %d: %s\n", __LINE__, #condition); exit(1); } \
} while (0)
#endif

#define JOINTS 5u
#define TRANSLATIONS 3u
#define ROTATIONS 2u
#define FRAMES 6u

typedef struct {
    uint8_t *buf;
    size_t pos, cap;
    Pack_AnimByteOrder order;
} Out;

static inline void put8(Out *o, uint8_t v) {
    CHECK(o->pos < o->cap);
    o->buf[o->pos++] = v;
}
static inline void put16(Out *o, uint16_t v) {
    if (o->order == PACK_ANIM_ORDER_BIG) {
        put8(o, (uint8_t)((uint32_t)v >> 8u));
        put8(o, (uint8_t)v);
    } else {
        uint8_t b[2];
        memcpy(b, &v, 2);
        put8(o, b[0]);
        put8(o, b[1]);
    }
}
static inline void put32(Out *o, uint32_t v) {
    if (o->order == PACK_ANIM_ORDER_BIG) {
        put16(o, (uint16_t)(v >> 16u));
        put16(o, (uint16_t)v);
    } else {
        uint8_t b[4];
        memcpy(b, &v, 4);
        for (int i = 0; i < 4; i++) {
            put8(o, b[i]);
        }
    }
}
static inline void putf(Out *o, float f) {
    uint32_t v;
    memcpy(&v, &f, 4);
    put32(o, v);
}
static inline void patch32(Out *o, size_t at, uint32_t v) {
    size_t keep = o->pos;
    o->pos = at;
    put32(o, v);
    o->pos = keep;
}
static inline void align8(Out *o) {
    while (o->pos & 7u) {
        put8(o, 0);
    }
}

static inline float sample(int kind, uint32_t channel, uint32_t frame, uint32_t component) {
    return (float)(kind * 1000 + (int)channel * 100 + (int)frame * 4 + (int)component) * 0.25f;
}

/* A pack of channels records per channel, as Polytrak2_ExpandAnimationTracks lays it out. */
static inline void put_channels(Out *o, int kind, uint32_t channels) {
    size_t base = o->pos;
    put32(o, channels);
    uint32_t first = (channels * 4u + 15u) & ~7u;
    for (uint32_t k = 0; k <= channels; k++) {
        put32(o, first + k * FRAMES * 16u);
    }
    while (o->pos < base + first) {
        put8(o, 0);
    }
    for (uint32_t k = 0; k < channels; k++) {
        for (uint32_t f = 0; f < FRAMES; f++) {
            for (uint32_t c = 0; c < 4; c++) {
                putf(o, sample(kind, k, f, c));
            }
        }
    }
}

/* the whole resource pack: seven sections */
static inline size_t build_pack(uint8_t *buf, size_t cap, Pack_AnimByteOrder order) {
    Out o = {buf, 0, cap, order};
    size_t table = 0;
    size_t starts[8];
    put32(&o, 7);
    table = o.pos;
    for (int i = 0; i < 8; i++) {
        put32(&o, 0);
    }
    align8(&o);
    for (int s = 0; s < 7; s++) {
        starts[s] = o.pos;
        switch (s) {
        case 1:
            put32(&o, 4);
            put32(&o, JOINTS);
            for (uint32_t j = 0; j < JOINTS; j++) {
                put16(&o, (uint16_t)(j == 0 ? -1 : (int)(j % TRANSLATIONS)));
                put16(&o, (uint16_t)(j == 1 ? -1 : (int)(j % ROTATIONS)));
            }
            break;
        case 2:
            put32(&o, 20);
            put32(&o, JOINTS);
            for (uint32_t j = 0; j < JOINTS; j++) {
                putf(&o, (float)j + 0.5f);
                putf(&o, (float)j * 2.0f);
                putf(&o, -(float)j);
                for (int c = 0; c < 4; c++) {
                    put16(&o, (uint16_t)(int16_t)(32767 - (int)j * 100 - c));
                }
            }
            break;
        case 5: {
            size_t mbase = o.pos;
            put32(&o, 3);
            size_t mtable = o.pos;
            for (int i = 0; i < 4; i++) {
                put32(&o, 0);
            }
            align8(&o);
            uint32_t offs[4];
            offs[0] = (uint32_t)(o.pos - mbase);
            put32(&o, 4);          /* channels */
            put32(&o, FRAMES);     /* frames */
            put32(&o, 0);          /* flags */
            putf(&o, 0.5f);        /* duration */
            put32(&o, ROTATIONS);
            put32(&o, TRANSLATIONS);
            putf(&o, (float)FRAMES);
            putf(&o, 1.0f);
            offs[1] = (uint32_t)(o.pos - mbase);
            put_channels(&o, 1, TRANSLATIONS);
            offs[2] = (uint32_t)(o.pos - mbase);
            put_channels(&o, 2, ROTATIONS);
            offs[3] = (uint32_t)(o.pos - mbase);
            for (int i = 0; i < 4; i++) {
                patch32(&o, mtable + (size_t)i * 4u, offs[i]);
            }
            break;
        }
        case 0: /* the animation object record: count at +0x1C, angle at +0x1E */
            for (int i = 0; i < 0x1C; i++) {
                put8(&o, 0);
            }
            put16(&o, 9);
            put16(&o, 0x3F80);
            break;
        default:
            for (int i = 0; i < 8; i++) {
                put8(&o, (uint8_t)(0x40 + s));
            }
            break;
        }
        align8(&o);
    }
    starts[7] = o.pos;
    for (int i = 0; i < 8; i++) {
        patch32(&o, table + (size_t)i * 4u, (uint32_t)starts[i]);
    }
    return o.pos;
}
#endif
