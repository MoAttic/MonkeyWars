/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native file pickers and the first run screen loop: while com_noDialog refuses them they return false at once and
 * never reach the OS dialog, a path that does not fit is refused, and a quit during a dialog stays on the event queue
 * while a late answer is still safe. A dialog left open past the hang watchdog's limit is no hang. The install screen
 * lists the supported versions one a line and takes the window out of fullscreen before the picker can open. The SDL
 * dialog call is wrapped, so no desktop portal is needed. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_dialog.h>
#include <stdio.h>
#include <string.h>

#include "packaging/native/inst.h"
#include "qcommon/com_format.h"
#include "sys/sys_crash.h"
#include "sys/sys_first_run.h"
#include "sys/sys_prepack.h"
#include "sys/sys_public.h"

static int failures;
static int dialog_calls;
static const char *answer;
static bool answer_late;
static SDL_DialogFileCallback late_callback;
static void *late_userdata;
/* The slow dialog runs under a one second hang limit on a clock the test steps: each pass of the dialog's loop moves it
 * STEP_MS, and the pick comes SLOW_ANSWER_MS after the last frame. */
enum { CLOCK_START_MS = 1000, STEP_MS = 400, SLOW_ANSWER_MS = 2000 };
static bool answer_slow;
static int slow_waited_ms;
static SDL_AtomicInt fake_now = {CLOCK_START_MS};
/* The watchdog's wait: the condition and lock it parked on, the clock it parked at and one post for each park. */
static SDL_Condition *watch_wake;
static SDL_Mutex *watch_lock;
static SDL_AtomicInt parked_at;
static SDL_Semaphore *parked;

static void check(bool ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* The watchdog's clock and timed wait, wrapped: the wait ends only when the test steps the clock or stops the watchdog. */
Uint64 fake_ticks_ms(void) __asm__("__wrap_SDL_GetTicks");
Uint64 fake_ticks_ms(void) {
    return (Uint64)SDL_GetAtomicInt(&fake_now);
}

bool fake_watch_wait(SDL_Condition *wake, SDL_Mutex *lock, Sint32 milliseconds)
    __asm__("__wrap_SDL_WaitConditionTimeout");
bool fake_watch_wait(SDL_Condition *wake, SDL_Mutex *lock, Sint32 milliseconds) {
    (void)milliseconds;
    watch_wake = wake;
    watch_lock = lock;
    (void)SDL_SetAtomicInt(&parked_at, SDL_GetAtomicInt(&fake_now));
    SDL_SignalSemaphore(parked);
    SDL_WaitCondition(wake, lock);
    return true;
}

/* Returns once the watchdog has judged the deadline at this time and parked again. A hang ends the process instead. */
static void await_watchdog(int at) {
    do
        SDL_WaitSemaphore(parked);
    while (SDL_GetAtomicInt(&parked_at) != at);
}

static void step_clock(void) {
    SDL_LockMutex(watch_lock);
    const int at = SDL_AddAtomicInt(&fake_now, STEP_MS) + STEP_MS;
    SDL_SignalCondition(watch_wake);
    SDL_UnlockMutex(watch_lock);
    await_watchdog(at);
}

/* The dialog's loop drains the queue once a pass: an empty queue ends the drain, and time moves there. */
bool real_poll_event(SDL_Event *event) __asm__("__real_SDL_PollEvent");
bool fake_poll_event(SDL_Event *event) __asm__("__wrap_SDL_PollEvent");
bool fake_poll_event(SDL_Event *event) {
    const bool queued = real_poll_event(event);
    if (!queued && answer_slow && slow_waited_ms < SLOW_ANSWER_MS) {
        step_clock();
        slow_waited_ms += STEP_MS;
        if (slow_waited_ms >= SLOW_ANSWER_MS) {
            const char *const picked[] = {"/tmp/pick.z64", nullptr};
            late_callback(late_userdata, picked, -1);
        }
    }
    return queued;
}

/* The wrapped SDL call: counts the dialogs and answers like a user who picked answer, or cancelled when it is null. A
 * late answer holds the callback and closes the window instead. */
void fake_dialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window,
                 const SDL_DialogFileFilter *filters, int nfilters, const char *default_location,
                 bool allow_many) __asm__("__wrap_SDL_ShowOpenFileDialog");
void fake_dialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window,
                 const SDL_DialogFileFilter *filters, int nfilters, const char *default_location, bool allow_many) {
    (void)window;
    (void)filters;
    (void)nfilters;
    (void)default_location;
    (void)allow_many;
    ++dialog_calls;
    if (answer_late) {
        late_callback = callback;
        late_userdata = userdata;
        SDL_Event quit = {.type = SDL_EVENT_QUIT};
        check(SDL_PushEvent(&quit), "the quit is queued");
        return;
    }
    if (answer_slow) {
        late_callback = callback;
        late_userdata = userdata;
        return;
    }
    const char *const picked[] = {answer, nullptr};
    const char *const none[] = {nullptr};
    callback(userdata, answer ? picked : none, -1);
}

/* The window and the prepack screen the picker file links against. The screen presses the scripted buttons. */
static SysPrepackAction script[4];
static int script_length, shown;
static char last_notice[512], last_names[512], last_labels[512], last_primary[64];

/* The window's fullscreen state, and what it was when the screen last showed. */
static bool fullscreen, fullscreen_shown, fullscreen_refused;

bool Sys_GetDisplayInfo(Sys_DisplayInfo *info) {
    *info = (Sys_DisplayInfo){.fullscreen = fullscreen};
    return true;
}
bool Sys_SetFullscreen(bool on) {
    if (fullscreen_refused)
        return false;
    fullscreen = on;
    return true;
}

SDL_Window *Sys_Window(void) { return nullptr; }
void Sys_PrepackAscii(char *out, size_t capacity, const char *text) {
    Com_Text(out, capacity, "%s", text);
}
SysPrepackAction Sys_PrepackShow(const SysPrepackScreen *screen) {
    Com_Text(last_notice, sizeof last_notice, "%s", screen->notice ? screen->notice : "");
    Com_Text(last_names, sizeof last_names, "%s", screen->detail ? screen->detail : "");
    Com_Text(last_labels, sizeof last_labels, "%s", screen->aside ? screen->aside : "");
    Com_Text(last_primary, sizeof last_primary, "%s", screen->primary);
    check(screen->install && screen->title && screen->list_title && !screen->secondary && !screen->hint, "the install screen");
    fullscreen_shown = fullscreen;
    return shown < script_length ? script[shown++] : SYS_PREPACK_SECONDARY;
}

static int imports;

static bool import_second(const char *rom_path, char *err, size_t err_cap, void *ctx) {
    (void)ctx;
    check(!strcmp(rom_path, "/tmp/pick.z64"), "the picked ROM is imported");
    if (++imports > 1)
        return true;
    Com_Text(err, err_cap, "bad ROM");
    return false;
}

static void pickers(void) {
    char path[256] = "stale";
    answer = "/tmp/pick.z64";

    Sys_DialogsRefuse(true);
    check(!Sys_PickRomDialog(path, sizeof path) && !path[0] && dialog_calls == 0, "a refused ROM picker opens no dialog");

    Com_Text(path, sizeof path, "stale");
    check(!Sys_PickControllerPakDialog(path, sizeof path) && !path[0] && dialog_calls == 0,
          "a refused pak picker opens no dialog");

    Sys_DialogsRefuse(false);
    check(Sys_PickRomDialog(path, sizeof path) && !strcmp(path, "/tmp/pick.z64") && dialog_calls == 1,
          "an allowed ROM picker opens the dialog and returns the pick");
    answer = nullptr;
    check(!Sys_PickRomDialog(path, sizeof path) && dialog_calls == 2, "a cancelled pick is false");

    Sys_DialogsRefuse(true);
    check(!Sys_PickRomDialog(path, sizeof path) && dialog_calls == 2, "refusing again stops the dialog again");
    Sys_DialogsRefuse(false);
    check(!Sys_PickRomDialog(nullptr, sizeof path) && !Sys_PickRomDialog(path, 0) && dialog_calls == 2, "no buffer");
}

static void long_paths(void) {
    static char long_path[8192], out[8192];
    memset(long_path, 'a', sizeof long_path - 1);
    answer = long_path;
    long_path[4095] = '\0';
    check(Sys_PickRomDialog(out, sizeof out) && strlen(out) == 4095, "the longest path is returned whole");
    check(!Sys_PickRomDialog(out, 4095) && !out[0], "a path that does not fit the caller is refused");
    long_path[4095] = 'a';
    long_path[4096] = '\0';
    check(!Sys_PickRomDialog(out, sizeof out) && !out[0], "a path past the picker's limit is refused, never cut");
}

static void quit_during_a_dialog(void) {
    char path[256];
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    answer_late = true;
    check(!Sys_PickRomDialog(path, sizeof path) && !path[0], "a quit ends the pick");
    answer_late = false;
    check(SDL_HasEvent(SDL_EVENT_QUIT), "the quit is still queued");
    const char *const picked[] = {"/tmp/late.z64", nullptr};
    late_callback(late_userdata, picked, -1);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

/* The real watchdog: a dialog that outlasts its limit would end this process with SIGABRT. */
static void slow_dialog_is_no_hang(void) {
    char path[256];
    parked = SDL_CreateSemaphore(0);
    check(parked != nullptr, "the watchdog can park");
    Sys_CrashWatchHangs(1, nullptr);
    Sys_CrashFrame();
    await_watchdog(CLOCK_START_MS);
    answer_slow = true;
    check(Sys_PickRomDialog(path, sizeof path) && !strcmp(path, "/tmp/pick.z64"), "a slow pick is returned");
    check(slow_waited_ms == SLOW_ANSWER_MS, "the pick outlasted the hang limit");
    answer_slow = false;
    Sys_CrashWatchHangs(0, nullptr);
    SDL_DestroySemaphore(parked);
}

static const InstDump dumps[] = {
    {.label = "USA v1.1", .cart = "NRWE", .revision = 1, .supported = true},
    {.label = "USA v1.0", .cart = "NRWE", .revision = 0, .supported = true},
    {.label = "Europe", .cart = "NRWP", .supported = true},
    {.label = "Europe multi-language", .cart = "NRWX", .supported = true},
    {.label = "Germany", .cart = "NRWD", .supported = true},
    {.label = "Japan", .cart = "NRWJ", .supported = false},
};
enum { DUMPS = sizeof dumps / sizeof dumps[0] };

static void catalog_names(void) {
    char name[SYS_ROM_SERIAL_MAX];
    Sys_RomSerial(&dumps[3], name, sizeof name);
    check(!strcmp(name, "NUS-NRWX-EUR"), "a catalog name");
    const InstDump odd = {.cart = "NR"};
    Sys_RomSerial(&odd, name, sizeof name);
    check(!strcmp(name, "NUS-NR-UNK"), "a short cartridge id names no region");
}

static void first_run_loop(void) {
    check(Sys_FirstRunPromptRom(dumps, DUMPS, nullptr, nullptr, nullptr) == SYS_FIRST_RUN_FAILED,
          "no import call is refused");
    check(Sys_FirstRunPromptRom(nullptr, 0, nullptr, import_second, nullptr) == SYS_FIRST_RUN_FAILED,
          "no dumps is refused");
    for (int i = 0; i < 3; ++i)
        script[i] = SYS_PREPACK_PRIMARY;
    script_length = 3;
    shown = 0;
    answer = "/tmp/pick.z64";
    fullscreen = true;
    check(Sys_FirstRunPromptRom(dumps, DUMPS, "old notice", import_second, nullptr) == SYS_FIRST_RUN_IMPORTED &&
              imports == 2 && shown == 2,
          "a refused ROM shows the screen again until one imports");
    check(!fullscreen_shown && fullscreen, "the screen shows in a window and fullscreen comes back once a ROM is in");
    check(!strcmp(last_notice, "bad ROM") && !strcmp(last_primary, "Click to install Rage Wars"), "the screen words");
    check(!strcmp(last_names, "NUS-NRWE-USA\nNUS-NRWE-USA\nNUS-NRWP-EUR\nNUS-NRWX-EUR\nNUS-NRWD-NOE"),
          "the supported catalog names, one a line");
    check(!strcmp(last_labels, "v1.1\nv1.0\nEurope\nEurope multi-language\nGermany"), "the version of each, one a line");

    shown = script_length = 0;
    check(Sys_FirstRunPromptRom(dumps, DUMPS, nullptr, import_second, nullptr) == SYS_FIRST_RUN_LEFT && !fullscreen_shown && !fullscreen,
          "quit ends the screen and leaves the window");
    check(Sys_FirstRunPromptRom(dumps, DUMPS, nullptr, import_second, nullptr) == SYS_FIRST_RUN_LEFT && !fullscreen,
          "a window stays windowed");

    last_primary[0] = '\0';
    fullscreen = fullscreen_refused = true;
    check(Sys_FirstRunPromptRom(dumps, DUMPS, nullptr, import_second, nullptr) == SYS_FIRST_RUN_FAILED && !last_primary[0],
          "a window that stays fullscreen shows no screen");
    fullscreen = fullscreen_refused = false;
}

int main(void) {
    check(SDL_Init(SDL_INIT_EVENTS), "the event queue starts");
    pickers();
    long_paths();
    quit_during_a_dialog();
    slow_dialog_is_no_hang();
    catalog_names();
    first_run_loop();
    SDL_Quit();

    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    else
        (void)puts("sys dialog: all checks passed");
    return failures ? 1 : 0;
}
