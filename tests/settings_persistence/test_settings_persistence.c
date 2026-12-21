/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Options menu saves only on Go Back: every setting a row changes takes effect in memory and leaves settings.json
 * as it was. GO BACK shows an asterisk while a setting differs from the saved one and loses it once the settings are the
 * saved ones again. Go Back (or B) with nothing changed leaves at once and writes nothing. With a change it asks APPLY
 * CHANGES? on the standard confirmation page: YES writes every staged change to the disk, where a new start reads it
 * back, NO puts every setting back as saved and writes nothing, and B keeps the screen open with its changes.
 *
 * The game's own start (entry_main of code/sys/n64/game_entry.c) runs with a user folder of its own: it registers the
 * cvars, binds the settings host, loads settings.json and calls the game. The game here is this test. It opens each
 * Options page (code/ui/ui_options.c against a mocked game menu), moves every row as a player does, and runs the
 * window thread's take, so each change goes through the real seam, the real host handlers and the real asynchronous
 * settings.json writer.
 *   On change: the setting holds its new value in the running game, while the bytes of settings.json on the disk and
 *   the writer's count of saves are what they were when the page opened (the writer is flushed first, so a save that
 *   was queued would be on the disk).
 *   On Go Back: the page is left while its last change is still unanswered and the disk is slow. It leaves only once
 *   that change is answered, the staged changes are saved and the writer has them on the disk, read as raw bytes with
 *   nothing flushed by the test. Then settings.json alone, loaded into a new context (Com_ConfigLoad), gives every
 *   archived cvar and the controls store of the running game.
 * At the end a fresh start reads the game's own record (volume, blood colour, split screen) back. A setting row this
 * test does not check is a failure, so a new Options row cannot ship without these two proofs. */
#include "persist.h"
#include "game/include/PORT/UI_OPTIONS.H"
#include "../../code/input/in_controls.h"
#include "../../code/qcommon/com_config.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int checks, fails;
void Persist_Check(bool ok, const char *what)
{
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static char user[4096], settings_path[4200];
static Com_Context *live;

/* ---- the rows checked, by caption: the guard at the end fails on any setting row not in this list ---- */
enum { CHECKED_MAX = 96 };
static const char *checked[CHECKED_MAX];
static size_t checked_count;
static void mark_checked(const char *caption)
{
    for (size_t i = 0; i < checked_count; ++i)
        if (!strcmp(checked[i], caption)) return;
    if (checked_count < CHECKED_MAX) checked[checked_count++] = caption;
}
static bool was_checked(const char *caption)
{
    for (size_t i = 0; i < checked_count; ++i)
        if (!strcmp(checked[i], caption)) return true;
    return false;
}

/* ---- the running program ---- */
/* The value a cvar keeps for the next start: the archived one, which a setting saved for the next start (the mod, the
 * Paks) holds while the running game keeps its own. */
static const char *live_value(const char *cvar)
{
    const char *kept = Com_CvarArchivedValue(&live->cvars, cvar);
    const Com_Cvar *var = Com_CvarFind(&live->cvars, cvar);
    return kept ? kept : var ? var->value : "(unregistered)";
}

/* The window thread's tick and the game's frame, as many as a request needs to be applied and answered. */
static void settle(void)
{
    for (int i = 0; i < 4; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
}

/* The controls store as the command lines config.cfg keeps it in (malloc'd, NULL when it does not fit). */
static char *controls_text(void)
{
    N64cControlSettings controls;
    IN_ControlsGet(&controls);
    char *text = malloc(1 << 16);
    if (text && !IN_ControlsFormatCommands(&controls, text, 1 << 16)) {
        free(text);
        text = NULL;
    }
    return text;
}

/* ---- the disk ---- */
/* config.cfg as bytes on the disk this moment (malloc'd, NULL when there is no file). */
static char *disk_bytes(size_t *length)
{
    *length = 0;
    FILE *file = fopen(settings_path, "rb");
    if (!file) return NULL;
    char *bytes = malloc((1 << 16) + 1);
    if (bytes) {
        *length = fread(bytes, 1, 1 << 16, file);
        bytes[*length] = '\0';
    }
    fclose(file);
    return bytes;
}

/* The disk as the open page found it: the bytes of config.cfg. A save is written whole when it is made, so there is no
 * writer to wait for. */
static char *opened_bytes;
static size_t opened_length;
static void remember_disk(void)
{
    free(opened_bytes);
    opened_bytes = disk_bytes(&opened_length);
}

static void open_page(int page)
{
    Persist_Open(page);
    Persist_Frame();
    remember_disk();
}

/* A change staged and nothing written: config.cfg holds the same bytes as when the page opened. */
static bool disk_untouched(void)
{
    size_t length;
    char *bytes = disk_bytes(&length);
    const bool same = length == opened_length && (!length || (bytes && opened_bytes && !memcmp(bytes, opened_bytes, length)));
    free(bytes);
    return same;
}

/* config.cfg as a new start runs it (exec into a new context) gives every archived cvar the running game keeps for the
 * next start, and its controls store. */
static bool disk_is_game(const char *when)
{
    char *store = controls_text();
    Com_Context *fresh = calloc(1, sizeof *fresh);
    bool same = fresh && Persist_FreshLoad(fresh, user);
    int archived = 0, matched = 0;
    for (size_t i = 0; same && i < live->cvars.count; ++i) {
        const Com_Cvar *var = &live->cvars.entries[i];
        if (!(var->flags & COM_CVAR_ARCHIVE)) continue;
        const char *kept = Com_CvarArchivedValue(&live->cvars, var->name);
        const Com_Cvar *loaded = Com_CvarFind(&fresh->cvars, var->name);
        archived++;
        if (loaded && kept && !strcmp(loaded->value, kept)) matched++;
        else fprintf(stderr, "disk %s: %s is \"%s\" on the disk and \"%s\" in the game\n", when, var->name,
                     loaded ? loaded->value : "(unregistered)", kept ? kept : "");
    }
    same = same && archived > 0 && matched == archived;
    char *loaded_store = controls_text();
    if (same) same = store && loaded_store && !strcmp(store, loaded_store);
    free(store);
    free(loaded_store);
    if (fresh) Com_Shutdown(fresh);
    free(fresh);
    return same;
}

/* config.cfg as bytes on the disk this moment: the seta line of a variable holds the value. */
static bool raw_value_is(const char *cvar, const char *value)
{
    size_t length;
    char *bytes = disk_bytes(&length);
    char line[COM_NAME + COM_VALUE + 16];
    snprintf(line, sizeof line, "seta %s \"%s\"\n", cvar, value);
    const bool same = bytes && strstr(bytes, line);
    if (!same) fprintf(stderr, "disk: %s is not \"%s\" in config.cfg\n", cvar, value);
    free(bytes);
    return same;
}

/* The staged proof of a row: its change is in the game, and config.cfg is untouched. */
static void staged(const char *caption, bool changed, const char *now)
{
    char what[200];
    snprintf(what, sizeof what, "%s changes the setting in the game (now %s)", caption, now);
    Persist_Check(changed, what);
    snprintf(what, sizeof what, "%s is staged: config.cfg is not written", caption);
    Persist_Check(disk_untouched(), what);
    mark_checked(caption);
}

/* ---- one row, changed as the player changes it ---- */
typedef enum { MOVE_NEXT, MOVE_RIGHT_OF_CENTRE, MOVE_TO } Move;
static void list_row(const char *caption, Move move, int to, const char *const *cvars, size_t count)
{
    const int row = Persist_RowOf(caption);
    char what[160];
    snprintf(what, sizeof what, "%s is on the page", caption);
    Persist_Check(row >= 0, what);
    if (row < 0) return;
    char before[8][COM_VALUE];
    for (size_t i = 0; i < count && i < 8; ++i) snprintf(before[i], COM_VALUE, "%s", live_value(cvars[i]));
    const int entries = Persist_ListEntries(row);
    const int index = move == MOVE_TO ? to : move == MOVE_RIGHT_OF_CENTRE ? 2 : (Persist_ListShown(row) + 1) % entries;
    Persist_MoveList(row, index);
    settle();
    bool changed = false;
    for (size_t i = 0; i < count && i < 8; ++i) changed |= strcmp(before[i], live_value(cvars[i])) != 0;
    snprintf(what, sizeof what, "%s \"%s\"", cvars[0], live_value(cvars[0]));
    staged(caption, changed, what);
}

static void slider_row(const char *caption, int level, const char *cvar)
{
    const int row = Persist_RowOf(caption);
    char what[160];
    snprintf(what, sizeof what, "%s is on the page", caption);
    Persist_Check(row >= 0, what);
    if (row < 0) return;
    Persist_SetSlider(row, level);
    settle();
    char expected[16];
    snprintf(expected, sizeof expected, "%d", level);
    snprintf(what, sizeof what, "%s \"%s\"", cvar, live_value(cvar));
    staged(caption, !strcmp(live_value(cvar), expected), what);
}

/* A change of the controls store (Select Players, Configure, Game Bindings): the store or the binding cvars differ. */
static void controls_row(const char *caption, const char *before, const char *const *cvars, size_t count,
                         char values[][COM_VALUE])
{
    char *after = controls_text();
    bool changed = before && after && strcmp(before, after) != 0;
    for (size_t i = 0; i < count; ++i) changed |= strcmp(values[i], live_value(cvars[i])) != 0;
    free(after);
    staged(caption, changed, "the controls store");
}

/* Go Back (A on GO BACK, or B) right after a change the host has not answered, on a slow disk: the page asks APPLY
 * CHANGES? only after the change is answered, and writes nothing while it asks. YES then leaves once the staged changes
 * are saved and the writer has them on the disk. */
static void leave_after(const char *page, bool with_b, const char *cvar, const char *value)
{
    char what[200];
    const int leaves = Persist_Leaves(), asked = Persist_AppliesAsked();
    snprintf(what, sizeof what, "%s shows GO BACK* while its settings differ from the saved ones", page);
    Persist_Check(!strcmp(Persist_BackCaption(), "GO BACK*"), what);
    Persist_SlowDisk(true);
    if (with_b) Persist_Back();
    else Persist_Accept(PERSIST_GO_BACK_ROW);
    Persist_FadeClosed();
    Persist_Frame();
    snprintf(what, sizeof what, "%s waits on %s for its unanswered change before it asks APPLY CHANGES?", page,
             with_b ? "B" : "GO BACK");
    Persist_Check(Persist_Leaves() == leaves && Persist_AppliesAsked() == asked, what);
    for (int i = 0; i < 12 && Persist_AppliesAsked() == asked; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
    snprintf(what, sizeof what, "%s with its changes asks APPLY CHANGES? on %s", page, with_b ? "B" : "GO BACK");
    Persist_Check(Persist_AppliesAsked() == asked + 1, what);
    snprintf(what, sizeof what, "%s stays and writes nothing while APPLY CHANGES? is asked", page);
    Persist_Check(Persist_Leaves() == leaves && disk_untouched(), what);
    Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_YES);
    for (int i = 0; i < 12 && Persist_Leaves() == leaves; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
    snprintf(what, sizeof what, "YES on APPLY CHANGES? leaves %s once its changes are saved", page);
    Persist_Check(Persist_Leaves() == leaves + 1, what);
    snprintf(what, sizeof what, "%s left with the save of its staged changes written to the disk", page);
    {
        size_t length;
        char *bytes = disk_bytes(&length);
        Persist_Check(bytes && (length != opened_length || memcmp(bytes, opened_bytes ? opened_bytes : "", length)), what);
        free(bytes);
    }
    if (cvar) {
        snprintf(what, sizeof what, "%s left with %s = \"%s\" in the bytes on the disk", page, cvar, value);
        Persist_Check(raw_value_is(cvar, value), what);
    }
    Persist_SlowDisk(false);
    Persist_Close();
    snprintf(what, sizeof what, "every change staged on %s reloads from config.cfg after YES", page);
    Persist_Check(disk_is_game(page), what);
}

/* ---- the Options session of one screen: dirty, clean again, a clean Go Back, B on the question, and NO ---- */
/* What NO must put back: every archived cvar as the next start keeps it, the controls store and the game's own record. */
static char *game_state(void)
{
    enum { STATE_BYTES = 1 << 17 };
    char *state = malloc(STATE_BYTES);
    char *controls = controls_text();
    if (!state || !controls) {
        free(state);
        free(controls);
        return NULL;
    }
    size_t used = (size_t)snprintf(state, STATE_BYTES, "%s", controls);
    free(controls);
    for (size_t i = 0; i < live->cvars.count && used < STATE_BYTES; ++i) {
        const Com_Cvar *var = &live->cvars.entries[i];
        const char *kept = (var->flags & COM_CVAR_ARCHIVE) ? Com_CvarArchivedValue(&live->cvars, var->name) : NULL;
        if (kept) used += (size_t)snprintf(state + used, STATE_BYTES - used, "archived %s=%s\n", var->name, kept);
    }
    for (int i = 0; i < GAME_SETTINGS && used < STATE_BYTES; ++i)
        used += (size_t)snprintf(state + used, STATE_BYTES - used, "record %d=%d\n", i, Persist_GameByte(i));
    return state;
}

/* The state as text, line by line: what NO must put back. A line that differs is printed with what it was. */
static bool state_is(const char *saved, const char *when)
{
    char *now = game_state();
    const bool same = saved && now && !strcmp(saved, now);
    if (!same && saved && now) {
        const char *a = saved, *b = now;
        while (*a || *b) {
            const char *a_end = strchr(a, '\n'), *b_end = strchr(b, '\n');
            const size_t a_length = a_end ? (size_t)(a_end - a) : strlen(a), b_length = b_end ? (size_t)(b_end - b) : strlen(b);
            if (a_length != b_length || memcmp(a, b, a_length))
                fprintf(stderr, "%s: was \"%.*s\", is \"%.*s\"\n", when, (int)a_length, a, (int)b_length, b);
            a += a_length + (a_end ? 1 : 0);
            b += b_length + (b_end ? 1 : 0);
            if (!a_end && !b_end) break;
        }
    }
    free(now);
    return same;
}

/* One setting of a screen, changed (true) and put back as it was (false), as the player does it. */
typedef void (*SessionEdit)(bool change);
static const char *edit_caption;
static int edit_from;
static void edit_list(bool change)
{
    const int row = Persist_RowOf(edit_caption);
    if (change) edit_from = Persist_ListShown(row);
    Persist_MoveList(row, change ? (edit_from + 1) % Persist_ListEntries(row) : edit_from);
}
static void edit_slider(bool change)
{
    if (change) edit_from = Persist_GameByte(GAME_MUSIC_VOLUME);
    Persist_SetSlider(Persist_RowOf(edit_caption), change ? (edit_from + 50) % 256 : edit_from);
}
static void edit_direction(bool change) { Persist_Direction(edit_from, change); }

static void go_back_until(int leaves, int asked, bool with_b)
{
    if (with_b) Persist_Back();
    else Persist_Accept(PERSIST_GO_BACK_ROW);
    Persist_FadeClosed();
    for (int i = 0; i < 12 && Persist_Leaves() == leaves && Persist_AppliesAsked() == asked; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
}

static void session_checks(const char *name, int page, SessionEdit edit)
{
    char what[200];
    open_page(page);
    settle();
    char *saved = game_state();
    snprintf(what, sizeof what, "%s shows GO BACK while nothing differs from the saved settings", name);
    Persist_Check(!strcmp(Persist_BackCaption(), "GO BACK"), what);
    edit(true);
    settle();
    snprintf(what, sizeof what, "%s shows GO BACK* once a setting differs from the saved one", name);
    Persist_Check(!strcmp(Persist_BackCaption(), "GO BACK*") && !state_is(saved, "") && disk_untouched(), what);
    edit(false);
    settle();
    snprintf(what, sizeof what, "%s loses the asterisk once the setting is the saved one again", name);
    Persist_Check(!strcmp(Persist_BackCaption(), "GO BACK") && state_is(saved, name), what);
    if (strcmp(Persist_BackCaption(), "GO BACK"))
        fprintf(stderr, "%s: GO BACK shows \"%s\", the window thread says dirty %d\n", name, Persist_BackCaption(),
                In_ConfigDirty(NULL));

    int leaves = Persist_Leaves(), asked = Persist_AppliesAsked();
    go_back_until(leaves, asked, true);
    snprintf(what, sizeof what, "B on %s with nothing changed leaves at once with no question and no write", name);
    Persist_Check(Persist_Leaves() == leaves + 1 && Persist_AppliesAsked() == asked && disk_untouched(), what);
    if (Persist_AppliesAsked() != asked) { /* a failure above: NO ends the session so the next check starts clean */
        Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_NO);
        settle();
        asked = Persist_AppliesAsked();
    }
    Persist_Close();

    open_page(page);
    settle();
    edit(true);
    settle();
    leaves = Persist_Leaves();
    go_back_until(leaves, asked, false);
    snprintf(what, sizeof what, "GO BACK on %s with a change asks APPLY CHANGES? and stays", name);
    Persist_Check(Persist_AppliesAsked() == asked + 1 && Persist_Leaves() == leaves && disk_untouched(), what);
    Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_B);
    settle();
    snprintf(what, sizeof what, "B on APPLY CHANGES? opens %s again with its change and GO BACK*", name);
    Persist_Check(Persist_Leaves() == leaves && Persist_FadeMode() != 4 && !strcmp(Persist_BackCaption(), "GO BACK*") &&
                      !state_is(saved, ""),
                  what);
    go_back_until(leaves, asked + 1, true);
    Persist_Check(Persist_AppliesAsked() == asked + 2, "B with the change asks APPLY CHANGES? again");
    Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_NO);
    for (int i = 0; i < 12 && Persist_Leaves() == leaves; ++i) {
        Persist_WindowTick();
        Persist_Frame();
    }
    snprintf(what, sizeof what, "NO on APPLY CHANGES? leaves %s", name);
    Persist_Check(Persist_Leaves() == leaves + 1, what);
    snprintf(what, sizeof what, "NO puts every setting %s changed back as saved, in the game too, and writes nothing", name);
    Persist_Check(state_is(saved, name) && disk_untouched(), what);
    Persist_Close();
    free(saved);
}

/* A change made and put back on page, kept with YES when Go Back asks: an edit that only the first change of a kind
 * makes (the player's own bindings, an assignment in place of the automatic one) is then the saved state. */
static void keep_after(int page, SessionEdit edit, const char *what)
{
    open_page(page);
    settle();
    edit(true);
    settle();
    edit(false);
    settle();
    const int leaves = Persist_Leaves(), asked = Persist_AppliesAsked();
    go_back_until(leaves, asked, true);
    if (Persist_AppliesAsked() != asked) {
        Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_YES);
        for (int i = 0; i < 12 && Persist_Leaves() == leaves; ++i) {
            Persist_WindowTick();
            Persist_Frame();
        }
    }
    Persist_Check(Persist_Leaves() == leaves + 1, what);
    Persist_Close();
}

static void list_session(const char *name, int page, const char *caption)
{
    edit_caption = caption;
    session_checks(name, page, edit_list);
}

/* ---- the pages ---- */
static void video_page(void)
{
    OutputTopology topology = {0};
    topology.monitors = 2;
    topology.monitor_select = 1;
    snprintf(topology.monitor[0], sizeof topology.monitor[0], "Studio Display");
    snprintf(topology.monitor[1], sizeof topology.monitor[1], "Side Display");
    topology.renderers = (1u << N64C_RENDERER_OPENGL) | (1u << RENDERER_VULKAN) | (1u << N64C_RENDERER_SOFTWARE);
    topology.adapters = 2;
    snprintf(topology.adapter[0], sizeof topology.adapter[0], "Integrated GPU");
    snprintf(topology.adapter[1], sizeof topology.adapter[1], "Discrete GPU");
    topology.audio_devices = 2;
    snprintf(topology.audio_device[0], sizeof topology.audio_device[0], "Speakers");
    snprintf(topology.audio_device[1], sizeof topology.audio_device[1], "Headset");
    settings_output_topology(&topology);
    settings_video_msaa_caps(VIDEO_MSAA_2X | VIDEO_MSAA_4X | VIDEO_MSAA_8X);

    list_session("Video Display", OPT_PAGE_VIDEO, "VSYNC:");
    list_session("Graphics", OPT_PAGE_VIDEO, "DYNAMIC LIGHTING:");
    list_session("Interface", OPT_PAGE_VIDEO, "FPS COUNTER:");
    open_page(OPT_PAGE_VIDEO);
    /* The start is fullscreen: a window first, whose size the Resolution row then steps, then a borderless one. */
    list_row("DISPLAY MODE:", MOVE_TO, WIN_WINDOWED, (const char *const[]){"r_fullscreen"}, 1);
    list_row("RESOLUTION:", MOVE_RIGHT_OF_CENTRE, 0, (const char *const[]){"r_windowWidth", "r_windowHeight"}, 2);
    list_row("ASPECT RATIO:", MOVE_TO, ASPECT_16_9, (const char *const[]){"r_aspectRatio"}, 1);
    list_row("DISPLAY MODE:", MOVE_TO, N64C_WIN_BORDERLESS, (const char *const[]){"r_fullscreen"}, 1);
    Persist_Frame(); /* the Monitor row follows the mode in force: live in a borderless window */
    list_row("MONITOR:", MOVE_TO, 1, (const char *const[]){COM_CVAR_DISPLAY}, 1);
    list_row("FRAME RATE:", MOVE_TO, 1, (const char *const[]){"r_fpsUnlock", "r_fpsCap"}, 2);
    list_row("VSYNC:", MOVE_NEXT, 0, (const char *const[]){"r_vsync", "r_vrr"}, 2);
    slider_row("BRIGHTNESS:", 73, "r_brightness");
    list_row("TEXTURE FILTER:", MOVE_TO, 2, (const char *const[]){"r_textureFilter"}, 1);
    list_row("ANTI-ALIASING:", MOVE_RIGHT_OF_CENTRE, 0, (const char *const[]){"r_msaa"}, 1);
    list_row("DYNAMIC LIGHTING:", MOVE_NEXT, 0, (const char *const[]){"r_dynamicLighting"}, 1);
    list_row("LIGHTING MODE:", MOVE_TO, LIGHTING_ENHANCED, (const char *const[]){"r_lightingMode"}, 1);
    list_row("SHADOW QUALITY:", MOVE_TO, SHADOW_QUALITY_MEDIUM, (const char *const[]){"r_shadowQuality"}, 1);
    list_row("WEAPON DETAIL:", MOVE_TO, 2, (const char *const[]){"g_weaponModels"}, 1);
    list_row("RENDERER:", MOVE_TO, 2, (const char *const[]){COM_CVAR_RENDERER}, 1);
    list_row("GPU ADAPTER:", MOVE_TO, 2, (const char *const[]){COM_CVAR_ADAPTER}, 1);
    /* One shared angle: the menu writes every player's field alike (level 16 is 75 degrees: 60 + (16 - 1)). */
    {
        const int fov_row = Persist_RowOf("FIELD OF VIEW:");
        Persist_Check(fov_row >= 0, "FIELD OF VIEW: is on the page");
        if (fov_row >= 0) {
            const char *const fov_cvars[] = {"r_fov1", "r_fov2", "r_fov3", "r_fov4"};
            Persist_SetSlider(fov_row, 16);
            settle();
            bool ok = true;
            for (size_t i = 0; i < 4; ++i) ok &= !strcmp(live_value(fov_cvars[i]), "75");
            char what[160];
            snprintf(what, sizeof what, "r_fov1 \"%s\"", live_value("r_fov1"));
            staged("FIELD OF VIEW:", ok, what);
        }
    }
    list_row("FPS COUNTER:", MOVE_NEXT, 0, (const char *const[]){"r_showFps"}, 1);
    list_row("MENU CURSOR:", MOVE_NEXT, 0, (const char *const[]){"ui_menuCursor"}, 1);
    list_row("UI FILTER:", MOVE_NEXT, 0, (const char *const[]){"ui_smoothFilter"}, 1);
    /* The last change, unanswered, then GO BACK. */
    const int fps = Persist_RowOf("FPS COUNTER:");
    const bool shown = strcmp(live_value("r_showFps"), "1") != 0;
    Persist_MoveList(fps, shown);
    leave_after("Video Options", false, "r_showFps", shown ? "1" : "0");
    Persist_Check(raw_value_is("r_renderer", "vulkan") && raw_value_is("r_textureFilter", "2"),
                  "Video Options left with its earlier staged changes on the disk too");
}

static void sound_pages(void)
{
    edit_caption = "MUSIC:";
    session_checks("Sound Options", OPT_PAGE_SOUND, edit_slider);
    list_session("Audio Output", OPT_PAGE_SOUND_OUTPUT, "SPEAKER LAYOUT:");
    open_page(OPT_PAGE_SOUND);
    slider_row("MUSIC:", 77, "s_musicVolume");
    slider_row("SOUND:", 33, "s_soundVolume");
    Persist_Check(Persist_GameByte(GAME_MUSIC_VOLUME) == 77 && Persist_GameByte(N64C_GAME_SOUND_VOLUME) == 33,
                  "the Music and Sound bars write the game's own volume bytes live");
    Persist_SetSlider(Persist_RowOf("MUSIC:"), 99);
    Persist_Frame();
    leave_after("Sound Options", true, "s_musicVolume", "99");
    Persist_Check(raw_value_is("s_soundVolume", "33"), "Sound Options left with SOUND on the disk too");

    open_page(OPT_PAGE_SOUND_OUTPUT);
    list_row("AUDIO DEVICE:", MOVE_TO, 2, (const char *const[]){COM_CVAR_AUDIO_DEVICE}, 1);
    list_row("SPEAKER LAYOUT:", MOVE_TO, LAYOUT_STEREO, (const char *const[]){COM_CVAR_AUDIO_CHANNELS}, 1);
    list_row("SPATIAL AUDIO:", MOVE_TO, N64C_SPATIAL_HRTF, (const char *const[]){COM_CVAR_AUDIO_SPATIAL}, 1);
    Persist_MoveList(Persist_RowOf("SPATIAL AUDIO:"), SPATIAL_SURROUND);
    leave_after("Audio Output", false, "s_spatial", "surround");
}

/* The Cheats page: ENABLE ALL CHEATS and ENABLE ALL UNLOCKS are host settings that stage until Go Back like any page's. */
static void cheats_screen(void)
{
    list_session("Cheats", OPT_PAGE_CHEATS, "ENABLE ALL CHEATS:");
    list_session("Cheats unlocks", OPT_PAGE_CHEATS, "ENABLE ALL UNLOCKS:");
    remember_disk();
    open_page(OPT_PAGE_CHEATS);
    list_row("ENABLE ALL CHEATS:", MOVE_NEXT, 0, (const char *const[]){"g_enableAllCheats"}, 1);
    list_row("ENABLE ALL UNLOCKS:", MOVE_NEXT, 0, (const char *const[]){"g_enableAllUnlocks"}, 1);
    Persist_MoveList(Persist_RowOf("ENABLE ALL UNLOCKS:"), 0);
    leave_after("Cheats", false, "g_enableAllCheats", "1");
}

static void match_volume_screen(void)
{
    remember_disk();
    Persist_OpenMatchVolume();
    Persist_SetGameByte(GAME_MUSIC_VOLUME, 12);
    Persist_Check(disk_untouched(), "a level the match volume screen changes is staged while it is open");
    Persist_CloseMatchVolume();
    Persist_WindowTick();
    Persist_Check(!strcmp(live_value("s_musicVolume"), "12") && !strcmp(live_value("s_soundVolume"), "33"),
                  "a level the match volume screen changed is archived when it closes, the other stays");
    Persist_Check(disk_is_game("match volume"), "leaving the match volume screen saves it and it reloads");
}

static void game_page(void)
{
    languages_set((const char *const[]){"en", "fr", "it"}, (const char *const[]){"ENGLISH", "FRANCAIS", "ITALIANO"}, 3);
    censored_models_set(N64C_CENSORED_AVAILABLE);
    frag_tag_fix_set(1);
    list_session("Game Options Match", OPT_PAGE_GAME, "BLOOD COLOR:");
    list_session("Game Options General", OPT_PAGE_GAME, "SKIP INTRO MOVIE:");
    list_session("Game Options N64", OPT_PAGE_GAME, "EXPANSION PAK:");
    open_page(OPT_PAGE_GAME);
    list_row("BLOOD COLOR:", MOVE_TO, 2, (const char *const[]){"g_bloodColor"}, 1);
    list_row("2 PLAYER LAYOUT:", MOVE_TO, 1, (const char *const[]){"g_twoPlayerLayout"}, 1);
    list_row("3 PLAYER LAYOUT:", MOVE_NEXT, 0, (const char *const[]){"g_threePlayerLayout"}, 1);
    Persist_Check(Persist_GameByte(GAME_BLOOD_COLOR) == 2 && Persist_GameByte(N64C_GAME_TWO_PLAYER_LAYOUT) == 1,
                  "Blood Color and 2 Player Layout write the game's own bytes live");
    list_row("SKIP INTRO MOVIE:", MOVE_NEXT, 0, (const char *const[]){"g_skipIntro"}, 1);
    list_row("LANGUAGE:", MOVE_TO, 2, (const char *const[]){"g_language"}, 1);
    list_row("BASE VERSION:", MOVE_TO, 1, (const char *const[]){"g_baseVersion"}, 1);
    list_row("MOD PACK:", MOVE_RIGHT_OF_CENTRE, 0, (const char *const[]){"fs_game"}, 1);
    list_row("FRAG TAG BUG:", MOVE_NEXT, 0, (const char *const[]){"g_fragTagBug"}, 1);
    list_row("FLYOVER RUNNING:", MOVE_NEXT, 0, (const char *const[]){"g_flyoverRun"}, 1);
    list_row("CENSORED MODELS:", MOVE_NEXT, 0, (const char *const[]){"g_censoredModels"}, 1);
    list_row("CONTROLLER PAK:", MOVE_TO, 0, (const char *const[]){COM_CONTROLLER_PAK}, 1);
    list_row("EXPANSION PAK:", MOVE_NEXT, 0, (const char *const[]){"com_expansionPak"}, 1);

    /* Blood Color again, unanswered, then B. */
    Persist_MoveList(Persist_RowOf("BLOOD COLOR:"), 0);
    leave_after("Game Options", true, "g_bloodColor", "0");
    Persist_Check(raw_value_is("fs_game", "arcade") && raw_value_is("com_controllerPak", "off") &&
                      raw_value_is("g_twoPlayerLayout", "1"),
                  "Game Options left with the mod, the Controller Pak and the split screen on the disk");

    /* Player Settings: the per-player HUD LAYOUT persists cleanly across P1 and P2. */
    Persist_SetSelectedPlayer(0);
    list_session("Player Settings", OPT_PAGE_PLAYER_SETTINGS, "HUD LAYOUT:");
    open_page(OPT_PAGE_PLAYER_SETTINGS);
    list_row("HUD LAYOUT:", MOVE_NEXT, 0, (const char *const[]){"r_hudCorners1"}, 1);
    leave_after("Player Settings", false, "r_hudCorners1", live_value("r_hudCorners1"));
    Persist_SetSelectedPlayer(1);
    open_page(OPT_PAGE_PLAYER_SETTINGS);
    list_row("HUD LAYOUT:", MOVE_NEXT, 0, (const char *const[]){"r_hudCorners2"}, 1);
    leave_after("Player Settings P2", false, "r_hudCorners2", live_value("r_hudCorners2"));
}

static void assign_page(void)
{
    enum { ASSIGN_PLAYER_SEL = 0, ASSIGN_PLUG = 1, ASSIGN_INPUT = 2 }; /* player first Select Players rows */
    edit_from = ASSIGN_INPUT;
    keep_after(OPT_PAGE_CONTROL_ASSIGN, edit_direction,
               "Select Players leaves once the assignment the player chose is kept in place of the automatic one");
    session_checks("Select Players", OPT_PAGE_CONTROL_ASSIGN, edit_direction);
    open_page(OPT_PAGE_CONTROL_ASSIGN);
    Persist_WindowTick();
    Persist_Frame();
    AssignView before_view, after_view;
    In_NativeAssignNow(&before_view);
    Persist_Direction(ASSIGN_INPUT, 1); /* swap P1 to gamepad, P2 to kbm (staged in the Options session) */
    settle();
    In_NativeAssignNow(&after_view);
    staged("INPUT", memcmp(&before_view.row, &after_view.row, sizeof before_view.row) != 0, "staged input");
    Persist_Direction(ASSIGN_PLAYER_SEL, 1); /* move to PLAYER 2 (PLAYER 1 is non-unpluggable) */
    Persist_Frame();
    In_NativeAssignNow(&before_view);
    Persist_Direction(ASSIGN_PLUG, 1); /* unplug PLAYER 2 */
    settle();
    In_NativeAssignNow(&after_view);
    staged("PLUGGED IN", memcmp(&before_view.row, &after_view.row, sizeof before_view.row) != 0, "staged plug");
    Persist_Direction(ASSIGN_PLUG, 1); /* plug PLAYER 2 back in, unanswered, then B */
    leave_after("Select Players", true, NULL, NULL);
}

static void configure_page(int player, const char *device)
{
    Persist_SetSelectedPlayer(player);
    if (!player) {
        const char *first[1];
        (void)Persist_ConfigureCaptions(first, 1);
        open_page(OPT_PAGE_CONTROL_SETTINGS);
        settle();
        edit_from = Persist_ConfigureRow(first[0]);
        Persist_Close();
        session_checks("Configure Input Devices", OPT_PAGE_CONTROL_SETTINGS, edit_direction);
    }
    open_page(OPT_PAGE_CONTROL_SETTINGS);
    Persist_WindowTick();
    Persist_Frame();
    const char *captions[32];
    const size_t count = Persist_ConfigureCaptions(captions, 32);
    int edited = 0;
    for (size_t i = 0; i < count; ++i) {
        const int row = Persist_ConfigureRow(captions[i]);
        if (row < 0) continue;
        char *before = controls_text();
        Persist_Direction(row, 1);
        settle();
        controls_row(captions[i], before, NULL, 0, NULL);
        free(before);
        edited++;
    }
    char what[160];
    snprintf(what, sizeof what, "Configure lists the %s items", device);
    Persist_Check(edited > 0, what);
    /* One more edit of the first item the input lists, unanswered, then GO BACK. */
    int row = -1;
    for (size_t i = 0; row < 0 && i < count; ++i) row = Persist_ConfigureRow(captions[i]);
    if (row >= 0) Persist_Direction(row, 1);
    snprintf(what, sizeof what, "Configure (%s)", device);
    leave_after(what, false, NULL, NULL);
}

static const char *const binding_cvars[] = {
    "in_bind1_keyboard", "in_bind1_mouse", "in_bind1_gamepad", "in_bind2_keyboard", "in_bind2_mouse", "in_bind2_gamepad",
    "in_bind3_keyboard", "in_bind3_mouse", "in_bind3_gamepad", "in_bind4_keyboard", "in_bind4_mouse", "in_bind4_gamepad",
};
enum { BINDING_CVARS = sizeof binding_cvars / sizeof *binding_cvars };

static void binding_edit(const char *caption, void (*edit)(void))
{
    char values[BINDING_CVARS][COM_VALUE];
    for (size_t i = 0; i < BINDING_CVARS; ++i) snprintf(values[i], COM_VALUE, "%s", live_value(binding_cvars[i]));
    char *before = controls_text();
    edit();
    settle();
    settle();
    controls_row(caption, before, binding_cvars, BINDING_CVARS, values);
    free(before);
}

enum { KEY_F13 = 104, KEY_F14 = 105 }; /* SDL scancodes no default binding uses */
static void capture_f13(void)
{
    Persist_NextCapture((NativeBind){NATIVE_BIND_KEY, 0, KEY_F13});
    Persist_Accept(Persist_BindingFirstRow());
}
static void clear_binding(void) { Persist_ClearFirstBinding(); }
static void reset_bindings(void)
{
    Persist_Accept(Persist_BindingResetRow());
    Persist_ConfirmYes(PERSIST_PAGE_BINDINGS_RESET);
}

/* The first action row's cell bound to a key (F13), and bound back to the input it held. */
static NativeBind first_binding;
static void capture_first(NativeBind bind)
{
    Persist_NextCapture(bind);
    Persist_Accept(Persist_BindingFirstRow());
    Persist_WindowTick();
    Persist_Frame();
}
static void edit_binding(bool change)
{
    if (change) first_binding = Persist_FirstBinding();
    capture_first(change ? (NativeBind){NATIVE_BIND_KEY, 0, KEY_F13} : first_binding);
}

/* The keyboard and mouse plays player 2 once Select Players is done with it. Its first cell is bound once to the input
 * it holds and saved: the player's keyboard then has bindings of its own, which a key bound and bound back returns to. */
static void bindings_page(void)
{
    Persist_SetSelectedPlayer(1);
    keep_after(PERSIST_PAGE_BINDINGS, edit_binding, "Game Bindings leaves once its own keyboard bindings are kept");
    session_checks("Game Bindings", PERSIST_PAGE_BINDINGS, edit_binding);
    open_page(PERSIST_PAGE_BINDINGS);
    Persist_WindowTick();
    Persist_Frame();
    binding_edit("BINDINGS", capture_f13);
    binding_edit("CLEAR", clear_binding);
    binding_edit("SET DEFAULT BINDINGS", reset_bindings);
    /* A key captured (the window starts the capture, then reads the key; the page then asks the edit), the edit
     * unanswered, then B. */
    Persist_NextCapture((NativeBind){NATIVE_BIND_KEY, 0, KEY_F14});
    Persist_Accept(Persist_BindingFirstRow());
    Persist_WindowTick();
    Persist_Frame();
    Persist_WindowTick();
    Persist_Frame();
    leave_after("Game Bindings", true, NULL, NULL);
}

/* Every row of every page that holds a setting is checked above, and reaches the host. */
static void guard_every_row(void)
{
    PersistRow rows[256];
    const size_t count = Persist_PageRows(rows, 256);
    int settings = 0;
    for (size_t i = 0; i < count; ++i) {
        const PersistRow *row = &rows[i];
        char what[200];
        /* Go Back, the binding rows (the bindings scenario) and the selectors hold no setting of their own. */
        if (row->kind == PERSIST_BACK || row->kind == PERSIST_BINDING || row->kind == PERSIST_SELECTOR) continue;
        if (row->kind == PERSIST_ACTION)
            continue;
        settings++;
        snprintf(what, sizeof what, "page %d row %d (%s) is checked for persistence", row->page, row->row, row->caption);
        Persist_Check(was_checked(row->caption), what);
        snprintf(what, sizeof what, "page %d row %d (%s) reaches the settings host", row->page, row->row, row->caption);
        Persist_Check(row->host, what);
    }
    const char *captions[32];
    const size_t items = Persist_ConfigureCaptions(captions, 32);
    for (size_t i = 0; i < items; ++i) {
        char what[160];
        snprintf(what, sizeof what, "Configure item %s is checked for persistence", captions[i]);
        Persist_Check(was_checked(captions[i]), what);
        settings++;
    }
    Persist_Check(was_checked("BINDINGS") && was_checked("CLEAR") && was_checked("SET DEFAULT BINDINGS"),
                  "Game Bindings capture, CLEAR and SET DEFAULT BINDINGS are checked for persistence");
    printf("persistence: %d setting rows checked\n", settings);
}

/* A new start: config.cfg alone gives back the game's own record. */
static void fresh_start(void)
{
    Persist_Check(disk_is_game("at the end"), "every archived cvar and the controls store round trip through config.cfg");
    Com_Context *fresh = calloc(1, sizeof *fresh);
    Persist_Check(fresh && Persist_FreshLoad(fresh, user), "a new start runs config.cfg");
    int archived = 0;
    for (size_t i = 0; fresh && i < fresh->cvars.count; ++i) archived += !!(fresh->cvars.entries[i].flags & COM_CVAR_ARCHIVE);
    printf("persistence: %d archived cvars round trip\n", archived);

    MwuiOptions options;
    Persist_Check(fresh && Persist_ReadOptions(fresh, &options), "a new start reads its options");
    const unsigned all = (1u << GAME_SETTINGS) - 1;
    Persist_Check(options.game.chosen == all && options.game.value[GAME_MUSIC_VOLUME] == 12 &&
                      options.game.value[N64C_GAME_SOUND_VOLUME] == 33 &&
                      options.game.value[GAME_BLOOD_COLOR] == 0 &&
                      options.game.value[N64C_GAME_TWO_PLAYER_LAYOUT] == 1,
                  "a new start reads Music, Sound, Blood Color and 2 Player Layout as chosen");
    UI_MenuConfigure(&options, 0, &(PresentationCaps){0});
    const int cart[GAME_SETTINGS] = {200, 160, 1, 0};
    for (int i = 0; i < GAME_SETTINGS; ++i) Persist_SetGameByte(i, cart[i]);
    UI_Options_BootGameSettings();
    Persist_Check(Persist_GameByte(GAME_MUSIC_VOLUME) == 12 && Persist_GameByte(N64C_GAME_SOUND_VOLUME) == 33 &&
                      Persist_GameByte(GAME_BLOOD_COLOR) == 0 && Persist_GameByte(N64C_GAME_TWO_PLAYER_LAYOUT) == 1,
                  "the first game frame puts the chosen settings into the game's own record");
    Persist_SetGameByte(GAME_MUSIC_VOLUME, 5);
    UI_Options_BootGameSettings();
    Persist_Check(Persist_GameByte(GAME_MUSIC_VOLUME) == 5, "the start puts them back once a run");
    Persist_SetGameByte(GAME_BLOOD_COLOR, 2);
    UI_Options_RestoreGameSettings();
    Persist_Check(Persist_GameByte(GAME_MUSIC_VOLUME) == 12 && Persist_GameByte(GAME_BLOOD_COLOR) == 0,
                  "a Controller Pak session load is followed by the player's chosen settings");
    MwuiOptions unchosen = options;
    unchosen.game.chosen = 0;
    UI_MenuConfigure(&unchosen, 0, &(PresentationCaps){0});
    for (int i = 0; i < GAME_SETTINGS; ++i) Persist_SetGameByte(i, cart[i]);
    UI_Options_RestoreGameSettings();
    bool kept = true;
    for (int i = 0; i < GAME_SETTINGS; ++i) kept &= Persist_GameByte(i) == cart[i];
    Persist_Check(kept, "a setting the player never chose keeps the cartridge's value");
    if (fresh) Com_Shutdown(fresh);
    free(fresh);
}

int Persist_RunGame(Com_Context *common)
{
    live = common;
    Persist_Check(common != NULL, "entry_main runs the game with its settings loaded");
    if (!common) return 1;
    /* The carts present, as the boot names them: the US cart runs and the EU one can be chosen. */
    static const char *const carts[] = {"us", "eu"};
    base_versions_set(carts, carts, 2, 0);
    MwuiOptions options;
    Persist_OpenWindow(&options);
    Persist_AddDevice("kbm", "KEYBOARD AND MOUSE", 1);
    Persist_AddDevice("pad:aa:1", "TEST PAD", 2);
    settle();

    video_page();
    sound_pages();
    cheats_screen();
    match_volume_screen();
    assign_page();
    /* Select Players left the pad on player 1 and the keyboard and mouse on player 2. */
    configure_page(0, "gamepad");
    configure_page(1, "keyboard and mouse");
    bindings_page();
    game_page();
    guard_every_row();
    fresh_start();
    free(opened_bytes);
    opened_bytes = NULL;
    Persist_Check(Persist_Blocks() == 0, "every page freed its nodes");
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc != 2) {
        fprintf(stderr, "usage: %s <scratch folder>\n", argv[0]);
        return 2;
    }
    snprintf(user, sizeof user, "%s", argv[1]);
    if (mkdir(user, 0700) && errno != EEXIST) {
        fprintf(stderr, "cannot make %s\n", user);
        return 2;
    }
    snprintf(settings_path, sizeof settings_path, "%s/" COM_CONFIG, user);
    remove(settings_path);
    char legacy[4200];
    snprintf(legacy, sizeof legacy, "%s/" COM_CONFIG, user);
    remove(legacy);
    /* The window thread's events (the command dispatch and the capture watch), without a window. */
    if (!SDL_Init(SDL_INIT_EVENTS)) {
        fprintf(stderr, "cannot start SDL events: %s\n", SDL_GetError());
        return 2;
    }
    char *args[] = {argv[0], "--user-dir", user, "--no-dialog", NULL};
    const int result = Persist_GameEntryMain(4, args);
    Persist_Check(result == 0, "entry_main ends cleanly");
    SDL_Quit();
    printf("persistence: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
