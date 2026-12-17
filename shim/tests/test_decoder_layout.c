/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stddef.h>
#include <stdio.h>

#include "../../code/game/src/DATA/OVERLAYS/SEVEN/LINKTABLES/AUDIO_INITDECODESTREAM_DATA.c"

#define DecoderStorage __typeof__(g_audioInitdecodestreamDataConstantWords)
#define FIELD(field, type, offset) \
    _Static_assert(offsetof(DecoderStorage, field) == offset && \
                   __builtin_types_compatible_p(__typeof__(((DecoderStorage *)0)->field), type), #field)

FIELD(packedBitsLeft, unsigned short, 0);
FIELD(decodeBitBuffer, unsigned short, 2);
FIELD(decodeBitsLeft, unsigned short, 4);
FIELD(frameHeaderRead, signed short, 6);
FIELD(transformTablesInitialized, signed short, 8);
FIELD(decodedBlockCounter, unsigned short, 10);
FIELD(reserved, unsigned int[3], 12);
_Static_assert(sizeof(DecoderStorage) == 24 && _Alignof(DecoderStorage) == 4, "decoder backing slot");

int main(void)
{
    const unsigned char *bytes = (const unsigned char *)&g_audioInitdecodestreamDataConstantWords;
    for (size_t i = 0; i < sizeof(DecoderStorage); ++i) {
        if (bytes[i] != 0) {
            printf("FAIL US Rev 1 decoder startup byte %zu\n", i);
            return 1;
        }
    }
    puts("ok US Rev 1 decoder layout and initial bytes");
    return 0;
}
