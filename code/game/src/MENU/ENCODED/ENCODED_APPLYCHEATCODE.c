#include "PORT/STORAGE_VIEW.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CHEATCODE.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Checks the entered code g_encodedCheatCode against the twelve cheat codes of g_encodedCheatDefinitions (each stored with
   every character xored with its index): for each one that matches, ors its flags into the cheat word of g_gameSettings,
   copies them to g_persistedOptionUnlockFlags, records its index in g_encodedCheatCharacterIndex (-1 when none) and plays its sound. */



extern CheatCode g_encodedCheatDefinitions[];
extern u8 g_encodedCheatCode[];


extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, struct IntPair)

extern s32 g_encodedCheatCharacterIndex;



s32 Encoded_ApplyCheatCode(void)
{
    u32 i;
    s32 j;
    s32 match;
    s32 hasSound; /* the code's sound is read before the match index is stored */
    struct IntPair *settings;
    u8 *code;

    g_encodedCheatCharacterIndex = -1;
    for (i = 0; i < 12; i++) {
#if __SIZEOF_POINTER__ > 4
        code = GUEST_GET(g_encodedCheatDefinitions[i].code, u8 *);
#else
#line 34
        code = g_encodedCheatDefinitions[i].code;
#endif
#line 35
        j = 0;
        if ((s32)Libc_StringLength((const char *)code) != (s32)Libc_StringLength((const char *)g_encodedCheatCode)) {
            match = 0;
        } else {
            for (;;) {
                if (j < (s32)Libc_StringLength((const char *)code)) {
                    if ((code[j] ^ j) != g_encodedCheatCode[j]) {
                        match = 0;
                        break;
                    }
                    j++;
                } else {
                    match = 1;
                    break;
                }
            }
        }
        if (match) {
            g_gameSettings.second |= g_encodedCheatDefinitions[i].flags;
            settings = &g_gameSettings;
            do {
                g_persistedOptionUnlockFlags = settings->second;
            } while (0);
            hasSound = g_encodedCheatDefinitions[i].sound != 0;
            g_encodedCheatCharacterIndex = i;
            if (hasSound) {
                SoundElement_PlayFlatSound((s16)g_encodedCheatDefinitions[i].sound);
            }
        }
    }
    return 0;
}

#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_HARNESS.H"
/* Each stored code is kept with every character xored with its index, so the code a player types is that text xored back.
 * Every code goes through the same check the entry screen runs, one at a time, so each one sets its own flags. */
int Encoded_ApplyEveryCheatCode(int *flags) {
    u32 i;
    s32 j;
    s32 matched = 0;
    u8 *code;

    for (i = 0; i < 12; i++) {
#if __SIZEOF_POINTER__ > 4
        code = GUEST_GET(g_encodedCheatDefinitions[i].code, u8 *);
#else
        code = g_encodedCheatDefinitions[i].code;
#endif
        for (j = 0; code[j] != 0 && j < 99; j++) {
            g_encodedCheatCode[j] = (u8)(code[j] ^ j);
        }
        g_encodedCheatCode[j] = 0;
        Encoded_ApplyCheatCode();
        if (g_encodedCheatCharacterIndex == (s32)i) {
            matched++;
        }
    }
    g_encodedCheatCode[0] = 0;
    *flags = g_gameSettings.second;
    return matched;
}
#endif
