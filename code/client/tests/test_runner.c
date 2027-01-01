/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner's program side with fakes at the game, pad, screen and SDL seams: refused command lines, the summary of
 * good and cut off reports, and one measured run whose pictures arrive at 984 Hz and 37 Hz. argv[1] is a scratch folder
 * the test may write. No window opens. */
#include "client/cl_runner.h"
#include "client/cl_runner_catalog.h"
#include "client/cl_runner_render.h"
#include "client/cl_runner_rig.h"
#include "game/include/PORT/RUNNER_MATCH.H"
#include "input/in_runner.h"
#include "input/in_script.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "ui/ui_screen.h"
#include <SDL3/SDL.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static uint64_t now_ns = 1;
static unsigned quits;

/**
 * The fake clock.
 *
 * @return The time the test set.
 */
Uint64 SDL_GetTicksNS(void) {
    return now_ns;
}

/* The console of a game whose frame holds several ticks: the events the runner pushed wait for the next pump. */
enum { EVENTS_MAX = 32 };
static struct {
    Uint32 types[EVENTS_MAX];
    const char *texts[EVENTS_MAX];
    SDL_Scancode keys[EVENTS_MAX];
    size_t count;
    bool open;
    const char *typed[EVENTS_MAX]; /* the lines that reached an open console */
    size_t lines, lost;
} fake_console;

/**
 * Counts the quit events and holds the events of the console keys.
 *
 * @param event The event.
 * @return True.
 */
bool SDL_PushEvent(SDL_Event *event) {
    quits += event->type == SDL_EVENT_QUIT;
    const bool key = event->type == SDL_EVENT_KEY_DOWN;
    if (!key && event->type != SDL_EVENT_TEXT_INPUT)
        return true;
    Test_Check(fake_console.count < EVENTS_MAX, "the keys of one frame");
    const size_t at = fake_console.count++;
    fake_console.types[at] = event->type;
    fake_console.keys[at] = key ? event->key.scancode : SDL_SCANCODE_UNKNOWN;
    fake_console.texts[at] = key ? NULL : event->text.text;
    return true;
}

/* As the game does it: typed text is taken while the events are read, and the console key acts at the pump after them. */
static void pump_console(void) {
    unsigned toggles = 0;
    for (size_t i = 0; i < fake_console.count; ++i) {
        if (fake_console.types[i] == SDL_EVENT_KEY_DOWN)
            toggles += fake_console.keys[i] == SDL_SCANCODE_GRAVE;
        else if (fake_console.open)
            fake_console.typed[fake_console.lines++] = fake_console.texts[i];
        else
            ++fake_console.lost;
    }
    fake_console.count = 0;
    if (toggles % 2)
        fake_console.open = !fake_console.open;
}

int Runner_ConsoleOpen(void) {
    return fake_console.open;
}

/**
 * The fake error text.
 *
 * @return An empty text.
 */
const char *SDL_GetError(void) {
    return "";
}

static int menu_top = -1;

/**
 * The menu page the test set, and no notice.
 *
 * @param layer The layer asked.
 * @return The page, else -1.
 */
int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? menu_top : -1;
}

/**
 * No match runs.
 *
 * @return 0.
 */
int Runner_MatchInPlay(void) {
    return 0;
}

/**
 * No level is in play.
 *
 * @return -1.
 */
int Runner_LevelInPlay(void) {
    return -1;
}

/**
 * No bot is seated.
 *
 * @return 0.
 */
int Runner_BotsSeated(void) {
    return 0;
}

/**
 * No chicken lives.
 *
 * @return 0.
 */
int Chickens_Alive(void) {
    return 0;
}

/**
 * No chicken stands apart.
 *
 * @return 0.
 */
int Chickens_Apart(void) {
    return 0;
}

/**
 * The weapon check is not under test.
 *
 * @param condition Ignored.
 * @param restart Ignored.
 * @param arms Ignored.
 */
void Weapon_CheckArms(int condition, int restart, RunnerArms arms[RUNNER_SEATS]) {
    (void)condition;
    (void)restart;
    (void)arms;
}

/**
 * Takes a scripted pad.
 *
 * @param player Port.
 * @param buttons Ignored.
 * @param stick_x Ignored.
 * @param stick_y Ignored.
 * @return 0.
 */
int IN_ScriptPad(int player, uint16_t buttons, int stick_x, int stick_y) {
    (void)buttons;
    (void)stick_x;
    (void)stick_y;
    Test_Check(player >= 0 && player < RUNNER_PADS, "one of the ports");
    return 0;
}

/**
 * No match runs, so no step of it is reported.
 *
 * @return 0.
 */
uint64_t Com_RngSharedStep(void) {
    return 0;
}

/**
 * Never reached with no match.
 *
 * @param bytes Ignored.
 * @return MOTECH_OK.
 */
int Com_RngSharedWrite(uint8_t *bytes) {
    (void)bytes;
    return MOTECH_OK;
}

/**
 * The faked device list: id 1 is virtual, every other id is a real controller.
 *
 * @param id The id asked about.
 * @return True for id 1.
 */
bool SDL_IsJoystickVirtual(SDL_JoystickID id) {
    return id == 1;
}

/**
 * Boots the runner with a command line and ends the run at once, which frees the run line that Boot made and that no check
 * reads. The scenario and its status stay.
 *
 * @param count Number of words.
 * @param words The words after the program name.
 * @return What RageRunner_Boot answered.
 */
static int boot(int count, const char *const *words) {
    static char text[16][512];
    static char *line[17];
    int argc = count + 1;
    Com_Text(text[0], sizeof text[0], "game");
    for (int i = 0; i < count; ++i)
        Com_Text(text[i + 1], sizeof text[0], "%s", words[i]);
    for (int i = 0; i < argc; ++i)
        line[i] = text[i];
    line[argc] = NULL;
    char **argv = line;
    const int answered = RageRunner_Boot(&argc, &argv);
    (void)RageRunner_Exit(0);
    return answered;
}

#define BOOT(...) \
    boot((int)(sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *)), (const char *const[]){__VA_ARGS__})

/** A command line that is wrong is refused and leaves no scenario behind. */
static void refused_lines(void) {
    Test_Check(BOOT("+set", "a", "1") == -1, "a normal run goes on");
    Test_Check(BOOT("--runner") == 2, "a scenario needs a name");
    Test_Check(BOOT("--runner", "menus", "--runner-report") == 2, "a report needs a path");
    Test_Check(BOOT("--runner-summary") == 2, "a summary needs a folder");
    Test_Check(BOOT("--runner", "no-such") == 2, "no such scenario");
    static const char *const speeds[] = {"fast", "", "-1", "1001", "1x", " 1", "99999999999999999999"};
    for (size_t i = 0; i < sizeof speeds / sizeof speeds[0]; ++i)
        Test_Check(BOOT("--runner", "menus", "--runner-speed", speeds[i]) == 2, "no such speed");
    Test_Check(BOOT("--runner", "menus", "--runner-steps", "start nonsense") == 2, "no such step");
    Test_Check(BOOT("--runner", "menus", "--runner-arena", "nowhere") == 2, "no such arena");
    Test_Check(BOOT("--runner-vibration-pad", "1") == 2, "a vibration pad needs a scenario");
    Test_Check(BOOT("--runner", "menus", "--runner-vibration-pad") == 2, "a vibration pad needs a name");
    static const char *const pads[] = {"", "0", "9", "12", "all", "XBOX", "-1"};
    for (size_t i = 0; i < sizeof pads / sizeof pads[0]; ++i)
        Test_Check(BOOT("--runner", "menus", "--runner-vibration-pad", pads[i]) == 2, "no such virtual pad");
    Test_Check(!IN_RunnerActive() && !IN_RunnerRefuses(2), "a normal or refused line keeps every controller");
    Test_Check(RageRunner_Speed() == 1 && RageRunner_Exit(7) == 7, "no scenario runs");
}

/**
 * Writes a file in the scratch folder, or removes it.
 *
 * @param folder The folder.
 * @param name File name.
 * @param text Its text, NULL to remove it.
 */
static void place(const char *folder, const char *name, const char *text) {
    char path[512];
    Com_Text(path, sizeof path, "%s/%s", folder, name);
    if (!text) {
        const bool gone = remove(path) == 0 || errno == ENOENT;
        Test_Check(gone, "the file is removed");
        return;
    }
    FILE *f = fopen(path, "wb");
    Test_Check(f != NULL, "a scratch file");
    (void)fputs(text, f);
    Test_Check(fclose(f) == 0, "written");
}

/**
 * Reads a file of the scratch folder.
 *
 * @param folder The folder.
 * @param name File name.
 * @return Its text in a static buffer.
 */
static const char *slurp(const char *folder, const char *name) {
    static char text[65536];
    char path[512];
    Com_Text(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "rb");
    Test_Check(f != NULL, "the file is there");
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    Test_Check(fclose(f) == 0, "the read file closes");
    return text;
}

/**
 * A report that was cut off fails the summary and stays out of summary.json.
 *
 * @param folder The scratch folder.
 */
static void summaries(const char *folder) {
    place(folder, "menus.json", "{\"status\": \"passed\", \"fps\": {\"min_fps\": 37.00, \"p1_fps\": nan}}\n");
    static const char *const cut[] = {"{\"status\": \"passed\", \"fps\": {\"min_fps\": 37}", "", "passed",
                                      "{\"status\": \"passed\"} trailing", "{\"status\": \"passed\", \"name\": \"}"};
    for (size_t i = 0; i < sizeof cut / sizeof cut[0]; ++i) {
        place(folder, "1p-hopeless.json", cut[i]);
        Test_Check(BOOT("--runner-summary", folder) == 1, "a cut off report fails");
        const char *summary = slurp(folder, "summary.json");
        Test_Check(strstr(summary, "\"ran\": 2, \"failed\": 1") && strstr(summary, "malformed report"),
                   "it is counted and named");
    }
    place(folder, "1p-hopeless.json", NULL);
    Test_Check(BOOT("--runner-summary", folder) == 0, "the whole report passes");
    Test_Check(strstr(slurp(folder, "summary.json"), "\"ran\": 1, \"failed\": 0") != NULL, "one ran");
    place(folder, "menus.json", NULL);
    Test_Check(BOOT("--runner-summary", folder) == 1, "a folder with no report fails");
}

/**
 * A run keeps real controllers closed and every seat still, and a vibration pad is one seat or one make.
 */
static void gamepad_rules(void) {
    Test_Check(BOOT("--runner", "menus") == -1 && IN_RunnerActive(), "a run starts the rules");
    Test_Check(IN_RunnerRefuses(2) && !IN_RunnerRefuses(1), "only a virtual pad opens");
    for (int seat = 0; seat < RUNNER_PADS; ++seat)
        Test_Check(!IN_RunnerNames(seat, 0x045e, 0x028e), "no pad vibrates by default");
    Test_Check(BOOT("--runner", "menus", "--runner-vibration-pad", "3") == -1, "a seat is named");
    Test_Check(IN_RunnerNames(2, 0, 0) && !IN_RunnerNames(0, 0, 0) && IN_RunnerRefuses(2), "that seat alone");
    Test_Check(BOOT("--runner", "menus", "--runner-vibration-pad", "ps5") == -1, "a make is named");
    Test_Check(IN_RunnerNames(1, 0x054c, 0x0ce6) && !IN_RunnerNames(2, 0x045e, 0x028e), "that make alone");
}

/**
 * One measured run: 98 pictures at 984 Hz and 2 at 37 Hz, then the report and the quit.
 *
 * @param folder The scratch folder.
 */
static void measured_run(const char *folder) {
    static char report[512];
    Com_Text(report, sizeof report, "%s/run.json", folder);
    static char words[][24] = {"game",           "--runner",    "menus", "--runner-speed", "0",
                               "--runner-steps", "measure=101", "+set",  "name",           "value"};
    static char flag[] = "--runner-report";
    static char *line[] = {words[0], words[1], words[2], words[3], words[4], words[5], words[6],
                           flag,     report,   words[7], words[8], words[9], NULL};
    int argc = 12;
    char **argv = line;
    Test_Check(RageRunner_Boot(&argc, &argv) == -1, "the run starts");
    Test_Check(argc == 34 && strcmp(argv[0], "game") == 0 && strcmp(argv[1], "+set") == 0 &&
                   strcmp(argv[31], "+set") == 0 && strcmp(argv[33], "value") == 0 && argv[34] == NULL,
               "the runner's settings come ahead of the caller's");
    Test_Check(RageRunner_Speed() == 0, "unpaced");
    RageRunner_LiveOpen();
    for (int poll = 1; poll <= 102 && !quits; ++poll) {
        RageRunner_Poll();
        now_ns += poll == 40 || poll == 80 ? 1000000000 / 37 : 1000000000 / 984;
        RageRunner_UnlockCheck(1);
        RageRunner_Picture();
        RageRunner_Interval();
    }
    Test_Check(quits == 1, "the window is asked to close once");
    RageRunner_Interval();
    RageRunner_LiveClose();
    Test_Check(quits == 1 && RageRunner_Exit(5) == 0, "the run passed");
    const char *text = slurp(folder, "run.json");
    Test_Check(strstr(text, "\"status\": \"passed\"") && strstr(text, "\"frames\": 100, \"seconds\""), "100 frames");
    Test_Check(strstr(text, "\"min_fps\": 37.00, \"p1_fps\": 37.00") && strstr(text, "\"median_fps\": 984.25") &&
                   strstr(text, "\"max_fps\": 984.25"),
               "the figures of both rates");
    Test_Check(strstr(text, "\"available\": 0") && text[strlen(text) - 2] == '}', "a whole report");
}

/** What the renderer of the test made so far. */
static RunnerRenderWork made;

/** Tells the runner what was made. */
static bool work(RunnerRenderWork *out) {
    *out = made;
    return true;
}

/**
 * A sweep over three previews twice: the first lap makes a texture for each and has a slow picture on the second, the other lap
 * makes nothing. The report tells the laps apart.
 *
 * @param folder The scratch folder.
 */
static void sweep_run(const char *folder) {
    char report[512];
    const int length = snprintf(report, sizeof report, "%s/sweep.json", folder);
    Test_Check(length > 0 && (size_t)length < sizeof report, "the path of the report fits");
    const RunnerRenderHooks hooks = {.work = work};
    runner_render_install(&hooks);
    Test_Check(BOOT("--runner", "menus", "--runner-steps", "flick=500 flick=500", "--runner-report", report) == -1, "it starts");
    int asked = 0;
    for (int poll = 0; poll < 200; ++poll) {
        RageRunner_Poll();
        int place = -1;
        const int moved = Runner_TakePreview(7, 3, 1, &place);
        if (moved) Test_Check(place == asked++ % 3, "the page is sent from preview to preview");
        if (moved && asked <= 3) made.textures += 1, made.texture_bytes += 1024;
        /* The slow picture takes five turns of the loop, four of which draw nothing. */
        const int slow = moved && asked == 2;
        for (int turn = 0; turn < (slow ? 5 : 1); ++turn) {
            now_ns += slow ? 10000000 : 1000000;
            made.pictures += turn == (slow ? 4 : 0);
            RageRunner_Picture();
        }
    }
    Test_Check(asked == 6, "two laps of three");
    RageRunner_Interval();
    Test_Check(RageRunner_Exit(5) == 0, "the run passed");
    runner_render_install(NULL);
    const char *first = strstr(slurp(folder, "sweep.json"), "\"windows\": [");
    Test_Check(first != NULL, "the report has the steps");
    const char *second = strstr(first + 13, "{\"step\": \"scripted step\", ");
    second = second ? strstr(second + 1, "{\"step\": \"scripted step\", ") : NULL;
    Test_Check(second != NULL, "one for each lap");
    const char *slow = strstr(first, "50.00"), *many = strstr(first, "\"textures_made\": 3"), *none = strstr(second, "\"textures_made\": 0");
    Test_Check(slow && slow < second && !strstr(second, "50.00"), "the slow picture belongs to the first lap");
    Test_Check(many && many < second && none, "and so do the textures");
}

/** The bot AI pilots the human's seat only while a scenario with one human runs. */
static void bot_pilot(void) {
    Test_Check(BOOT("--runner", "4p-splitscreen-hopeless") == -1 && !Runner_BotPilot(), "four humans");
    Test_Check(BOOT("--runner", "4bot-demo-hopeless") == -1 && !Runner_BotPilot(), "an attract demo");
    Test_Check(BOOT("--runner", "menus") == -1 && Runner_BotPilot(), "a one player scenario");
    Test_Check(BOOT("--runner", "1p-hopeless") == -1 && Runner_BotPilot(), "one player");
}

/** The one weapon that the pack of the test brings. */
static int pack_weapon(const char *name) {
    return strcmp(name, "fixture:zapper") == 0 ? 64 : -1;
}

/** A weapon of a pack is looked up on the first tick, since no pack is mounted when the command line is read. */
static void pack_loadouts(void) {
    RunnerMatch match = {0};
    Test_Check(BOOT("--runner", "menus", "--runner-loadouts", "nothing") == 2, "a wrong name of the game is refused at once");
    Test_Check(BOOT("--runner", "menus", "--runner-steps", "start", "--runner-loadouts", "fixture:zapper,3") == -1,
               "a name of a pack waits for the packs");
    Com_MatchWeaponsSet(pack_weapon, NULL);
    RageRunner_Poll();
    Test_Check(Runner_TakeMatch(RUNNER_OWNER_MAIN_MENU, &match) == 1 && match.loadouts[0] == 64 && match.loadouts[1] == 3,
               "the match seats the weapon of the pack");
    Test_Check(BOOT("--runner", "menus", "--runner-loadouts", "fixture:gone") == -1, "a name that no pack has starts");
    RageRunner_Poll();
    Test_Check(RageRunner_Exit(0) != 0, "and fails the run");
    Com_MatchWeaponsSet(NULL, NULL);
}

/** A slow frame holds seven ticks. Every console line still reaches an open console, and the console closes after it. */
static void console_lines_on_a_slow_frame(void) {
    enum { TICKS_PER_FRAME = 7, POLLS = 400 };
    Test_Check(BOOT("--runner", "console-demo-3bot-stronghold") == -1, "the console demo starts");
    menu_top = RUNNER_OWNER_MAIN_MENU;
    for (int poll = 1; poll <= POLLS; ++poll) {
        RageRunner_Poll();
        if (poll % TICKS_PER_FRAME == 0)
            pump_console();
    }
    menu_top = -1;
    Test_Check(fake_console.lost == 0 && fake_console.lines == 3, "no line is lost");
    Test_Check(strcmp(fake_console.typed[0], "players 0") == 0 && strcmp(fake_console.typed[1], "bots 3") == 0 &&
                   strcmp(fake_console.typed[2], "map stronghold") == 0,
               "the lines arrive in order");
    Test_Check(!fake_console.open, "the console is closed again");
}

/**
 * Runs the runner checks.
 *
 * @param argc Argument count.
 * @param argv The scratch folder is argv[1]. The word sweep after it runs the sweep alone.
 * @return 0 when every check passed.
 */
int main(int argc, char **argv) {
    if (argc == 3) { /* a process has one run */
        Test_Check(strcmp(argv[2], "sweep") == 0, "the other run");
        sweep_run(argv[1]);
        return 0;
    }
    Test_Check(argc == 2, "a scratch folder");
    refused_lines();
    Test_Check(!Runner_BotPilot(), "no scenario runs");
    summaries(argv[1]);
    gamepad_rules();
    measured_run(argv[1]);
    bot_pilot();
    pack_loadouts();
    console_lines_on_a_slow_frame();
    return 0;
}
