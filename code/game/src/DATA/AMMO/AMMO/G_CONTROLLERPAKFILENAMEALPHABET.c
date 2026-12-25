#include "include_asm.h"

/* g_GControllerpakfilenamealphabetWords4_GControllerpakfilenamealphabet.CPP */
/* ROM-grounded data: rodata/writable/800E2850 */
unsigned int g_GControllerpakfilenamealphabetWords4[3] = {
    0x00000000, 0x00000000, 0x00000000,
};

/* g_controllerPakFilenameAlphabet_GControllerpakfilenamealphabet.CPP */
/* The table is read a byte at a time (the game indexes it as u8), so it is declared in bytes: the card name bytes are
 * the same on the big endian cartridge and on a little endian host. As halfwords the host read each byte at the other
 * end of its pair and wrote every note name with its low bit flipped, so the cartridge found none of them. The bytes
 * are the ones the halfwords held, high byte first. The last two bytes differ by version. */
unsigned char g_controllerPakFilenameAlphabet[] __attribute__((aligned(2))) = {
    0x00, '~',  '~',  '~',  '~',  '~',  '~',  '~',
    '~',  '~',  '~',  '~',  '~',  '~',  '~',  ' ',
    '0',  '1',  '2',  '3',  '4',  '5',  '6',  '7',
    '8',  '9',  'A',  'B',  'C',  'D',  'E',  'F',
    'G',  'H',  'I',  'J',  'K',  'L',  'M',  'N',
    'O',  'P',  'Q',  'R',  'S',  'T',  'U',  'V',
    'W',  'X',  'Y',  'Z',  '!',  '"',  '#',  '\'',
    '*',  '+',  ',',  '-',  '.',  '/',  ':',  '=',
    '?',  '@',
#if defined(VERSION_DE)
    0x00, 0x6D,
#endif
#if defined(VERSION_EU)
    0x00, 0x20,
#endif
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
    0x00, 0x12,
#endif
#if defined(VERSION_US)
    0x00, 0x5F,
#endif
};

#if defined(VERSION_US)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_EU_X)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_EU)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_DE)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_US_REV1)
/* bytes live in the preceding array */
#endif

/* 800E28A0.CPP */
/* ROM-grounded data: rodata/writable/800E28A0 */
unsigned int g_GControllerpakfilenamealphabetWords3[1] = {
    0x00000002,
};

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* ROM-grounded us-rev1 data; explicit withholding in other holders. */
unsigned int g_GControllerpakfilenamealphabetWords2[3] = {
    0x00002C00, 0x00000200, 0x00000001,
};
#endif

#if defined(VERSION_EU)
unsigned int k_GControllerpakfilenamealphabetEncodedWordsBlock1[3] = {
    0x00002C00, 0x00000200, 0x002BB820,
};
#endif

/* 800E28A4.CPP */
#if defined(VERSION_DE) || defined(VERSION_US)
unsigned int k_GControllerpakfilenamealphabetEncodedWords[3] = {
    0x00002C00, 0x00000200, 0x00000000,
};
#endif

/* 800E28A4_2.CPP */
unsigned int g_GControllerpakfilenamealphabetWords1[8] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0xFFFFFFFF, 0x00000000,
};

#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US)
unsigned int g_width320Height240MinusOneWords[3] = {
    0x00000140, 0x000000F0, 0xFFFFFFFF,
};
#endif

#if !(defined(VERSION_US_REV1))
/* bytes live in the preceding array */
#endif
