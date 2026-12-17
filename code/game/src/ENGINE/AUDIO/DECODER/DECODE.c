#include "include_asm.h"
#include "COMMON/LLDIVRESULT.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
#include "TYPES.H"
#include "AUDIO/decode.H"


static inline void Audio_SignExtend(u16 *value, u16 width, s16 signExtend) {
    if (signExtend && ((s16)*value & gPackedSignBits[width])) {
        *value |= ~gPackedBitMasks[width];
    }
}

/* Reads count packed width-bit samples from the 16-bit word stream into out (the bit reader keeps the
   current word in gPackedWord and its unread bit count in gPackedBitsLeft); signExtend widens negative samples. */
u16 Audio_ReadPackedSamples(u16 *out, u16 width, u16 count, s16 signExtend, DecodeState *stream) {
    s16 i;
    u16 need;

    if (gPackedBitsLeft == 0) {
#if __SIZEOF_POINTER__ > 4
        u16 *cursor = GUEST_GET(stream->cursor, u16 *);
#else
#line 21
        u16 *cursor = stream->cursor;
#endif
#line 22
        *(volatile u16 *)&gPackedWord = *cursor;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(stream->cursor, cursor + 1);
#else
#line 23
        stream->cursor = cursor + 1;
#endif
#line 24
        gPackedBitsLeft = 16;
    }
    for (i = 0; i < count; i++) {
        if (gPackedBitsLeft >> 16) gPackedWord = 0;
        if (gPackedBitsLeft < width) {
            need = width - gPackedBitsLeft;
            {
                u16 high = gPackedWord & gPackedBitMasks[gPackedBitsLeft];
                out[i] = high << need;
            }
            {
#if __SIZEOF_POINTER__ > 4
                u16 *cursor = GUEST_GET(stream->cursor, u16 *);
#else
#line 35
                u16 *cursor = stream->cursor;
#endif
#line 36
                gPackedWord = *cursor;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(stream->cursor, cursor + 1);
#else
#line 37
                stream->cursor = cursor + 1;
#endif
#line 38
            }
            {
                s32 low = (gPackedWord >> (16 - need)) & gPackedBitMasks[need];
                out[i] |= low;
            }
            Audio_SignExtend(&out[i], width, signExtend);
            gPackedBitsLeft = 16 - need;
        } else {
            {
                s32 low = (gPackedWord >> (gPackedBitsLeft - width)) & gPackedBitMasks[width];
                out[i] = low;
            }
            Audio_SignExtend(&out[i], width, signExtend);
            gPackedBitsLeft -= width;
        }
    }
    return 1;
}

/* Copies a dictionary phrase's samples to out; returns how many. */
static inline s16 Audio_CopyPhrase(DecodePhrase *phrase, u16 *out) {
    s16 j;
    for (j = 0; j < phrase->count; j++) {
        out[j] = phrase->samples[j].value;
    }
    return j;
}
s32 Audio_DecodeHuffmanSamples(DecodeBlock *blocks, u16 *samples, s16 sampleCount,
                               s16 *blocksDone, DecodeState *stream) {
    u16 node;
    s16 block, output;
    DecodeTable *table;
    DecodeNode *tree;
    u16 value;
    s32 mask, high;
    u16 topbit;
    s32 dictOffset;
    u16 next;

    node = 0;
    block = 0;
    *blocksDone = 0;
#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(blocks->table, DecodeTable *);
#else
#line 80
    table = blocks->table;
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
    tree = GUEST_GET(table->tree, DecodeNode *);
#else
#line 81
    tree = table->tree;
#endif
#line 82
    output = 0;
    if (sampleCount > 0) {
        do {
            if (g_audioDecodeBitsLeft != 0) {
                g_audioDecodeBitsLeft--;
                topbit = g_audioDecodeBitBuffer & 0x8000;
                g_audioDecodeBitBuffer <<= 1;
                if (topbit) {
                    mask = tree[(s16)node].second;
                } else {
                    mask = tree[(s16)node].first;
                }
                if (tree[(s16)mask].first == 0x800) {
                    value = tree[(s16)mask].second;
                    mask = value & 0xF00;
                    node = 0;
                    if (mask == 0 || mask == 0xF00) {
                        samples[(s16)output] = value;
                        output++;
                    } else if ((s16)value == 2304) {
                        value = g_audioDecodeBitBuffer;
                        if (Audio_ReadPackedSamples(&g_audioDecodeBitBuffer, table->width, 1, 0, stream) == 0) {
                            return -1;
                        }
                        mask = (s16)output;
                        output++;
                        high = g_audioDecodeBitBuffer;
                        next = g_audioDecodeBitsLeft;
                        g_audioDecodeBitBuffer = high << (16 - next);
                        samples[(s16)mask] = value | (high >> next);
                    } else if (mask == 0xA00) {
                        dictOffset = (value & 0xFF) * sizeof(DecodePhrase);
#if __SIZEOF_POINTER__ > 4
                        output += Audio_CopyPhrase(GUEST_PTR((dictOffset + ((s32)GUEST_GET_WORD(table->phrases))), DecodePhrase *),
#else
#line 114
                        output += Audio_CopyPhrase((DecodePhrase *)(dictOffset + (s32)table->phrases),
#endif
#line 115
                                                   &samples[output]);
                    } else if (mask == 0xB00) {
                        while ((s16)output < sampleCount) {
                            samples[(s16)output++] = 0;
                        }
                        while (sampleCount >= blocks[(s16)block].start +
                                       blocks[(s16)block].length) {
                            block++;
                            (*blocksDone)++;
                        }
                        return sampleCount;
                    }
                    if ((s16)output >= blocks[(s16)block].start +
                                       blocks[(s16)block].length) {
                        block++;
                        (*blocksDone)++;
#if __SIZEOF_POINTER__ > 4
                        table = GUEST_GET(blocks[(s16)block].table, DecodeTable *);
#else
#line 131
                        table = blocks[(s16)block].table;
#endif
#line 132
#if __SIZEOF_POINTER__ > 4
                        tree = GUEST_GET(table->tree, DecodeNode *);
#else
#line 132
                        tree = table->tree;
#endif
#line 133
                    }
                } else {
                    node = mask;
                }
            } else {
                if (Audio_ReadPackedSamples(&g_audioDecodeBitBuffer, 16, 1, 0, stream) == 0) {
                    return -1;
                }
                g_audioDecodeBitsLeft += 16;
            }
        } while ((s16)output < sampleCount);
    }
    return (s16)output;
}

s32 Audio_DecodeFrame(DecodeState *stream) {
    DecodeBlock *block = g_audioDecodeBlock;
    s16 done;
    s16 i;
    s32 count;

    if (g_audioDecodeFrameHeaderRead == 0) {
        g_audioDecodeFrameHeaderRead = 1;
        if ((s16)Audio_ReadPackedSamples(stream->frame, 6, 16, 0, stream) <= 0) {
            return -1;
        }
        block->offset += 96;
        for (i = 0; i < 16; i++) {
            g_audioDecodeScaleTable[i] = stream->frame[i];
        }
        while (block->kind != 0) {
            block++;
        }
    } else {
        s16 value;
        count = (s16)Audio_DecodeHuffmanSamples(block, stream->frame, 16, &done, stream);
        if (count != 16) {
            return -1;
        }
        value = done;
        block += value;
        for (i = 0; i < 16; i++) {
            value = g_audioDecodeScaleTable[i];
            stream->frame[i] += value;
            g_audioDecodeScaleTable[i] = stream->frame[i];
        }
    }
    count = (s16)Audio_DecodeHuffmanSamples(block, stream->frame + 80, 256, &done, stream);
    if (count == 256) {
        block += done;
        return 1;
    }
    return -1;
}
