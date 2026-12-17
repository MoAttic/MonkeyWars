/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Timed_FinishPauseConfirmationTransition on the 64 bit build must pass the integer screen id
   stored in g_pauseTimedMenu->locked (10, 15, or 20) directly to SmXlate_SwitchScreen. Passing it
   through GUEST_PTR treats the small integer as an invalid RDRAM address and maps it to 0, opening
   shared template screen 0 instead of the destination frontend menu. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern s32 Timed_FinishPauseConfirmationTransition(s32 unused0, s32 unused1, s32 event);
extern s32 Timed_UpdateTimedScreen(void);
extern s32 Frontend_UpdateTimedTransition(void);

#define GUEST_BASE 0x80100000u

static struct {
    MenuRules rules;
} arena;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

N64cGuestPtr g_pauseTimedMenu;
MenuMatchGlobals g_frontendScreenStatus;
Shared_World g_world;

static s32 image_state;
static s32 switched_screen;
static int switch_calls;
static int music_disabled;
static int resource_restarted;

s32 Frontend_GetMenuImageState(void *menu) {
    assert(menu == &arena.rules);
    return image_state;
}

void Frontend_DrawMenuImage(void *menu) {
    assert(menu == &arena.rules);
}

void Frontend_AdvanceMenuImageTransition(s32 *menu) {
    assert((void *)menu == &arena.rules);
    image_state = 2;
}

void Frontend_RequestScreenMode(s32 mode) { (void)mode; }
void MarkMenuEventHandled(void) {}
void Pools_ResetActorPools(void *pools, s32 arg) { (void)pools; (void)arg; }
void Player_InitializePlayerPool(void *pool, s32 a, s32 b) { (void)pool; (void)a; (void)b; }
void Scene_LoadLevelResources(void *world, s32 id, s32 arg) {
    assert(world == &g_world);
    assert(id == 36);
    (void)arg;
}
s32 Cache_GetResourceActivityState(void) { return 0; }
void Cache_SetResourceActivityState(unsigned int state) {
    assert(state == 1);
    resource_restarted++;
}
void SmXlate_SwitchScreen(s32 index) {
    switched_screen = index;
    switch_calls++;
}
void SoundElement_DisableMusicGainOverride(void) { music_disabled++; }

/* The collaborators of Timed_UpdateTimedScreen. TIMED_QUIT_ELEMENT is the Quit Game choice of VERSION_US. */
enum { TIMED_QUIT_ELEMENT = 979 };
static s32 focused_element;
static int transition_started;
static int mock_quickmatch_origin;
Shared_Game g_gameSettings;
s16 Menu_GetFocusedElementId(void) { return (s16)focused_element; }
int SoundElement_GetMusicPlaybackEnabled(void) { return 0; }
void SoundElement_SetMusicPlaybackEnabled(s32 a) { (void)a; }
void Tsmos_DeactivateControllerState(void) {}
void Frontend_StartMenuImageTransition(MenuRules *menu) {
    assert(menu == &arena.rules);
    transition_started++;
}
void Random_SetMenuChoiceResult(s32 result) { (void)result; }
void Menu_ReturnToPreviousScreen(void) {}
ResidentEventHandlerEntry g_nodePairMenuEventTable[1];
int Menu_ResolveMatchExitScreen(int screen) {
    if (screen == 20 && mock_quickmatch_origin) {
        mock_quickmatch_origin = 0;
        return 3;
    }
    return screen;
}

static void check_destination(s32 target_screen) {
    memset(&g_frontendScreenStatus, 0, sizeof g_frontendScreenStatus);
    g_frontendScreenStatus.status[7] = 1;
    arena.rules.locked = target_screen;
    g_pauseTimedMenu.gword = GUEST_BASE;
    image_state = 1;
    switched_screen = -1;
    switch_calls = 0;
    music_disabled = 0;
    resource_restarted = 0;

    assert(Timed_FinishPauseConfirmationTransition(0, 0, 1) == 0);
    assert(switch_calls == 1);
    assert(switched_screen == target_screen);
    assert(g_frontendScreenStatus.status[7] == 0);
    assert(g_frontendScreenStatus.status[0] == 8);
    assert(resource_restarted == 1);
    assert(music_disabled == 1);
}

/* Quit Game on the pause menu reaches Timed_UpdateTimedScreen, which picks the destination screen from the controller
   mode. A multiplayer match (mode 0) opens the screen select (20), except after a Quickmatch match, which opens the
   main menu (3). The origin is the real exit case's input, here a mock that reads and clears one flag. */
static void check_quit_choice(s32 controller_mode, int quickmatch, s32 expected) {
    arena.rules.locked = -1;
    g_pauseTimedMenu.gword = GUEST_BASE;
    g_gameSettings.controllerMode = controller_mode;
    mock_quickmatch_origin = quickmatch;
    focused_element = TIMED_QUIT_ELEMENT;
    image_state = 0;
    transition_started = 0;

    assert(Timed_UpdateTimedScreen() == 0);
    assert(arena.rules.locked == expected);
    assert(transition_started == 1);
    assert(mock_quickmatch_origin == 0 || controller_mode != 0);
}

/* The cup continue confirmation (screen 33) reaches Frontend_UpdateTimedTransition, whose controller mode 0 choice is
   the same screen select exit and passes through the same Quickmatch exit case. */
enum { TIMED_TRANSITION_SWITCH_ELEMENT = 986 };
static void check_transition_choice(s32 controller_mode, int quickmatch, s32 expected) {
    g_gameSettings.controllerMode = controller_mode;
    mock_quickmatch_origin = quickmatch;
    focused_element = TIMED_TRANSITION_SWITCH_ELEMENT;
    switched_screen = -1;
    assert(Frontend_UpdateTimedTransition() == 0);
    assert(switched_screen == expected);
}

int main(void) {
    check_transition_choice(0, 0, 20);
    check_transition_choice(0, 1, 3);
    check_transition_choice(0, 0, 20);
    check_transition_choice(2, 0, 15);
    check_destination(10);
    check_destination(15);
    check_destination(20);
    check_quit_choice(0, 0, 20); /* a normal multiplayer match keeps the screen select */
    check_quit_choice(0, 1, 3);  /* a Quickmatch match returns to the main menu */
    check_quit_choice(0, 0, 20); /* and the Quickmatch origin did not outlive the exit */
    check_quit_choice(1, 0, 10); /* the other modes keep their screens */
    check_quit_choice(2, 0, 15);
    puts("pause_quit_guest64: ok");
    return 0;
}
