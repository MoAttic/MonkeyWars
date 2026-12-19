/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Leaving the Trials catalogue (src/FRONTEND/RESULTS/CTRIALCATALOGUE_SHOWTRIALOPTIONCHILDREN.c and
 * RESULTS_CREATERESULTSOPTIONSSCREEN.c, compiled with the game's flags). Results_CreateResultsOptionsScreen opens the
 * match display (Menu_InitializeOptionsScene: the selection scene, its actor pools and its viewport) in the one player
 * game modes 1, 3 and 4. Closing the screen only dropped the cinema sequence, so the display's viewport stayed live and
 * its rock texture tile drew over the main menu after Trials. Closing must release the display in the modes that
 * opened it, and in no other. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int CTrialCatalogue_CloseTrialOptionsScreen(void);
extern int Results_OptionsSceneInUse(void) __attribute__((weak)); /* weak: a build without it fails the check, not the link */

/* The screen is a guest word for one host block. Every other host value has no guest word. */
enum { SCREEN_WORD = 0x200 };
_Alignas(8) static unsigned char screen_block[0xB00];
#if __SIZEOF_POINTER__ > 4
struct { unsigned int gword; } g_trialCatalogueScreen = { SCREEN_WORD };
unsigned int n64c_guest_word(const void *host) { return host == screen_block ? SCREEN_WORD : 0; }
void *n64c_guest_pointer(unsigned int word) { return word == SCREEN_WORD ? (void *)screen_block : 0; }
#else
void *g_trialCatalogueScreen = screen_block;
#endif

/* The option block at g_gameOptions: byte 5 is the game mode. */
struct { int word0; unsigned char byte4; unsigned char mode; } g_gameOptions;

static int freed, controller_on, sequence_released, scene_released;
void Cache_FreeMemory(void *block) { freed += block == screen_block; }
void Tsmos_ActivateControllerState(void) { controller_on++; }
void Cinema_ReleaseSequenceContext(void) { sequence_released++; }
/* The real release drops the sequence first: the count of that call is part of what the fake keeps. */
void Menu_ReleaseOptionsScene(void)
{
    scene_released++;
    sequence_released++;
}
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

static int failed;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failed |= !ok;
}

static void leave_in_mode(int mode)
{
    freed = controller_on = sequence_released = scene_released = 0;
#if __SIZEOF_POINTER__ > 4
    g_trialCatalogueScreen.gword = SCREEN_WORD;
#else
    g_trialCatalogueScreen = screen_block;
#endif
    g_gameOptions.mode = (unsigned char)mode;
    CTrialCatalogue_CloseTrialOptionsScreen();
}

int main(void)
{
    char name[96];
    int mode;
    for (mode = 1; mode <= 4; mode++) {
        const int opened = mode != 2; /* Results_CreateResultsOptionsScreen opens the display in modes 1, 3 and 4 */
        leave_in_mode(mode);
        snprintf(name, sizeof name, "mode %d: the screen is freed and the controller handed back", mode);
        check(name, freed == 1 && controller_on == 1);
        snprintf(name, sizeof name, "mode %d: the match display is released %s", mode, opened ? "once" : "never");
        check(name, scene_released == (opened ? 1 : 0));
        snprintf(name, sizeof name, "mode %d: the cinema sequence is released exactly once", mode);
        check(name, sequence_released == 1);
        snprintf(name, sizeof name, "mode %d: the display is in use exactly when the screen opened it", mode);
        check(name, Results_OptionsSceneInUse != 0 && Results_OptionsSceneInUse() == opened);
    }
#if __SIZEOF_POINTER__ > 4
    check("the screen pointer is cleared", g_trialCatalogueScreen.gword == 0);
#else
    check("the screen pointer is cleared", g_trialCatalogueScreen == 0);
#endif
    return failed;
}
