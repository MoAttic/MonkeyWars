/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The view of a bot match passed by command and by the cycle: the camera goes to the asked bot on the next built frame, a
 * bot another camera follows keeps its own, no press is lost and a refusal names its reason. The real showcase unit runs
 * over fakes of the game calls it makes. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "motech/engine.h"

#include "TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/LEVEL_TOUR.H"
#include "PORT/SHOWCASE.H"
#include "test_check.h"

enum { MATCH = 13, TOUR = 12, MENU = 11, BOTS = 4, FIRST_BOT = 4, HUMAN = BOTS, PLAYERS = BOTS + 1, SECOND = GAME_AUTHORED_HZ };

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
Shared_World g_world;

static MoTechEngine *engine;
static SharedPlayer players[PLAYERS]; /* the bots of slots 4 to 7, then a human in slot 0 */
enum { VIEWS = 2 };
static GameplayCamera cameras[VIEWS];
static int cleared_messages, cleared_fades;
static CCameraText lines[16]; /* the lines posted to the player views, in order */
static const GameplayCamera *line_views[sizeof lines / sizeof lines[0]]; /* the view of each */
static int posted;
static char last[128];

static bool tour; /* the tour of a pack arena flies */

bool G_LevelTourFlies(float *seconds) {
    (void)seconds;
    return tour;
}
int Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
void Menu_InitMenuMessageList(void *list) {
    Test_Check(list == (void *)&cameras[0].messageList, "the messages of the passed camera are cleared");
    ++cleared_messages;
}
void Gsky_ResetFadeState(void *camera) {
    Test_Check(camera == (void *)&cameras[0], "the fades of the passed camera are cleared");
    ++cleared_fades;
}
CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size) {
    GameplayCamera *const view = pool;
    Test_Check(owner == (void *)g_gameSession.players && (view == &cameras[0] || view == &cameras[1]),
               "posted to the view of a player, whose lines stack");
    Test_Check(size == 1.0f, "held for a second");
    Test_Check(posted < (int)(sizeof lines / sizeof lines[0]), "the lines fit");
    line_views[posted] = view;
    CCameraText *const line = &lines[posted++];
    line->text = (void *)text;
    line->kind = 2;
    line->next = (void *)view->objects.head;
    view->objects.head = (void *)line;
    return line;
}
void Gsky_ClearScreenMessage(void *message) {
    ((CCameraText *)message)->kind = 0;
}
bool Sys_WallMilliseconds(int64_t *milliseconds) {
    *milliseconds = 0;
    return true;
}
MoTechEngine *Sys_Engine(void) {
    return engine;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    const MoTechCvar *cvar = motech_cvar_find(registry, name);
    Test_Check(cvar != NULL, name);
    *value = cvar->integer;
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}

/** Keeps the last line the console printed. */
static void keep_line(void *user, const char *text) {
    (void)user;
    Test_Check(snprintf(last, sizeof last, "%s", text) < (int)sizeof last, "the line fits");
}

/** Seats four bots and a human. The first camera follows the bot of slot 4 and the second the bot of slot 6. */
static void seat_match(void) {
    memset(players, 0, sizeof players);
    memset(cameras, 0, sizeof cameras);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    for (int i = 0; i < PLAYERS; ++i) {
        const int slot = i == HUMAN ? 0 : FIRST_BOT + i;
        players[i].computerControlled = i != HUMAN;
        players[i].record = (void *)&g_gameSettings.playerSettings[slot];
        players[i].next = i + 1 < PLAYERS ? (void *)&players[i + 1] : NULL;
    }
    cameras[1].index = 1;
    cameras[0].next = (void *)&cameras[1];
    g_gameSession.players->active.head = (void *)&cameras[0];
    players[0].view = (void *)&cameras[0];
    players[2].view = (void *)&cameras[1];
    g_gameSettings.playerSettings[4].watched = 1;
    g_gameSettings.playerSettings[6].watched = 1;
    g_gameSession.menu->m_ActiveList.head = &players[0];
    g_gameSession.mode = MATCH;
}

/**
 * Checks that the first camera and its watched mark are on one slot alone, and that the second never moved.
 * @param slot The slot.
 * @param what What is checked.
 */
static void follows(int slot, const char *what) {
    for (int i = 0; i < BOTS; ++i) {
        const int own = FIRST_BOT + i;
        void *const want = own == slot ? (void *)&cameras[0] : own == 6 ? (void *)&cameras[1] : NULL;
        Test_Check((void *)players[i].view == want, what);
        Test_Check(g_gameSettings.playerSettings[own].watched == (want != NULL), what);
    }
    Test_Check(players[HUMAN].view == NULL && g_gameSettings.playerSettings[0].watched == 0, "the human gets no camera");
}

/**
 * Asks for a pass by steps that is taken, and builds the next frame.
 * @param steps The steps.
 */
static void step(int steps) {
    char error[64] = "";
    Test_Check(G_ShowcaseViewStep(steps, error, sizeof error) && !error[0], "a step in a match is taken");
    G_ShowcaseFrame();
}

/**
 * Asks for the view of a slot, and builds the next frame.
 * @param slot The slot, 0 for the first.
 */
static void show(int slot) {
    char error[64] = "";
    Test_Check(G_ShowcaseViewSlot(slot, error, sizeof error) && !error[0], "a slot in a match is taken");
    G_ShowcaseFrame();
}

/** Outside a match both calls refuse at once and nothing waits for the next match. */
static void check_no_match(void) {
    char error[64] = "";
    Test_Check(!G_ShowcaseViewStep(1, error, sizeof error) && !strcmp(error, "no match is in play"), "no match, no step");
    error[0] = '\0';
    Test_Check(!G_ShowcaseViewSlot(5, error, sizeof error) && !strcmp(error, "no match is in play"), "no match, no slot");
    G_ShowcaseFrame();
    follows(4, "a refused pass does not wait for the match");
}

/** The tour of a pack arena is an intro of its own mode: the scene clock runs in it, so the lighting cycle does. */
static void check_tour(void) {
    char error[64] = "";
    MoTechCvarRegistry *const cvars = motech_engine_cvars(engine);
    const MoTechCvar *const light = motech_cvar_find(cvars, "r_levelDynamicLighting");
    Test_Check(motech_cvar_set(cvars, "g_lightingCycle", "1") == MOTECH_OK, "a cycle of a second");
    g_gameSession.mode = TOUR;
    for (int i = 0; i <= SECOND; ++i)
        G_ShowcaseFrame();
    Test_Check(light != NULL && light->integer == 0, "no clock runs while the level of a tour loads");
    tour = true;
    for (int i = 0; i <= SECOND; ++i)
        G_ShowcaseFrame();
    Test_Check(light != NULL && light->integer == 1, "the tour is an intro, whose light switches");
    Test_Check(!G_ShowcaseViewStep(1, error, sizeof error) && !strcmp(error, "no match is in play"), "and no match yet");
    Test_Check(motech_cvar_set(cvars, "g_lightingCycle", "0") == MOTECH_OK &&
                   motech_cvar_set(cvars, "r_levelDynamicLighting", "0") == MOTECH_OK,
               "no cycle, and the light as it was");
    G_ShowcaseFrame();
    tour = false;
    seat_match();
    G_ShowcaseFrame();
}

/** Steps go both ways around the bots, past the one another camera follows, and wait for the frame. */
static void check_steps(void) {
    char error[64] = "";
    const uint32_t cuts = G_ShowcaseViewCut();
    Test_Check(G_ShowcaseViewStep(1, error, sizeof error), "a step is taken");
    follows(4, "the view stays until the frame is built");
    G_ShowcaseFrame();
    follows(5, "the next bot has the view");
    G_ShowcaseFrame();
    follows(5, "one press passes it once");
    step(1);
    follows(7, "a bot with a camera of its own is passed over");
    step(1);
    follows(4, "the last bot hands on to the first");
    step(-1);
    follows(7, "and back");
    step(-1);
    follows(5, "back past the other camera too");
    Test_Check(G_ShowcaseViewStep(1, error, sizeof error) && G_ShowcaseViewStep(1, error, sizeof error), "two presses in a frame");
    G_ShowcaseFrame();
    follows(4, "count as two");
    Test_Check(G_ShowcaseViewCut() - cuts == 6 && cleared_messages == 6 && cleared_fades == 6, "every pass is one cut");
    last[0] = '\0';
    step(3);
    follows(4, "a full round ends where it began");
    Test_Check(!last[0], "and is no refusal");
}

/** A slot is shown when it holds a bot no camera follows, and is refused on the console otherwise. */
static void check_slots(void) {
    last[0] = '\0';
    show(7);
    follows(7, "the asked slot has the view");
    show(7);
    follows(7, "asked again it stays");
    Test_Check(!last[0], "nothing was refused");
    static const int absent[] = {0, 2, 6};
    for (size_t i = 0; i < sizeof absent / sizeof absent[0]; ++i) {
        last[0] = '\0';
        show(absent[i]);
        follows(7, "the view stays");
        Test_Check(!strcmp(last, "view: that slot holds no bot to follow"), "the console names the reason");
    }
}

/** The cycle passes the same view by the same path once a second and names no refusal. */
static void check_cycle(void) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    g_gameSession.mode = MENU;
    G_ShowcaseFrame();
    seat_match();
    Test_Check(motech_cvar_set(cvars, "g_viewCycle", "1") == MOTECH_OK, "the cycle turns on");
    for (int frame = 0; frame < (int)SECOND; ++frame) {
        G_ShowcaseFrame();
        follows(4, "the view stays for a second");
    }
    G_ShowcaseFrame();
    follows(5, "then goes to the next bot");
    last[0] = '\0';
    players[1].view = NULL;
    players[2].view = NULL;
    for (int frame = 0; frame < 2 * (int)SECOND; ++frame)
        G_ShowcaseFrame();
    Test_Check(!last[0], "a match with no watched bot is left alone");
    Test_Check(motech_cvar_set(cvars, "g_viewCycle", "0") == MOTECH_OK, "the cycle turns off");
}

/** A command with no watched bot, with one lone bot, and one the match ended before, each say why. */
static void check_refusals(void) {
    char error[64] = "";
    last[0] = '\0';
    step(1);
    Test_Check(!strcmp(last, "view: no camera follows a bot"), "no watched bot is named");
    seat_match();
    players[0].next = NULL;
    step(1);
    Test_Check((void *)players[0].view == (void *)&cameras[0] && !strcmp(last, "view: no other bot to follow"),
               "a lone bot keeps the view");
    seat_match();
    Test_Check(G_ShowcaseViewStep(1, error, sizeof error), "a last press is taken");
    g_gameSession.mode = MENU;
    G_ShowcaseFrame();
    Test_Check(!strcmp(last, "view: no match is in play"), "the match ended first");
    g_gameSession.mode = MATCH;
    G_ShowcaseFrame();
    G_ShowcaseFrame();
    follows(4, "and the press does not reach the next match");
}

/** Checks that all dynamic light shows one state. */
static void all_lights(int want, const char *what) {
    static const char *const names[] = {"r_levelDynamicLighting", "r_weaponDynamicLighting", "r_propDynamicLighting"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        Test_Check(motech_cvar_find(motech_engine_cvars(engine), names[i])->integer == want, what);
}

/**
 * Checks that the newest switch names the light once on every view, and that only those lines are live.
 * @param switches The switches so far.
 * @param word The name of the light.
 * @param what What is checked.
 */
static void names_light(int switches, const char *word, const char *what) {
    const int newest = (switches - 1) * VIEWS;
    Test_Check(posted == switches * VIEWS, what);
    for (int i = 0; i < newest; ++i)
        Test_Check(lines[i].kind == 0, "the line before is retired");
    for (int view = 0; view < VIEWS; ++view) {
        const CCameraText *line = &lines[newest + view];
        Test_Check(line_views[newest + view] == &cameras[view], "every view has its line");
        Test_Check(!strcmp((const char *)line->text, word) && line->kind != 0, what);
    }
}

/** The cycle switches every kind of dynamic light together, the original first, and each switch names it on every view. */
static void check_light(void) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    g_gameSession.mode = MENU;
    G_ShowcaseFrame();
    Test_Check(motech_cvar_set(cvars, "r_weaponDynamicLighting", "1") == MOTECH_OK &&
                   motech_cvar_set(cvars, "g_lightingCycle", "1") == MOTECH_OK,
               "a cycle of one second");
    g_gameSession.mode = MATCH;
    G_ShowcaseFrame();
    all_lights(0, "the match starts in the original light alone");
    Test_Check(posted == 0, "with no switch to name");
    for (int i = 1; i < SECOND; ++i)
        G_ShowcaseFrame();
    all_lights(0, "for one second");
    Test_Check(posted == 0, "and no line");
    G_ShowcaseFrame();
    all_lights(1, "then all of ours");
    names_light(1, "DYNAMIC LIGHTING", "the switch is named");
    for (int i = 1; i < SECOND; ++i)
        G_ShowcaseFrame();
    names_light(1, "DYNAMIC LIGHTING", "once");
    G_ShowcaseFrame();
    all_lights(0, "and back");
    names_light(2, "ORIGINAL LIGHTING", "named as well");
    Test_Check(motech_cvar_set(cvars, "g_lightingCycle", "0") == MOTECH_OK && motech_cvar_set(cvars, "r_levelDynamicLighting", "1") == MOTECH_OK,
               "a switch by hand");
    G_ShowcaseFrame();
    names_light(3, "DYNAMIC LIGHTING", "is named too");
    static u8 pickup[] = "ASSAULT RIFLE";
    const CCameraText *const found = Gsky_PostScaledScreenMessage(g_gameSession.players, &cameras[0], pickup, 1.0f);
    const int before = posted;
    Test_Check(motech_cvar_set(cvars, "r_levelDynamicLighting", "0") == MOTECH_OK, "another switch by hand");
    G_ShowcaseFrame();
    Test_Check(posted == before + VIEWS && found->kind != 0, "a pickup line stays");
    Test_Check(line_views[before] == &cameras[0], "and the light joins the stack of its view");
    for (int i = 0; i < before - 1; ++i)
        Test_Check(lines[i].kind == 0, "in place of the light before");
    g_gameSession.mode = MENU;
    Test_Check(motech_cvar_set(cvars, "r_levelDynamicLighting", "1") == MOTECH_OK, "a switch in a menu");
    G_ShowcaseFrame();
    Test_Check(posted == before + VIEWS, "no line outside a match");
}

int main(void) {
    engine = motech_engine_create(NULL);
    Test_Check(engine != NULL, "engine");
    motech_console_set_output(motech_engine_console(engine), keep_line, NULL);
    static const char *const names[] = {"g_introLoop", "g_lightingCycle", "g_viewCycle", "r_levelDynamicLighting", "r_weaponDynamicLighting", "r_propDynamicLighting"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        Test_Check(motech_cvar_register(motech_engine_cvars(engine), names[i], "0", 0) != NULL, names[i]);
    seat_match();
    check_no_match();
    check_tour();
    check_steps();
    check_slots();
    check_cycle();
    check_refusals();
    check_light();
    motech_engine_destroy(engine);
    return 0;
}
