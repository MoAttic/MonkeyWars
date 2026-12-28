/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game side of the showcase controls (PORT/SHOWCASE.H). The timing lives in qcommon/com_showcase.h.
 */
#include <stdint.h>
#include <stdio.h>

#include "motech/console.h"
#include "qcommon/com_showcase.h"
#include "sys/sys_cvars.h"
#include "sys/sys_public.h"

#include "TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/LEVEL_TOUR.H"
#include "PORT/SHOWCASE.H"

extern s32 Cinema_IsSequenceActive(void);
extern s32 Cinema_IsSequenceInWindow(void);
extern void Menu_InitMenuMessageList(void *list);
extern void Gsky_ResetFadeState(void *camera);
extern CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size);
extern void Gsky_ClearScreenMessage(void *message);

/* The showcase steps once an authored frame, so its times hold at any tick rate. */
enum { MATCH_MODE = 13, FRAMES_PER_SECOND = GAME_AUTHORED_HZ };

static Com_Showcase s_clock;
static Com_ViewAsk s_ask;
static uint32_t s_viewCut;
static int s_introDirection = 1;
static int s_light = -1; /* the light of the frame before, -1 before the first */
/* The status lines of the two lights. A posted message keeps a pointer to its text. */
static u8 s_originalLine[] = "ORIGINAL LIGHTING";
static u8 s_dynamicLine[] = "DYNAMIC LIGHTING";

/**
 * Reads what the frame just built shows.
 * @return The scene.
 */
static Com_ShowcaseScene scene_now(void) {
    if (G_LevelTourFlies(nullptr))
        return COM_SHOWCASE_INTRO;
    if (g_gameSession.mode != MATCH_MODE)
        return COM_SHOWCASE_NONE;
    /* A cartridge level flies its camera in match mode, before the players take over. The camera a pause menu flies is no intro. */
    const bool paused = g_gameSession.simFrozen != 0 || g_gameSession.matchPaused != 0;
    if (!paused && Cinema_IsSequenceInWindow() != 0)
        return COM_SHOWCASE_INTRO;
    const bool played = paused || Cinema_IsSequenceActive() == 0;
    if (played && g_world.frozen == 0)
        return COM_SHOWCASE_PLAY;
    return COM_SHOWCASE_NONE;
}

/**
 * Gives the player settings slot of a player.
 * @param player The player.
 * @return The slot.
 */
static int slot_of(const SharedPlayer *player) {
    return (int)((const Shared_PlayerSettingsRecord *)player->record - g_gameSettings.playerSettings);
}

/**
 * Finds the bot the first camera on a bot follows. The camera decides and not the order of the bots, so every pass moves
 * the same camera.
 * @return The bot, or nullptr when no camera follows one.
 */
static SharedPlayer *view_holder(void) {
    SharedPlayer *holder = nullptr;
    for (SharedPlayer *player = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; player;
         player = (SharedPlayer *)player->next) {
        const bool followed = player->computerControlled && player->view;
        if (!followed)
            continue;
        if (!holder || ((GameplayCamera *)player->view)->index < ((GameplayCamera *)holder->view)->index)
            holder = player;
    }
    return holder;
}

/**
 * Passes the first view of a bot match to another bot. The camera moves as it is, without the messages and fades of the bot
 * it leaves. A bot another camera follows keeps that camera and is no choice.
 * @param ask Which bot takes the view.
 * @return nullptr when the asked bot has the view, else the reason it does not.
 */
static const char *pass_view(const Com_ViewAsk *ask) {
    SharedPlayer *const holder = view_holder();
    if (!holder)
        return "no camera follows a bot";
    uint32_t seats = 0;
    for (SharedPlayer *player = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; player;
         player = (SharedPlayer *)player->next) {
        const bool free_to_show = player == holder || !player->view;
        if (player->computerControlled && free_to_show)
            seats |= 1U << (unsigned)slot_of(player);
    }
    const int slot = Com_ViewAskPick(seats, slot_of(holder), ask);
    if (slot < 0)
        return "that slot holds no bot to follow";
    if (slot == slot_of(holder)) /* asked for by its slot, or by a full round of several bots */
        return ask->seated || (seats & (seats - 1U)) != 0 ? nullptr : "no other bot to follow";
    for (SharedPlayer *player = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; player;
         player = (SharedPlayer *)player->next) {
        if (player == holder || !player->computerControlled || slot_of(player) != slot)
            continue;
        GameplayCamera *camera = (GameplayCamera *)holder->view;
        holder->view = 0;
        ((Shared_PlayerSettingsRecord *)holder->record)->watched = 0;
        ((Shared_PlayerSettingsRecord *)player->record)->watched = 1;
        player->view = camera;
        Menu_InitMenuMessageList((void *)&camera->messageList);
        Gsky_ResetFadeState(camera);
        camera->monochrome = 0;
        camera->effectArg = 0;
        ++s_viewCut;
        (void)printf("showcase: view slot %d at frame %u\n", slot + 1, (unsigned)s_clock.frame);
        return nullptr;
    }
    return "that slot holds no bot to follow";
}

/**
 * Passes the view as the console commands and the cycle ask. A command that cannot have its view is told why on the
 * console. The cycle asks no question, so it waits for a match that has a view to pass.
 * @param cycle True when the cycle is due.
 */
static void take_view_asks(bool cycle) {
    const bool commanded = Com_ViewAsked(&s_ask);
    if (cycle)
        Com_ViewAskStep(&s_ask, 1);
    const Com_ViewAsk ask = s_ask;
    s_ask = (Com_ViewAsk){0};
    if (!Com_ViewAsked(&ask))
        return;
    const char *reason = s_clock.scene == COM_SHOWCASE_PLAY ? pass_view(&ask) : "no match is in play";
    if (!reason || !commanded)
        return;
    char line[96];
    if (snprintf(line, sizeof line, "view: %s", reason) >= (int)sizeof line)
        G_Fatal("the view refusal does not fit its line: %s", reason);
    motech_console_print(motech_engine_console(Sys_Engine()), line);
}

/**
 * Tells whether a view command can be taken now.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return True while a match is in play.
 */
static bool view_open(char *error, size_t capacity) {
    if (s_clock.scene == COM_SHOWCASE_PLAY)
        return true;
    if (snprintf(error, capacity, "no match is in play") < 0)
        G_Fatal("the view refusal could not be written");
    return false;
}

int G_ShowcaseViewStep(int steps, char *error, size_t capacity) {
    if (!view_open(error, capacity))
        return 0;
    Com_ViewAskStep(&s_ask, steps);
    return 1;
}

int G_ShowcaseViewSlot(int slot, char *error, size_t capacity) {
    if (!view_open(error, capacity))
        return 0;
    Com_ViewAskSeat(&s_ask, slot);
    return 1;
}

/**
 * Switches all dynamic light when it differs, the same way the console does.
 * @param lighting 0 baked or 1 dynamic.
 */
static void show_lighting(int lighting) {
    bool same = true;
    for (int i = 0; i < SYS_LIGHTING_CVAR_COUNT; ++i)
        same = same && G_OptionInt(SYS_LIGHTING_CVARS[i]) == lighting;
    if (same)
        return;
    if (Sys_LightingSet(motech_engine_cvars(Sys_Engine()), lighting != 0) != MOTECH_OK)
        G_Fatal("the showcase could not set the dynamic light to %d", lighting);
    (void)printf("showcase: lighting %d at frame %u\n", lighting, (unsigned)s_clock.frame);
}

/**
 * Shows the name of the light on every player's view in place of the one before. A view stacks its lines, so the name takes a
 * row of its own beside the pickup lines there. The full screen view would draw it over them.
 * @param line The name of the light.
 */
static void show_light_line(u8 *line) {
    for (GameplayCamera *view = (GameplayCamera *)g_gameSession.players->active.head; view; view = (GameplayCamera *)view->next) {
        for (CCameraText *message = (CCameraText *)view->objects.head; message; message = (CCameraText *)message->next) {
            if ((u8 *)message->text == s_originalLine || (u8 *)message->text == s_dynamicLine)
                Gsky_ClearScreenMessage(message);
        }
        (void)Gsky_PostScaledScreenMessage(g_gameSession.players, view, line, 1.0f);
    }
}

/** Notes a switch of the light during a match, whoever made it, and names it on the views. */
static void note_light(void) {
    const int light = G_OptionInt("r_levelDynamicLighting");
    const bool switched = s_light >= 0 && light != s_light && s_clock.scene == COM_SHOWCASE_PLAY;
    s_light = light;
    if (!switched)
        return;
    show_light_line(light ? s_dynamicLine : s_originalLine);
}

void G_ShowcaseFrame(void) {
    const Com_ShowcaseStep step = Com_ShowcaseAdvance(&s_clock, scene_now(), G_OptionInt("g_lightingCycle"),
                                                      G_OptionInt("g_viewCycle"), FRAMES_PER_SECOND);
    if (step.started) {
        s_introDirection = 1;
        /* The wall clock places the scene in a screen recording. It never steers the game. */
        int64_t now = 0;
        if (!Sys_WallMilliseconds(&now))
            G_Fatal("the showcase could not read the time");
        (void)printf("showcase: %s started at %lld.%03d\n",
                     s_clock.scene == COM_SHOWCASE_INTRO ? "intro" : "play", (long long)(now / 1000), (int)(now % 1000));
    }
    if (step.lighting >= 0)
        show_lighting(step.lighting);
    note_light();
    const uint32_t cut = s_viewCut;
    take_view_asks(step.pass_view);
    if (step.started || s_viewCut != cut || step.lighting >= 0) {
        if (fflush(stdout) != 0)
            G_Fatal("the showcase could not write its log");
    }
}

int G_ShowcaseIntroAsked(void) {
    return G_OptionToggle("g_introLoop");
}

int G_ShowcaseIntroLoop(void) {
    return g_gameSession.mode == MATCH_MODE && G_ShowcaseIntroAsked();
}

float G_ShowcaseIntroTime(float time, float step, float start, float end) {
    /* The window's last step fires the sequence's end cues, so the loop turns one step short of it. */
    return Com_ShowcaseBounce(time, step, start, end - step, &s_introDirection);
}

int G_ShowcaseTitleAlpha(void) {
    return G_ShowcaseIntroLoop() ? Com_ShowcaseTitleAlpha(&s_clock, FRAMES_PER_SECOND) : 255;
}

uint32_t G_ShowcaseViewCut(void) {
    return s_viewCut;
}
