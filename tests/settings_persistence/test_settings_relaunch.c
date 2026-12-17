/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Windowed mode and the Music bar survive a quit and a new start when the program starts itself again, as it does on
 * Windows. There n64c_host_process_start (shim/os/os_win32.c) starts the program a second time with the same command
 * line and N64C_LAUNCHED set, waits for it and returns its status, and the program it started runs the game. Here the
 * same launcher is a real second process of this test (the fake of the seam below, linked in place of the Linux one),
 * so the start that launches and the start that plays each hold their own cvars, as the two Windows processes do.
 *
 * Start 1: the program opens fullscreen (r_fullscreen 2, as default.cfg beside the executable gives it). The player
 * sets DISPLAY MODE to WINDOWED on Video Options and MUSIC to 125 on Sound Options, answers YES on APPLY CHANGES? each
 * time and quits. settings.json then holds video.fullscreen 0 and audio.music_volume 125, and the launching process
 * leaves the file as the playing one wrote it.
 * Start 2: a new double click. The program opens Windowed with MUSIC at 125. */
#include "persist.h"
#include "game/include/PORT/NATIVE_OPTIONS.H"
#include "native_json.h"
#include "native_settings.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

enum { MUSIC_LEVEL = 125 };
static const char *const step_name = "PERSIST_RELAUNCH_STEP";
static int checks, fails;
static char user[4096], settings_path[4200];
static char **process_argv;

void Persist_Check(bool ok, const char *what)
{
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

/* ---- the Windows launcher (os_win32.c): the program starts itself again and returns that run's status ---- */
int __wrap_n64c_host_process_start(int argc, char **argv);
int __wrap_n64c_host_process_start(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (getenv("N64C_LAUNCHED")) return -1;
    if (setenv("N64C_LAUNCHED", "1", 1)) return 1;
    pid_t child;
    int status = 0;
    fflush(stdout);
    fflush(stderr);
    /* The same command line as this process was given: GetCommandLineW on Windows. */
    if (posix_spawn(&child, "/proc/self/exe", NULL, NULL, process_argv, environ) || waitpid(child, &status, 0) != child)
        return 1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
}

/* ---- the game the started program plays ---- */
static void settle(void)
{
    for (int i = 0; i < 4; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
}

/* GO BACK, then YES on APPLY CHANGES?: the page leaves once its changes are saved. */
static void apply_and_leave(const char *page)
{
    char what[160];
    const int leaves = Persist_Leaves(), asked = Persist_AppliesAsked();
    Persist_Accept(PERSIST_GO_BACK_ROW);
    Persist_FadeClosed();
    for (int i = 0; i < 12 && Persist_AppliesAsked() == asked; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
    snprintf(what, sizeof what, "GO BACK on %s asks APPLY CHANGES?", page);
    Persist_Check(Persist_AppliesAsked() == asked + 1, what);
    Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_YES);
    for (int i = 0; i < 12 && Persist_Leaves() == leaves; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
    snprintf(what, sizeof what, "YES on APPLY CHANGES? leaves %s", page);
    Persist_Check(Persist_Leaves() == leaves + 1, what);
    Persist_Close();
}

static void choose_windowed(void)
{
    Persist_Open(OPT_PAGE_VIDEO);
    Persist_Frame();
    const int mode = Persist_RowOf("DISPLAY MODE:");
    Persist_Check(mode >= 0, "Video Options has DISPLAY MODE");
    if (mode < 0) {
        Persist_Close();
        return;
    }
    Persist_MoveList(mode, N64C_WIN_WINDOWED);
    settle();
    apply_and_leave("Video Options");

    Persist_Open(OPT_PAGE_SOUND);
    Persist_Frame();
    const int music = Persist_RowOf("MUSIC:");
    Persist_Check(music >= 0, "Sound Options has MUSIC");
    if (music < 0) {
        Persist_Close();
        return;
    }
    Persist_SetSlider(music, MUSIC_LEVEL);
    settle();
    apply_and_leave("Sound Options");
}

int Persist_RunGame(Com_Context *common)
{
    (void)common;
    const char *step = getenv(step_name);
    /* The carts present, as the boot names them: the US cart runs. */
    static const char *const carts[] = {"us"};
    n64c_base_versions_set(carts, carts, 1, 0);
    N64cOptions options;
    Persist_OpenWindow(&options);
    settle();
    const bool music = (options.game.chosen & (1u << N64C_GAME_MUSIC_VOLUME)) &&
                       options.game.value[N64C_GAME_MUSIC_VOLUME] == MUSIC_LEVEL;
    if (step && !strcmp(step, "choose")) {
        Persist_Check(options.display.fullscreen == N64C_WIN_FULLSCREEN, "start 1 opens fullscreen");
        choose_windowed();
    } else {
        if (options.display.fullscreen != N64C_WIN_WINDOWED)
            fprintf(stderr, "relaunch: start 2 opens with r_fullscreen %d\n", options.display.fullscreen);
        Persist_Check(options.display.fullscreen == N64C_WIN_WINDOWED, "start 2 opens Windowed");
        Persist_Check(music, "start 2 opens with MUSIC at 125");
    }
    return fails ? 1 : 0;
}

/* ---- the disk ---- */
/* settings.json on the disk: the member at section.key printed compactly, as the file holds it. */
static bool member_is(const char *section, const char *key, const char *json)
{
    NativeJson *document = NULL;
    char *text = NULL;
    if (NativeJson_Read(settings_path, &document, NULL, NATIVE_JSON_SETTINGS_SCHEMA_VERSION) == NATIVE_JSON_READY)
        text = NativeJson_Dump(NativeJson_Member(NativeJson_Member(document, section), key), -1, NULL);
    const bool same = text && !strcmp(text, json);
    if (!same) fprintf(stderr, "relaunch: %s.%s is %s on the disk, expected %s\n", section, key, text ? text : "(none)", json);
    free(text);
    NativeJson_Free(document);
    return same;
}

/* One double click: the launching process, with the step the program it starts plays. */
static int launch(const char *step)
{
    char *args[] = {process_argv[0], "--user-dir", user, "--no-dialog", NULL};
    if (unsetenv("N64C_LAUNCHED") || setenv(step_name, step, 1)) return 1;
    return Persist_GameEntryMain(4, args);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc != 2) {
        fprintf(stderr, "usage: %s <scratch folder>\n", argv[0]);
        return 2;
    }
    process_argv = argv;
    snprintf(user, sizeof user, "%s/fresh-user/nested", argv[1]);
    snprintf(settings_path, sizeof settings_path, "%s/" RAGE_SETTINGS_FILE, user);
    /* The window thread's events (the command dispatch and the capture watch), without a window. */
    if (!SDL_Init(SDL_INIT_EVENTS)) {
        fprintf(stderr, "cannot start SDL events: %s\n", SDL_GetError());
        return 2;
    }
    if (getenv("N64C_LAUNCHED")) { /* the program the launcher started: it plays the step it was given */
        char *args[] = {argv[0], "--user-dir", user, "--no-dialog", NULL};
        const int result = Persist_GameEntryMain(4, args);
        SDL_Quit();
        return fails ? 1 : result;
    }
    if (mkdir(argv[1], 0700) && errno != EEXIST) {
        fprintf(stderr, "cannot make %s\n", argv[1]);
        return 2;
    }
    remove(settings_path);
    char legacy[4200], parent_dir[4200], subdir[4200];
    snprintf(legacy, sizeof legacy, "%s/" COM_CONFIG, user);
    remove(legacy);
    static const char *const subs[] = {"saves", "config", "logs"};
    for (size_t i = 0; i < sizeof subs / sizeof subs[0]; ++i) {
        snprintf(subdir, sizeof subdir, "%s/%s", user, subs[i]);
        (void)rmdir(subdir);
    }
    snprintf(parent_dir, sizeof parent_dir, "%s/fresh-user", argv[1]);
    (void)rmdir(user);
    (void)rmdir(parent_dir);

    Persist_Check(launch("choose") == 0, "start 1 sets Windowed and MUSIC 125, answers YES and quits cleanly");
    Persist_Check(member_is("video", "fullscreen", "0"), "after start 1 settings.json holds video.fullscreen 0");
    Persist_Check(member_is("audio", "music_volume", "125"), "after start 1 settings.json holds audio.music_volume 125");
    Persist_Check(launch("check") == 0, "start 2 opens Windowed with MUSIC at 125 and quits cleanly");
    Persist_Check(member_is("video", "fullscreen", "0"), "after start 2 settings.json still holds video.fullscreen 0");
    SDL_Quit();
    printf("relaunch: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
