/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Feeds every cheat code to Encoded_ApplyCheatCode, the code check of the entry screen. The twelve encoded strings come
   from the game's own G_ENCODEDCHEATTEXTANDHEADER.c. The flags and sounds are read from the game's own table
   g_menuCheatCodeData in G_MENUCHEATCODEDATA.c (argv[1]), so the test follows that data. Built for 32 bit pointers
   and for 64 bit guest words. Each code must set its index, or its flags, persist them and play its sound once.
   Near misses must change nothing. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CHEATCODE.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "TYPES.H"

#define COUNT 12
#define BLOB_GUEST 0x800E2110u
#define BLOB_SIZE 168

extern struct {
    unsigned int w0[3];
    unsigned char b1[BLOB_SIZE];
} g_encodedCheatTextAndHeaderUs;
extern s32 Encoded_ApplyCheatCode(void);

CheatCode g_encodedCheatDefinitions[COUNT];
u8 g_encodedCheatCode[100];
struct IntPair g_gameSettings;
s32 g_encodedCheatCharacterIndex;
int g_persistedOptionUnlockFlags;

static int soundCount;
static s32 lastSound;

s32 SoundElement_PlayFlatSound(s32 track) {
    soundCount++;
    lastSound = track;
    return 0;
}

size_t Libc_StringLength(const char *text) { return strlen(text); }

#if __SIZEOF_POINTER__ > 4
/* Guest memory is one arena so a 4 byte guest word maps to a host pointer and back. */
static unsigned char arena[BLOB_SIZE];
void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= BLOB_GUEST && word - BLOB_GUEST < sizeof arena);
    return arena + (word - BLOB_GUEST);
}
unsigned int n64c_guest_word(const void *host) {
    return (unsigned int)((const unsigned char *)host - arena) + BLOB_GUEST;
}
#endif

static unsigned parse_u32(const char *text) { return (unsigned)strtoul(text, 0, 16); }

/* Reads the twelve rows of g_menuCheatCodeData: code address, label address, flags, sound. */
static void load_table(const char *path, unsigned rows[COUNT][4]) {
    char line[256];
    int n = 0;
    int inside = 0;
    FILE *f = fopen(path, "r");
    assert(f);
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "g_menuCheatCodeData[12]")) {
            inside = 1;
            continue;
        }
        if (inside && line[0] == '}') break;
        if (inside) {
            const char *p = line;
            int k;
            for (k = 0; k < 4; k++) {
                p = strstr(p, "0x");
                assert(p);
                rows[n][k] = parse_u32(p + 2);
                p += 2;
            }
            n++;
        }
    }
    fclose(f);
    assert(n == COUNT);
}

static unsigned rows[COUNT][4];

static void install(void) {
    int i;
#if __SIZEOF_POINTER__ > 4
    memcpy(arena, g_encodedCheatTextAndHeaderUs.b1, BLOB_SIZE);
#endif
    for (i = 0; i < COUNT; i++) {
        unsigned off = rows[i][0] - BLOB_GUEST;
        assert(off < BLOB_SIZE);
#if __SIZEOF_POINTER__ > 4
        g_encodedCheatDefinitions[i].code.gword = rows[i][0];
#else
        g_encodedCheatDefinitions[i].code = g_encodedCheatTextAndHeaderUs.b1 + off;
#endif
        g_encodedCheatDefinitions[i].flags = (s32)rows[i][2];
        g_encodedCheatDefinitions[i].sound = (s32)rows[i][3];
    }
}

static const u8 *text_of(int i) {
#if __SIZEOF_POINTER__ > 4
    return (const u8 *)n64c_guest_pointer(rows[i][0]);
#else
    return (const u8 *)g_encodedCheatDefinitions[i].code;
#endif
}

static void enter(const char *plain) {
    memset(g_encodedCheatCode, 0, sizeof g_encodedCheatCode);
    strcpy((char *)g_encodedCheatCode, plain);
}

static void reset(void) {
    g_gameSettings.first = 0;
    g_gameSettings.second = 0;
    g_persistedOptionUnlockFlags = 0;
    g_encodedCheatCharacterIndex = 5;
    soundCount = 0;
    lastSound = 0;
}

int main(int argc, char **argv) {
    static const char *const expected[COUNT] = {
        "UBERNOODLE", "HOLASTICKBOY", "STOMPEM", "PIPSQUEAK", "IGOTABFA", "WHATSATEXTUREMAP",
        "HEEERESJUAN", "AAHGOO", "LIGHTSOUT", "FROOTSTRIPE", "BEWAREOBLIVIONISATHAND", "JANESWONDERFULWORLD",
    };
    char plain[64];
    int i, j;
    unsigned all = 0;

    assert(argc == 2);
    load_table(argv[1], rows);
    install();
    for (i = 0; i < COUNT; i++) {
        const u8 *enc = text_of(i);
        size_t len = strlen((const char *)enc);
        for (j = 0; j < (int)len; j++) plain[j] = (char)(enc[j] ^ j);
        plain[len] = 0;
        assert(strcmp(plain, expected[i]) == 0);
        reset();
        enter(plain);
        Encoded_ApplyCheatCode();
        printf("code %2d %-24s flags 0x%08X sound %u index %d settings 0x%08X\n", i, plain, rows[i][2], rows[i][3],
               (int)g_encodedCheatCharacterIndex, (unsigned)g_gameSettings.second);
        assert(g_encodedCheatCharacterIndex == i);
        assert((unsigned)g_gameSettings.second == rows[i][2]);
        assert((unsigned)g_persistedOptionUnlockFlags == rows[i][2]);
        assert(g_gameSettings.first == 0);
        assert(soundCount == 1 && lastSound == (s32)rows[i][3]);
        all |= rows[i][2];
    }
    /* Near misses change nothing and report no match. */
    for (i = 0; i < COUNT; i++) {
        const char *bad[4];
        char shorter[64], longer[64], lower[64];
        int k;
        strcpy(shorter, expected[i]);
        shorter[strlen(shorter) - 1] = 0;
        strcpy(longer, expected[i]);
        strcat(longer, "X");
        strcpy(lower, expected[i]);
        lower[0] = (char)(lower[0] + 32);
        bad[0] = shorter;
        bad[1] = longer;
        bad[2] = lower;
        bad[3] = "";
        for (k = 0; k < 4; k++) {
            reset();
            enter(bad[k]);
            Encoded_ApplyCheatCode();
            assert(g_encodedCheatCharacterIndex == -1);
            assert(g_gameSettings.second == 0 && g_persistedOptionUnlockFlags == 0 && soundCount == 0);
        }
    }
    /* Two codes in a row add their flags. */
    reset();
    enter("UBERNOODLE");
    Encoded_ApplyCheatCode();
    enter("STOMPEM");
    Encoded_ApplyCheatCode();
    assert((unsigned)g_gameSettings.second == 0x120u && (unsigned)g_persistedOptionUnlockFlags == 0x120u);
    printf("all twelve codes accepted, union of flags 0x%08X, %d bit pointers\n", all, (int)(8 * sizeof(void *)));
    return 0;
}
