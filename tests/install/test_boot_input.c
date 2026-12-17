/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "RENDER/SESSION_HANDLER_AND_RENDER_STATE.H"
#include <stdio.h>
#include <string.h>
#if __SIZEOF_POINTER__ > 4
typedef struct {
    u32 rdram_bytes, rom_bytes, video_clock_hz;
} TestMemoryConfig;
extern int n64c_pi_open(const char *path);
extern int n64c_memory_open(const TestMemoryConfig *config);
extern void n64c_memory_close(void);
extern void *n64c_memory_ram(u32 physical, u32 bytes);
extern u32 n64c_guest_word(const void *host);
#endif

extern void SetN64_AdvanceBootOnPress(GameSession *session);
extern void SetN64_UpdateGameMode(void *session);
extern void n64c_menu_boot_start(void);
extern unsigned n64c_menu_input_serial(void);
extern void n64c_menu_title_press(unsigned serial);
extern int n64c_menu_title_take(void);
extern void n64c_menu_sequence_begin(void); extern void n64c_menu_sequence_end(void);
extern void Test_ConfigureBootOptions(int enable_skip);
extern void Test_OpenTitlePrompt(void);

#if __SIZEOF_POINTER__ > 4
#undef g_screenManager
u32 g_screenManager;
#else
ScreenManager *g_screenManager;
#endif
Shared_Game g_gameSettings;
Shared_World g_world;
_Alignas(SessionHandlerRow) char g_sessionUpdateHandlers[21 * sizeof(SessionHandlerRow)];
s32 g_introExitPending;
s32 g_expansionMemoryIntroEnabled;
s32 g_attractTimeoutEnabled;
s32 g_gameModeTransitionFrames;
s32 g_sessionUpdateCount;
s32 g_sessionUpdateResetFlag;
static int switched_to = -1;
static int paks_disabled;

void __cyg_profile_func_enter(void *fn, void *caller) { (void)fn; (void)caller; }
void __cyg_profile_func_exit(void *fn, void *caller) { (void)fn; (void)caller; }
u32 Defs_GetMemorySize(void) { return 0x800000U; }

void SmXlate_SwitchScreen(s32 index) { switched_to = index; }
void Control_DisableAllControllerPaks(void) { ++paks_disabled; }

void Control_TickSnapshotCountdown(void) {}
void SetN64_UpdateFrameTiming(void *session) { (void)session; }
void Textload_SetTextureEffect(unsigned int value) { (void)value; }
s32 g_mode4TextureEffectState;
static int cinema_idle = 1;
static int cinema_active;
static int cinema_fade_requests;
static int cinema_hard_ends;
s32 Cinema_IsSequenceIdle(void) { return cinema_idle; }
s32 Cinema_IsSequenceActive(void) { return cinema_active; }
s32 CCinema_ProcessPendingTrack(void) { return 0; }
void Cinema_RequestSequenceFade(void) { ++cinema_fade_requests; }
void Cinema_EndSequence(void) { ++cinema_hard_ends; }

static int skip_intro_routes(GameSession *session)
{
    enum { PAK_PROBE = 0, TITLE = 8, TRANSITION = 20 };
    for (int enabled = 0; enabled <= 1; ++enabled) {
        Test_ConfigureBootOptions(enabled);
        n64c_menu_boot_start();
        session->mode = TRANSITION;
        session->phase = 1;
        session->target = PAK_PROBE;
        paks_disabled = 0;
        const int target = enabled ? TITLE : PAK_PROBE;
        SetN64_UpdateGameMode(session);
        SetN64_UpdateGameMode(session);
        if (session->target != target || session->fastFade || paks_disabled != enabled ||
            n64c_menu_title_take()) {
            fputs("Skip Intro must route boot once and preserve the original fade.\n", stderr);
            return 1;
        }
        if (!enabled) n64c_menu_sequence_end();
        Test_OpenTitlePrompt();
        if (n64c_menu_title_take() != enabled || n64c_menu_title_take()) {
            fputs("Skip Intro must confirm the title only once when enabled.\n", stderr);
            return 1;
        }
        n64c_menu_sequence_end();
    }
    return 0;
}

static int arena_preview_fade_test(GameSession *session)
{
    int fail = 0;
    Test_ConfigureBootOptions(0);
    session->mode = 13;
    session->phase = 0;
    g_world.frozen = 0;
    cinema_idle = 0;
    cinema_active = 0;
    cinema_fade_requests = 0;
    cinema_hard_ends = 0;
    n64c_menu_sequence_begin();
    n64c_menu_title_press(n64c_menu_input_serial());
    SetN64_UpdateGameMode(session);
    if (cinema_fade_requests != 0 || cinema_hard_ends != 0) {
        fputs("Arena skip must wait until the preview sequence activates.\n", stderr);
        fail = 1;
    }
    cinema_active = 1;
    SetN64_UpdateGameMode(session);
    if (cinema_fade_requests != 1 || cinema_hard_ends != 0) {
        fputs("Arena preview skip must request the sequence fade, not hard-end it.\n", stderr);
        fail = 1;
    }
    SetN64_UpdateGameMode(session);
    if (cinema_fade_requests != 1 || cinema_hard_ends != 0) {
        fputs("Arena preview skip must clear after requesting fade once.\n", stderr);
        fail = 1;
    }
    cinema_idle = 1;
    cinema_active = 0;
    return fail;
}

int main(void)
{
    static GameSession session;
#if __SIZEOF_POINTER__ > 4
    const TestMemoryConfig mem_cfg = {8U << 20, 0x1000u, 48681812u};
    n64c_pi_open("/dev/zero");
    if (!n64c_memory_open(&mem_cfg)) {
        fputs("Failed to open 64-bit test RDRAM.\n", stderr);
        return 1;
    }
    ScreenManager *manager_ptr = (ScreenManager *)n64c_memory_ram(0x10000U, sizeof(ScreenManager));
    memset(manager_ptr, 0, sizeof(ScreenManager));
    manager_ptr->current = -1;
#define manager (*manager_ptr)
#else
    ScreenManager manager = {.current = -1};
#endif

    n64c_menu_boot_start();
    SetN64_AdvanceBootOnPress(&session);
    n64c_menu_title_press(n64c_menu_input_serial());
    SetN64_AdvanceBootOnPress(&session);
    if (switched_to != -1 || paks_disabled || session.phase || session.fastFade) {
        fputs("Boot input advanced before the screen manager existed.\n", stderr);
        return 1;
    }

#if __SIZEOF_POINTER__ > 4
    g_screenManager = n64c_guest_word(manager_ptr);
#else
    g_screenManager = &manager;
#endif
    SetN64_AdvanceBootOnPress(&session);
    n64c_menu_title_press(n64c_menu_input_serial());
    SetN64_AdvanceBootOnPress(&session);
    if (switched_to != -1 || paks_disabled || session.phase || session.fastFade) {
        fputs("Boot input advanced before the first screen opened.\n", stderr);
        return 1;
    }

    manager.current = 1;
    SetN64_AdvanceBootOnPress(&session);
    if (switched_to != -1 || paks_disabled || session.phase || session.fastFade) {
        fputs("Early boot input carried into the Pak screen.\n", stderr);
        return 1;
    }

    n64c_menu_title_press(n64c_menu_input_serial());
    SetN64_AdvanceBootOnPress(&session);
    SetN64_AdvanceBootOnPress(&session);
    if (switched_to != 2 || paks_disabled != 1 ||
        session.phase != 2 || session.target != 1 || session.fastFade) {
        fputs("A fresh Pak screen press must advance to the first logo once.\n", stderr);
        return 1;
    }
    session.mode = 1;
    session.phase = 1;
    session.target = -1;
    SetN64_AdvanceBootOnPress(&session);
    if (session.target != -1 || session.fastFade) {
        fputs("A Pak screen press must not advance the first logo.\n", stderr);
        return 1;
    }
    n64c_menu_title_press(n64c_menu_input_serial());
    SetN64_AdvanceBootOnPress(&session);
    if (session.phase != 2 || session.target != 4 || session.fastFade) {
        fputs("A fresh logo press must reach the next logo at the original fade speed.\n", stderr);
        return 1;
    }
    return skip_intro_routes(&session) || arena_preview_fade_test(&session);
}
