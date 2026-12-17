/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Results_MarkLinkedTrialsAvailable (src/FRONTEND/RESULTS/RESULTS_MARKLINKEDTRIALSAVAILABLE.c,
 * compiled with the game's flags) takes the trial entry index in its pointer typed parameter. The 64 bit text asked
 * n64c_guest_word for the word of that number as if it were a host pointer. The call answers zero for a number that
 * lies in no guest memory, so every entry read the unlock row of trial 0. The key the unit hands to
 * Achieve_CopyPreset must be the entry index in every mode. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct Preset Preset;
extern void Results_MarkLinkedTrialsAvailable(void *);

/* Two guest words for the two records the unit reaches through them. Every other host value has no guest word. */
enum { SETTINGS_WORD = 0x100, SCREEN_WORD = 0x200 };
_Alignas(8) unsigned char g_gameSettings[0x400];
#define settings_block g_gameSettings
_Alignas(8) static unsigned char screen_block[0xB00];
#if __SIZEOF_POINTER__ > 4
struct { unsigned int gword; } g_trialCatalogueScreen = { SCREEN_WORD };
#else
void *g_trialCatalogueScreen = screen_block;
#endif
signed char g_activeProfileCharacterSelections[8 * 150];

#if __SIZEOF_POINTER__ > 4
unsigned int n64c_guest_word(const void *host)
{
    if (host == settings_block) return SETTINGS_WORD;
    if (host == screen_block) return SCREEN_WORD;
    return 0;
}
void *n64c_guest_pointer(unsigned int word)
{
    if (word == SETTINGS_WORD) return settings_block;
    if (word == SCREEN_WORD) return screen_block;
    return 0;
}
#endif

static int last_key = -1, calls;
static unsigned char preset_row[42];
Preset *Achieve_CopyPreset(int key, int row, int column)
{
    (void)row, (void)column;
    last_key = key;
    calls++;
    return (Preset *)preset_row;
}
int Defs_TestBit(void *bits, int index) { (void)bits, (void)index; return 0; }
void Defs_SetBitValue(unsigned char *bits, int index, int found) { (void)bits, (void)index, (void)found; }
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

static int failed;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failed |= !ok;
}

int main(void)
{
    int mode, index;
    static const int modes[] = { 0, 1, 2, 3, 4 };
    char name[48];
    for (mode = 0; mode < 5; mode++) {
        for (index = 1; index < 36; index += 17) {
            settings_block[0xD] = (unsigned char)modes[mode];
            last_key = -1;
            Results_MarkLinkedTrialsAvailable((void *)(uintptr_t)index);
            snprintf(name, sizeof name, "mode_%d_entry_%d_key", mode, index);
            check(name, last_key == index);
        }
    }
    check("every_call_reached_the_preset", calls == 15);
    return failed;
}
