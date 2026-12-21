#include "PORT/STORAGE_VIEW.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "TYPES.H"
#include "PORT/CHEATS.H"

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, struct MemoryUsageStats)

extern s8 g_profileSlotIndices[];
extern s32 Achieve_CountEarnedAchievements(s32);
extern int mwui_enable_all_cheats(void);

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define CREDITS_LINES g_creditsLocalizedLines[g_languageIndex]
#else
#define CREDITS_LINES g_creditsLocalizedLines[0]
#endif

enum { PROFILE_SLOTS = 4, PROFILE_STRIDE = 400, TOTAL_ALL = 40, CODE_BUTTONS = 0x433 };

/* The settings bit of each cheat, and the achievements that unlock it. */
static const s32 k_cheat_bit[CHEAT_COUNT] = {0x08000000, 0x10000000, 0x8, 0x20000000};
static const s32 k_cheat_need[CHEAT_COUNT] = {6, 10, 12, 14};

/* The code was entered since the screen opened. */
static int s_coded;

int Cheat_IsOn(int i) {
    return i >= 0 && i < CHEAT_COUNT && (g_gameSettings.value & k_cheat_bit[i]) != 0;
}

void Cheat_Set(int i, int on) {
    if (i < 0 || i >= CHEAT_COUNT || Cheat_Locked(i)) {
        return;
    }
    if (on) {
        g_gameSettings.value |= k_cheat_bit[i];
    } else {
        g_gameSettings.value &= ~k_cheat_bit[i];
    }
}

int Cheat_Need(int i) {
    return i >= 0 && i < CHEAT_COUNT ? k_cheat_need[i] : TOTAL_ALL;
}

int Cheat_Total(void) {
    s32 total = 0;
    s32 i;

    if (s_coded || mwui_enable_all_cheats()) {
        return TOTAL_ALL;
    }
    for (i = 0; i < PROFILE_SLOTS; i++) {
        if (g_profileSlotIndices[i * PROFILE_STRIDE] >= 0) {
            total += Achieve_CountEarnedAchievements(i);
        }
    }
    return total;
}

int Cheat_Locked(int i) {
    return i < 0 || i >= CHEAT_COUNT || Cheat_Total() < Cheat_Need(i);
}

int Cheat_Enter(unsigned buttons) {
    if (buttons != CODE_BUTTONS) {
        return 0;
    }
    s_coded = 1;
    return 1;
}

void Cheat_UnlockAll(void) {
    s_coded = 1;
}

int Cheat_Poll(void) {
    return Cheat_Enter((unsigned)g_combinedControllerProfile.buttons);
}

void Cheat_Reset(void) {
    s_coded = 0;
}

const char *Credits_Line(int i) {
    char *text;

    if (i < 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    text = GUEST_GET(GUEST_GET(CREDITS_LINES, __typeof__(CREDITS_LINES) *)[i], char *);
#else
    text = CREDITS_LINES[i];
#endif
    return text;
}
