/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The texture effect word (g_texturePaletteOverrideEnabled) starts as 1 in the data section and the intro backdrop clears it.
   With Skip Intro the boot goes straight to the title, so SetN64_UpdateGameMode runs the init of the skipped mode 4
   (SetN64_ResetMode4Effects), the last one before the title: left at 1 every CI palette is recoloured on the host and
   the Create Match Character Select preview draws as green and black noise. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/SESSION_HANDLER_AND_RENDER_STATE.H"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/BOOT_MODES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void SetN64_UpdateGameMode(void *session);

void (*n64c_callback_resolve(unsigned int token))(void) {
    assert(token == 0 && "the test rows hold no handler");
    return 0;
}

static unsigned int effect = 1;
static int boot_skip;
static int sequence_pending;
static int effect_calls;

/* The init the skipped mode 4 runs: it clears the effect (and the mode 4 state). */
void SetN64_ResetMode4Effects(void) {
    effect = 0;
    effect_calls++;
}
int n64c_menu_boot_skip(void) { return boot_skip; }
int n64c_menu_sequence_pending(void) { return sequence_pending; }
void n64c_menu_sequence_begin(void) {}
void n64c_menu_sequence_end(void) {}
void Control_DisableAllControllerPaks(void) {}
void SmXlate_SwitchScreen(s32 index) { (void)index; }
void Control_TickSnapshotCountdown(void) {}
s32 Control_IsSnapshotActive(void) { return 0; }
void SetN64_AdvanceBootOnPress(GameSession *session) { (void)session; }
void SetN64_UpdateFrameTiming(void *world) { (void)world; }
s32 Cinema_IsSequenceIdle(void) { return 1; }
s32 Cinema_IsSequenceActive(void) { return 0; }
void Cinema_RequestSequenceFade(void) {}
void CCinema_ProcessPendingTrack(void) {}
/* The first game frame puts the player's saved game settings back (code/ui/native_options_game.c): none here. */
void NativeOptions_BootGameSettings(void) {}

s32 g_attractTimeoutEnabled;
s32 g_sessionUpdateResetFlag;
int g_sessionUpdateCount;
int g_gameModeTransitionFrames;
char g_sessionUpdateHandlers[64 * 12];
f32 g_snapshotModeTransitionTimer;
float g_timedTransitionDurationScale;
Shared_World g_world;
Shared_Game g_gameSettings;
struct ControllerProfile g_combinedControllerProfile;

int main(void) {
    GameSession session;

    memset(&session, 0, sizeof session);
    session.mode = 0;
    session.target = 0;

    boot_skip = 0;
    effect = 1;
    SetN64_UpdateGameMode(&session);
    assert(effect == 1 && effect_calls == 0 && "a normal boot leaves the intro to clear the effect");

    boot_skip = 1;
    session.mode = 0;
    SetN64_UpdateGameMode(&session);
    assert(effect == 0 && effect_calls >= 1 && "Skip Intro runs the skipped mode 4 init that clears the effect");

    effect = 1;
    session.mode = 8;
    SetN64_UpdateGameMode(&session);
    assert(effect == 0 && "the title reached by Skip Intro starts clear too");

    /* The boot order is named once (PORT/BOOT_MODES.H): the skip and the press-to-advance read the same one. */
    assert(Boot_ModeAfter(BOOT_MODE_PAK_PROBE, 0) == BOOT_MODE_FIRST_LOGO);
    assert(Boot_ModeAfter(BOOT_MODE_FIRST_LOGO, 0) == BOOT_MODE_SECOND_LOGO);
    assert(Boot_ModeAfter(BOOT_MODE_FIRST_LOGO, 1) == BOOT_MODE_MEMORY_NOTICE);
    assert(Boot_ModeAfter(BOOT_MODE_MEMORY_NOTICE, 1) == BOOT_MODE_SECOND_LOGO);
    assert(Boot_ModeAfter(BOOT_MODE_SECOND_LOGO, 0) == BOOT_MODE_TITLE);
    assert(Boot_ModeAfter(BOOT_MODE_LEGAL, 0) == BOOT_MODE_FIRST_CINEMATIC);
    assert(Boot_ModeAfter(BOOT_MODE_FIRST_CINEMATIC, 0) == BOOT_MODE_INTERMISSION);
    assert(Boot_ModeAfter(BOOT_MODE_INTERMISSION, 0) == BOOT_MODE_LAST_CINEMATIC);
    assert(Boot_ModeAfter(BOOT_MODE_LAST_CINEMATIC, 0) == BOOT_MODE_TITLE);
    assert(Boot_ModeAfter(BOOT_MODE_TITLE, 0) < 0 && Boot_ModeAfter(BOOT_MODE_TRANSITION, 0) < 0);
    assert(Boot_ModeIsIntro(BOOT_MODE_LAST_CINEMATIC) && !Boot_ModeIsIntro(BOOT_MODE_LAST_CINEMATIC + 1));

    /* A skip aimed at any intro mode lands on the title, and one aimed past the intro is left alone. */
    boot_skip = 1;
    memset(&session, 0, sizeof session);
    session.mode = BOOT_MODE_TRANSITION;
    session.target = BOOT_MODE_INTERMISSION;
    SetN64_UpdateGameMode(&session);
    assert(session.target == BOOT_MODE_TITLE && "a transition into the intro is redirected to the title");
    session.target = 13;
    SetN64_UpdateGameMode(&session);
    assert(session.target == 13 && "a transition out of the intro is left alone");

    /* Skip Intro opens straight on the title and never past it: the pak probe goes to the title, and a title that is
       already up, the credits (16) and the arena modes are left alone. */
    memset(&session, 0, sizeof session);
    session.mode = BOOT_MODE_TRANSITION;
    session.target = BOOT_MODE_PAK_PROBE;
    SetN64_UpdateGameMode(&session);
    assert(session.target == BOOT_MODE_TITLE && "the pak probe boot target is the title");

    memset(&session, 0, sizeof session);
    session.mode = BOOT_MODE_TITLE;
    session.target = BOOT_MODE_TITLE;
    effect = 1;
    SetN64_UpdateGameMode(&session);
    assert(session.mode == BOOT_MODE_TITLE && session.target == BOOT_MODE_TITLE && effect == 0 &&
           "an up title stays the title with a clear texture effect");

    memset(&session, 0, sizeof session);
    session.mode = BOOT_MODE_TRANSITION;
    session.target = 16;
    SetN64_UpdateGameMode(&session);
    assert(session.target == 16 && "a transition to the credits is not turned into the title");

    memset(&session, 0, sizeof session);
    session.mode = 16;
    effect = 1;
    SetN64_UpdateGameMode(&session);
    assert(session.mode == 16 && effect == 1 && "a mode past the intro never runs the skip");

    boot_skip = 0;
    memset(&session, 0, sizeof session);
    session.mode = BOOT_MODE_TRANSITION;
    session.target = BOOT_MODE_INTERMISSION;
    SetN64_UpdateGameMode(&session);
    assert(session.target == BOOT_MODE_INTERMISSION && "with Skip Intro off the intro plays");

    printf("skip_intro_effect_guest64 ok\n");
    return 0;
}
