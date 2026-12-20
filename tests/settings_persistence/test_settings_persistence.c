/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Options menu saves only on Go Back: every setting a row changes takes effect in memory and leaves settings.json
 * as it was. GO BACK shows an asterisk while a setting differs from the saved one and loses it once the settings are the
 * saved ones again. Go Back (or B) with nothing changed leaves at once and writes nothing. With a change it asks APPLY
 * CHANGES? on the standard confirmation page: YES writes every staged change to the disk, where a new start reads it
 * back, NO puts every setting back as saved and writes nothing, and B keeps the screen open with its changes.
 *
 * The game's own start (entry_main of code/sys/n64/game_entry.c) runs with a user folder of its own: it registers the
 * cvars, binds the settings host, loads settings.json and calls the game. The game here is this test. It opens each
 * Options page (code/ui/native_options.c against a mocked game menu), moves every row as a player does, and runs the
 * window thread's take, so each change goes through the real seam, the real host handlers and the real asynchronous
 * settings.json writer.
 *   On change: the setting holds its new value in the running game, while the bytes of settings.json on the disk and
 *   the writer's count of saves are what they were when the page opened (the writer is flushed first, so a save that
 *   was queued would be on the disk).
 *   On Go Back: the page is left while its last change is still unanswered and the disk is slow. It leaves only once
 *   that change is answered, the staged changes are saved and the writer has them on the disk, read as raw bytes with
 *   nothing flushed by the test. Then settings.json alone, loaded into a new context (NativeSettings_Load), gives every
 *   archived cvar and the controls store of the running game.
 * At the end a fresh start reads the game's own record (volume, blood colour, split screen) back. A setting row this
 * test does not check is a failure, so a new Options row cannot ship without these two proofs. */
#include "persist.h"
#include "game/include/PORT/NATIVE_OPTIONS.H"
#include "native_json.h"
#include "native_controls_json.h"
#include "native_settings.h"
#include "afile/n64c_afile.h"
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

static NativeJson *controls_json(void)
{
    N64cControlSettings controls;
    NativeControls_Get(&controls);
    NativeJson *document = NativeJson_Object();
    if (document && !NativeControls_Write(document, &controls)) {
        NativeJson_Free(document);
        return NULL;
    }
    return document;
}

/* ---- the disk ---- */
/* settings.json as bytes on the disk this moment (malloc'd, NULL when there is no file). */
static char *disk_bytes(size_t *length)
{
    *length = 0;
    FILE *file = fopen(settings_path, "rb");
    if (!file) return NULL;
    char *bytes = malloc(NATIVE_JSON_MAX_DOCUMENT_BYTES);
    if (bytes) *length = fread(bytes, 1, NATIVE_JSON_MAX_DOCUMENT_BYTES, file);
    fclose(file);
    return bytes;
}

static unsigned long saves_submitted(void)
{
    N64cAFileStats stats;
    n64c_afile_stats(&stats);
    return stats.submitted;
}

/* Every save handed to the writer is committed: nothing queued or running, and nothing failed. */
static bool writer_idle(void)
{
    N64cAFileStats stats;
    n64c_afile_stats(&stats);
    return stats.failed == 0 && stats.submitted == stats.committed + stats.coalesced;
}

/* The disk as the open page found it: the bytes of settings.json and the writer's count of saves. */
static char *opened_bytes;
static size_t opened_length;
static unsigned long opened_saves;
static void remember_disk(void)
{
    Persist_Check(NativeSettings_Flush(), "the writer has every save on the disk as the page opens");
    free(opened_bytes);
    opened_bytes = disk_bytes(&opened_length);
    opened_saves = saves_submitted();
}

static void open_page(int page)
{
    Persist_Open(page);
    Persist_Frame();
    remember_disk();
}

/* A change staged and nothing written: with the writer flushed, settings.json holds the same bytes as when the page
 * opened, and no save was handed to the writer since. */
static bool disk_untouched(void)
{
    if (!NativeSettings_Flush()) return false;
    size_t length;
    char *bytes = disk_bytes(&length);
    const bool same = saves_submitted() == opened_saves && length == opened_length &&
                      (!length || (bytes && opened_bytes && !memcmp(bytes, opened_bytes, length)));
    free(bytes);
    return same;
}

/* settings.json as a new start reads it (NativeSettings_Load into a new context) gives every archived cvar the running
 * game keeps for the next start, and its controls store. */
static bool disk_is_game(const char *when)
{
    if (!NativeSettings_Flush()) return false;
    NativeJson *store = controls_json();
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
    NativeJson *loaded_store = controls_json();
    if (same) same = store && loaded_store && NativeJson_Equal(store, loaded_store);
    NativeJson_Free(store);
    NativeJson_Free(loaded_store);
    if (fresh) Com_Shutdown(fresh);
    free(fresh);
    return same;
}

/* settings.json as bytes on the disk this moment, with no flush: the member at section.key printed compactly. */
static bool raw_member_is(const char *section, const char *key, const char *json)
{
    size_t length;
    char *bytes = disk_bytes(&length);
    NativeJson *document = bytes ? NativeJson_Parse(bytes, length) : NULL;
    free(bytes);
    char *text = document ? NativeJson_Dump(NativeJson_Member(NativeJson_Member(document, section), key), -1, NULL) : NULL;
    const bool same = text && !strcmp(text, json);
    if (!same) fprintf(stderr, "disk: %s.%s is %s, expected %s\n", section, key, text ? text : "(none)", json);
    free(text);
    NativeJson_Free(document);
    return same;
}

/* The staged proof of a row: its change is in the game, and settings.json is untouched. */
static void staged(const char *caption, bool changed, const char *now)
{
    char what[200];
    snprintf(what, sizeof what, "%s changes the setting in the game (now %s)", caption, now);
    Persist_Check(changed, what);
    snprintf(what, sizeof what, "%s is staged: settings.json is not written", caption);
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
static void controls_row(const char *caption, NativeJson *before, const char *const *cvars, size_t count,
                         char values[][COM_VALUE])
{
    NativeJson *after = controls_json();
    bool changed = before && after && !NativeJson_Equal(before, after);
    for (size_t i = 0; i < count; ++i) changed |= strcmp(values[i], live_value(cvars[i])) != 0;
    NativeJson_Free(after);
    staged(caption, changed, "the controls store");
}

/* Go Back (A on GO BACK, or B) right after a change the host has not answered, on a slow disk: the page asks APPLY
 * CHANGES? only after the change is answered, and writes nothing while it asks. YES then leaves once the staged changes
 * are saved and the writer has them on the disk. */
static void leave_after(const char *page, bool with_b, const char *section, const char *key, const char *json)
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
    snprintf(what, sizeof what, "%s left with the save of its staged changes committed to the disk", page);
    Persist_Check(saves_submitted() > opened_saves && writer_idle(), what);
    if (section) {
        snprintf(what, sizeof what, "%s left with %s.%s = %s in the bytes on the disk", page, section, key, json);
        Persist_Check(raw_member_is(section, key, json), what);
    }
    Persist_SlowDisk(false);
    Persist_Close();
    snprintf(what, sizeof what, "every change staged on %s reloads from settings.json after YES", page);
    Persist_Check(disk_is_game(page), what);
}

/* ---- the Options session of one screen: dirty, clean again, a clean Go Back, B on the question, and NO ---- */
/* What NO must put back: every archived cvar as the next start keeps it, the controls store and the game's own record. */
static NativeJson *game_state(void)
{
    NativeJson *state = controls_json();
    NativeJson *cvars = NativeJson_Object(), *record = NativeJson_Array();
    for (size_t i = 0; state && cvars && i < live->cvars.count; ++i) {
        const Com_Cvar *var = &live->cvars.entries[i];
        const char *kept = (var->flags & COM_CVAR_ARCHIVE) ? Com_CvarArchivedValue(&live->cvars, var->name) : NULL;
        if (kept) NativeJson_Set(cvars, var->name, NativeJson_String(kept));
    }
    for (int i = 0; record && i < N64C_GAME_SETTINGS; ++i) NativeJson_Append(record, NativeJson_Integer(Persist_GameByte(i)));
    if (state) {
        NativeJson_Set(state, "archived", cvars);
        NativeJson_Set(state, "game_record", record);
    }
    return state;
}

static bool state_is(const NativeJson *saved, const char *when)
{
    NativeJson *now = game_state();
    const bool same = saved && now && NativeJson_Equal(saved, now);
    if (!same && saved && now) {
        const NativeJson *was = NativeJson_Member(saved, "archived"), *is = NativeJson_Member(now, "archived");
        for (size_t i = 0; i < NativeJson_Size(is); ++i) {
            size_t length;
            const char *name = NativeJson_KeyAt(is, i, &length);
            const char *a = NativeJson_GetString(NativeJson_Member(was, name), NULL);
            const char *b = NativeJson_GetString(NativeJson_At(is, i), NULL);
            if (!a || !b || strcmp(a, b)) fprintf(stderr, "%s: %s was \"%s\", is \"%s\"\n", when, name, a ? a : "", b ? b : "");
        }
        if (!NativeJson_Equal(NativeJson_Member(saved, "game_record"), NativeJson_Member(now, "game_record")))
            fprintf(stderr, "%s: the game's own record differs\n", when);
        for (size_t i = 0; i < NativeJson_Size(now); ++i) {
            size_t length;
            const char *key = NativeJson_KeyAt(now, i, &length);
            if (!strcmp(key, "archived") || !strcmp(key, "game_record") ||
                NativeJson_Equal(NativeJson_Member(saved, key), NativeJson_At(now, i)))
                continue;
            char *a = NativeJson_Dump(NativeJson_Member(saved, key), -1, NULL);
            char *b = NativeJson_Dump(NativeJson_At(now, i), -1, NULL);
            fprintf(stderr, "%s: controls %s was %s\n%s: controls %s is  %s\n", when, key, a ? a : "", when, key, b ? b : "");
            free(a);
            free(b);
        }
    }
    NativeJson_Free(now);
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
    if (change) edit_from = Persist_GameByte(N64C_GAME_MUSIC_VOLUME);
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
    NativeJson *saved = game_state();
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
                In_NativeSettingsDirty(NULL));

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
    NativeJson_Free(saved);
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
    N64cOutputTopology topology = {0};
    topology.monitors = 2;
    topology.monitor_select = 1;
    snprintf(topology.monitor[0], sizeof topology.monitor[0], "Studio Display");
    snprintf(topology.monitor[1], sizeof topology.monitor[1], "Side Display");
    topology.renderers = (1u << N64C_RENDERER_OPENGL) | (1u << N64C_RENDERER_VULKAN) | (1u << N64C_RENDERER_SOFTWARE);
    topology.adapters = 2;
    snprintf(topology.adapter[0], sizeof topology.adapter[0], "Integrated GPU");
    snprintf(topology.adapter[1], sizeof topology.adapter[1], "Discrete GPU");
    topology.audio_devices = 2;
    snprintf(topology.audio_device[0], sizeof topology.audio_device[0], "Speakers");
    snprintf(topology.audio_device[1], sizeof topology.audio_device[1], "Headset");
    n64c_settings_output_topology(&topology);
    n64c_settings_video_msaa_caps(N64C_VIDEO_MSAA_2X | N64C_VIDEO_MSAA_4X | N64C_VIDEO_MSAA_8X);

    list_session("Video Display", OPT_PAGE_VIDEO, "VSYNC:");
    list_session("Graphics", OPT_PAGE_VIDEO, "DYNAMIC LIGHTING:");
    list_session("Interface", OPT_PAGE_VIDEO, "FPS COUNTER:");
    open_page(OPT_PAGE_VIDEO);
    /* The start is fullscreen: a window first, whose size the Resolution row then steps, then a borderless one. */
    list_row("DISPLAY MODE:", MOVE_TO, N64C_WIN_WINDOWED, (const char *const[]){"r_fullscreen"}, 1);
    list_row("RESOLUTION:", MOVE_RIGHT_OF_CENTRE, 0, (const char *const[]){"r_windowWidth", "r_windowHeight"}, 2);
    list_row("ASPECT RATIO:", MOVE_TO, N64C_ASPECT_16_9, (const char *const[]){"r_aspectRatio"}, 1);
    list_row("DISPLAY MODE:", MOVE_TO, N64C_WIN_BORDERLESS, (const char *const[]){"r_fullscreen"}, 1);
    Persist_Frame(); /* the Monitor row follows the mode in force: live in a borderless window */
    list_row("MONITOR:", MOVE_TO, 1, (const char *const[]){COM_CVAR_DISPLAY}, 1);
    list_row("FRAME RATE:", MOVE_TO, 1, (const char *const[]){"r_fpsUnlock", "r_fpsCap"}, 2);
    list_row("VSYNC:", MOVE_NEXT, 0, (const char *const[]){"r_vsync", "r_vrr"}, 2);
    slider_row("BRIGHTNESS:", 73, "r_brightness");
    list_row("TEXTURE FILTER:", MOVE_TO, 2, (const char *const[]){"r_textureFilter"}, 1);
    list_row("ANTI-ALIASING:", MOVE_RIGHT_OF_CENTRE, 0, (const char *const[]){"r_msaa"}, 1);
    list_row("DYNAMIC LIGHTING:", MOVE_NEXT, 0, (const char *const[]){"r_dynamicLighting"}, 1);
    list_row("LIGHTING MODE:", MOVE_TO, N64C_LIGHTING_ENHANCED, (const char *const[]){"r_lightingMode"}, 1);
    list_row("SHADOW QUALITY:", MOVE_TO, N64C_SHADOW_QUALITY_MEDIUM, (const char *const[]){"r_shadowQuality"}, 1);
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
    leave_after("Video Options", false, "hud", "show_fps", shown ? "true" : "false");
    Persist_Check(raw_member_is("video", "renderer", "\"vulkan\"") && raw_member_is("graphics", "texture_filter", "2"),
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
    Persist_Check(Persist_GameByte(N64C_GAME_MUSIC_VOLUME) == 77 && Persist_GameByte(N64C_GAME_SOUND_VOLUME) == 33,
                  "the Music and Sound bars write the game's own volume bytes live");
    Persist_SetSlider(Persist_RowOf("MUSIC:"), 99);
    Persist_Frame();
    leave_after("Sound Options", true, "audio", "music_volume", "99");
    Persist_Check(raw_member_is("audio", "sound_volume", "33"), "Sound Options left with SOUND on the disk too");

    open_page(OPT_PAGE_SOUND_OUTPUT);
    list_row("AUDIO DEVICE:", MOVE_TO, 2, (const char *const[]){COM_CVAR_AUDIO_DEVICE}, 1);
    list_row("SPEAKER LAYOUT:", MOVE_TO, N64C_LAYOUT_STEREO, (const char *const[]){COM_CVAR_AUDIO_CHANNELS}, 1);
    list_row("SPATIAL AUDIO:", MOVE_TO, N64C_SPATIAL_HRTF, (const char *const[]){COM_CVAR_AUDIO_SPATIAL}, 1);
    Persist_MoveList(Persist_RowOf("SPATIAL AUDIO:"), N64C_SPATIAL_SURROUND);
    leave_after("Audio Output", false, "audio", "spatial", "\"surround\"");
}

/* The cartridge closed the Cheats screen: the port holds it until it may leave, asking APPLY CHANGES? when it must. */
static bool cheats_leave_until(int asked)
{
    bool held = true;
    for (int i = 0; i < 12 && held && Persist_AppliesAsked() == asked; ++i) {
        held = Persist_CheatsLeave() != 0;
        Persist_WindowTick();
    }
    return held;
}

static void cheats_session(void)
{
    remember_disk();
    Persist_OpenCheats();
    Persist_UpdateCheats();
    NativeJson *saved = game_state();
    Persist_Check(!strcmp(Persist_CheatsBackCaption(), "GO BACK"), "Cheats shows GO BACK with nothing changed");
    const int shown = Persist_CheatShown(0);
    Persist_MoveCheat(0, !shown);
    settle();
    Persist_UpdateCheats();
    Persist_Check(!strcmp(Persist_CheatsBackCaption(), "GO BACK*") && disk_untouched(),
                  "Cheats shows GO BACK* once ENABLE ALL CHEATS differs from the saved setting");
    Persist_MoveCheat(0, shown);
    settle();
    Persist_UpdateCheats();
    Persist_Check(!strcmp(Persist_CheatsBackCaption(), "GO BACK") && state_is(saved, "Cheats"),
                  "Cheats loses the asterisk once ENABLE ALL CHEATS is the saved setting again");
    int asked = Persist_AppliesAsked();
    Persist_Check(!cheats_leave_until(asked) && Persist_AppliesAsked() == asked && disk_untouched(),
                  "Cheats with nothing changed leaves at once with no question and no write");
    Persist_CloseCheats();

    Persist_OpenCheats();
    Persist_MoveCheat(1, !Persist_CheatShown(1));
    settle();
    Persist_UpdateCheats();
    Persist_Check(cheats_leave_until(asked) && Persist_AppliesAsked() == asked + 1 && disk_untouched(),
                  "the closed Cheats screen with a change asks APPLY CHANGES? before it leaves");
    Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_NO);
    Persist_Check(!cheats_leave_until(asked + 1) && state_is(saved, "Cheats") && disk_untouched(),
                  "NO on Cheats leaves it with the settings put back as saved and nothing written");
    Persist_CloseCheats();
    NativeJson_Free(saved);
}

static void cheats_screen(void)
{
    cheats_session();
    remember_disk();
    Persist_OpenCheats();
    Persist_MoveCheat(0, 1);
    Persist_MoveCheat(1, 1); /* waits behind the first request */
    Persist_UpdateCheats();
    Persist_WindowTick();
    Persist_UpdateCheats();
    Persist_WindowTick();
    Persist_UpdateCheats();
    staged("ENABLE ALL CHEATS:", !strcmp(live_value("g_enableAllCheats"), "1"), live_value("g_enableAllCheats"));
    staged("ENABLE ALL UNLOCKS:", !strcmp(live_value("g_enableAllUnlocks"), "1"), live_value("g_enableAllUnlocks"));
    /* Unlocks moved back, still unanswered, then the cartridge closes its screen: it asks first and YES saves. */
    Persist_MoveCheat(1, 0);
    const int asked = Persist_AppliesAsked();
    Persist_Check(cheats_leave_until(asked) && Persist_AppliesAsked() == asked + 1,
                  "the closed Cheats screen answers its unanswered move, then asks APPLY CHANGES?");
    Persist_Confirm(PERSIST_PAGE_APPLY_CHANGES, PERSIST_YES);
    Persist_Check(!cheats_leave_until(asked + 1), "YES on Cheats lets it leave once its changes are saved");
    Persist_CloseCheats();
    Persist_WindowTick();
    Persist_Check(!strcmp(live_value("g_enableAllCheats"), "1") && !strcmp(live_value("g_enableAllUnlocks"), "0"),
                  "closing Cheats with a move unanswered applies it");
    Persist_Check(disk_is_game("Cheats"), "leaving Cheats saves its staged changes and they reload from settings.json");
}

static void match_volume_screen(void)
{
    remember_disk();
    Persist_OpenMatchVolume();
    Persist_SetGameByte(N64C_GAME_MUSIC_VOLUME, 12);
    Persist_Check(disk_untouched(), "a level the match volume screen changes is staged while it is open");
    Persist_CloseMatchVolume();
    Persist_WindowTick();
    Persist_Check(!strcmp(live_value("s_musicVolume"), "12") && !strcmp(live_value("s_soundVolume"), "33"),
                  "a level the match volume screen changed is archived when it closes, the other stays");
    Persist_Check(disk_is_game("match volume"), "leaving the match volume screen saves it and it reloads");
}

static void game_page(void)
{
    n64c_languages_set((const char *const[]){"en", "fr", "it"}, (const char *const[]){"ENGLISH", "FRANCAIS", "ITALIANO"}, 3);
    n64c_censored_models_set(N64C_CENSORED_AVAILABLE);
    n64c_frag_tag_fix_set(1);
    list_session("Game Options Match", OPT_PAGE_GAME, "BLOOD COLOR:");
    list_session("Game Options General", OPT_PAGE_GAME, "SKIP INTRO MOVIE:");
    list_session("Game Options N64", OPT_PAGE_GAME, "EXPANSION PAK:");
    open_page(OPT_PAGE_GAME);
    list_row("BLOOD COLOR:", MOVE_TO, 2, (const char *const[]){"g_bloodColor"}, 1);
    list_row("2 PLAYER LAYOUT:", MOVE_TO, 1, (const char *const[]){"g_twoPlayerLayout"}, 1);
    list_row("3 PLAYER LAYOUT:", MOVE_NEXT, 0, (const char *const[]){"g_threePlayerLayout"}, 1);
    Persist_Check(Persist_GameByte(N64C_GAME_BLOOD_COLOR) == 2 && Persist_GameByte(N64C_GAME_TWO_PLAYER_LAYOUT) == 1,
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
    leave_after("Game Options", true, "game", "blood_color", "0");
    Persist_Check(raw_member_is("game", "mod", "\"arcade\"") && raw_member_is("n64", "controller_pak", "\"off\"") &&
                      raw_member_is("game", "two_player_layout", "1"),
                  "Game Options left with the mod, the Controller Pak and the split screen on the disk");

    /* Player Settings: the per-player HUD LAYOUT persists cleanly across P1 and P2. */
    Persist_SetSelectedPlayer(0);
    list_session("Player Settings", OPT_PAGE_PLAYER_SETTINGS, "HUD LAYOUT:");
    open_page(OPT_PAGE_PLAYER_SETTINGS);
    list_row("HUD LAYOUT:", MOVE_NEXT, 0, (const char *const[]){"r_hudCorners1"}, 1);
    leave_after("Player Settings", false, "players", "p1_hud_corners",
                !strcmp(live_value("r_hudCorners1"), "1") ? "true" : "false");
    Persist_SetSelectedPlayer(1);
    open_page(OPT_PAGE_PLAYER_SETTINGS);
    list_row("HUD LAYOUT:", MOVE_NEXT, 0, (const char *const[]){"r_hudCorners2"}, 1);
    leave_after("Player Settings P2", false, "players", "p2_hud_corners",
                !strcmp(live_value("r_hudCorners2"), "1") ? "true" : "false");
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
    N64cAssignView before_view, after_view;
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
    leave_after("Select Players", true, NULL, NULL, NULL);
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
        NativeJson *before = controls_json();
        Persist_Direction(row, 1);
        settle();
        controls_row(captions[i], before, NULL, 0, NULL);
        NativeJson_Free(before);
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
    leave_after(what, false, NULL, NULL, NULL);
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
    NativeJson *before = controls_json();
    edit();
    settle();
    settle();
    controls_row(caption, before, binding_cvars, BINDING_CVARS, values);
    NativeJson_Free(before);
}

enum { KEY_F13 = 104, KEY_F14 = 105 }; /* SDL scancodes no default binding uses */
static void capture_f13(void)
{
    Persist_NextCapture((N64cBind){N64C_BIND_KEY, 0, KEY_F13});
    Persist_Accept(Persist_BindingFirstRow());
}
static void clear_binding(void) { Persist_ClearFirstBinding(); }
static void reset_bindings(void)
{
    Persist_Accept(Persist_BindingResetRow());
    Persist_ConfirmYes(PERSIST_PAGE_BINDINGS_RESET);
}

/* The first action row's cell bound to a key (F13), and bound back to the input it held. */
static N64cBind first_binding;
static void capture_first(N64cBind bind)
{
    Persist_NextCapture(bind);
    Persist_Accept(Persist_BindingFirstRow());
    Persist_WindowTick();
    Persist_Frame();
}
static void edit_binding(bool change)
{
    if (change) first_binding = Persist_FirstBinding();
    capture_first(change ? (N64cBind){N64C_BIND_KEY, 0, KEY_F13} : first_binding);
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
    Persist_NextCapture((N64cBind){N64C_BIND_KEY, 0, KEY_F14});
    Persist_Accept(Persist_BindingFirstRow());
    Persist_WindowTick();
    Persist_Frame();
    Persist_WindowTick();
    Persist_Frame();
    leave_after("Game Bindings", true, NULL, NULL, NULL);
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

/* A new start: settings.json alone gives back the game's own record. */
static void fresh_start(void)
{
    Persist_Check(disk_is_game("at the end"), "every archived cvar and the controls store round trip through settings.json");
    Com_Context *fresh = calloc(1, sizeof *fresh);
    Persist_Check(fresh && Persist_FreshLoad(fresh, user), "a new start loads settings.json");
    int archived = 0;
    for (size_t i = 0; fresh && i < fresh->cvars.count; ++i) archived += !!(fresh->cvars.entries[i].flags & COM_CVAR_ARCHIVE);
    printf("persistence: %d archived cvars round trip\n", archived);

    N64cOptions options;
    Persist_Check(fresh && Persist_ReadOptions(fresh, &options), "a new start reads its options");
    const unsigned all = (1u << N64C_GAME_SETTINGS) - 1;
    Persist_Check(options.game.chosen == all && options.game.value[N64C_GAME_MUSIC_VOLUME] == 12 &&
                      options.game.value[N64C_GAME_SOUND_VOLUME] == 33 &&
                      options.game.value[N64C_GAME_BLOOD_COLOR] == 0 &&
                      options.game.value[N64C_GAME_TWO_PLAYER_LAYOUT] == 1,
                  "a new start reads Music, Sound, Blood Color and 2 Player Layout as chosen");
    n64c_menu_configure(&options, 0, &(N64cPresentationCaps){0});
    const int cart[N64C_GAME_SETTINGS] = {200, 160, 1, 0};
    for (int i = 0; i < N64C_GAME_SETTINGS; ++i) Persist_SetGameByte(i, cart[i]);
    NativeOptions_BootGameSettings();
    Persist_Check(Persist_GameByte(N64C_GAME_MUSIC_VOLUME) == 12 && Persist_GameByte(N64C_GAME_SOUND_VOLUME) == 33 &&
                      Persist_GameByte(N64C_GAME_BLOOD_COLOR) == 0 && Persist_GameByte(N64C_GAME_TWO_PLAYER_LAYOUT) == 1,
                  "the first game frame puts the chosen settings into the game's own record");
    Persist_SetGameByte(N64C_GAME_MUSIC_VOLUME, 5);
    NativeOptions_BootGameSettings();
    Persist_Check(Persist_GameByte(N64C_GAME_MUSIC_VOLUME) == 5, "the start puts them back once a run");
    Persist_SetGameByte(N64C_GAME_BLOOD_COLOR, 2);
    NativeOptions_RestoreGameSettings();
    Persist_Check(Persist_GameByte(N64C_GAME_MUSIC_VOLUME) == 12 && Persist_GameByte(N64C_GAME_BLOOD_COLOR) == 0,
                  "a Controller Pak session load is followed by the player's chosen settings");
    N64cOptions unchosen = options;
    unchosen.game.chosen = 0;
    n64c_menu_configure(&unchosen, 0, &(N64cPresentationCaps){0});
    for (int i = 0; i < N64C_GAME_SETTINGS; ++i) Persist_SetGameByte(i, cart[i]);
    NativeOptions_RestoreGameSettings();
    bool kept = true;
    for (int i = 0; i < N64C_GAME_SETTINGS; ++i) kept &= Persist_GameByte(i) == cart[i];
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
    n64c_base_versions_set(carts, carts, 2, 0);
    N64cOptions options;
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
    snprintf(settings_path, sizeof settings_path, "%s/" RAGE_SETTINGS_FILE, user);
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
