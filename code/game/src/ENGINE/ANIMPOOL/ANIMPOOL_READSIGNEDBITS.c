#include "COMMON/OBJRECAT5F14.H"
#include "TYPES.H"
#include "PORT/GAME_FAIL.H"
#include "ENGINE/ANIMPOOL/ANIMPOOL_READSIGNEDBITS.H"

void AnimPool_InitializeBitReader(BitReader *reader, void *data) {
    reader->data = data;
    reader->bitPos = 0;
}

s32 CBitReader_ReadBits(BitReader *reader, s32 bitCount);

s32 AnimPool_ReadSignedBits(BitReader *reader, s32 bitCount) {
    u32 val;

    val = (u32)CBitReader_ReadBits(reader, bitCount);
    if (bitCount > 0 && bitCount < 32 && (val & (1U << (u32)(bitCount - 1))) != 0U) {
        val |= ~0U << (u32)bitCount;
    }
    return (s32)val;
}

/** Reads bitCount bits (LSB first) from the bitstream at reader, advancing its bit position. */
s32 CBitReader_ReadBits(BitReader *reader, s32 bitCount) {
    s32 bitPos;
    s32 i;
    u32 result;

    if (bitCount > 32) {
        G_Fatal("CBitReader_ReadBits: %d bits do not fit a word", (int)bitCount);
    }
    i = 0;
    result = 0U;
    if (bitCount > 0) {
        do {
            bitPos = reader->bitPos;
            const u32 byte = *(((u8 *)(reader->data)) + ((u32)bitPos >> 3U));
            result |= ((byte >> ((u32)bitPos & 7U)) & 1U) << (u32)i;
#line 43
            i += 1;
            reader->bitPos = (s32) (bitPos + 1);
        } while (i < bitCount);
    }
    return (s32)result;
}
