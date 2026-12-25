/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game side of the showcase controls (PORT/SHOWCASE.H). The timing lives in qcommon/com_showcase.h.
 */
#include <stdio.h>
#include <time.h>

#include "qcommon/com_showcase.h"

#include "TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/SHOWCASE.H"

extern s32 Cinema_IsSequenceActive(void);
extern s32 Cinema_IsSequenceInWindow(void);
extern void Menu_InitMenuMessageList(void *list);
extern void Gsky_ResetFadeState(void *camera);

enum { MATCH_MODE = 13, FRAMES_PER_SECOND = GAME_TICK_HZ / GAME_TICKS_PER_FRAME };

static Com_Showcase s_clock;
static uint32_t s_viewCut;
static int s_introDirection = 1;

/**
 * Reads what the frame just built shows.
 * @return The scene.
 */
static Com_ShowcaseScene scene_now(void) {
    if (g_gameSession.mode != MATCH_MODE)
        return COM_SHOWCASE_NONE;
    /* The level flies its camera in match mode, before the players take over. */
    if (Cinema_IsSequenceInWindow() != 0)
        return COM_SHOWCASE_INTRO;
    if (Cinema_IsSequenceActive() == 0 && g_world.frozen == 0)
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
 * Passes the one view of a bot match to the bot in the next slot. The camera moves as it is, without the messages and
 * fades of the bot it leaves. A match with no watched bot has no view to pass.
 */
static void pass_view(void) {
    SharedPlayer *holder = nullptr;
    uint32_t seats = 0;
    for (SharedPlayer *player = (SharedPlayer *)g_gameSession.menu->m_ActiveList.head; player;
         player = (SharedPlayer *)player->next) {
        if (!player->computerControlled)
            continue;
        seats |= 1U << (unsigned)slot_of(player);
        if (player->view && !holder)
            holder = player;
    }
    if (!holder)
        return;
    const int slot = Com_ShowcaseNextSeat(seats, slot_of(holder));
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
        (void)printf("showcase: view slot %d at frame %u\n", slot, (unsigned)s_clock.frame);
        return;
    }
}

/**
 * Sets the level lighting cvar when it differs, the same way the console does.
 * @param lighting 0 baked or 1 dynamic.
 */
static void show_lighting(int lighting) {
    if (G_OptionInt("r_levelDynamicLighting") == lighting)
        return;
    if (motech_cvar_set(motech_engine_cvars(Sys_Engine()), "r_levelDynamicLighting", lighting ? "1" : "0") !=
        MOTECH_OK) {
        G_Fatal("the showcase could not set the level lighting to %d", lighting);
    }
    (void)printf("showcase: lighting %d at frame %u\n", lighting, (unsigned)s_clock.frame);
}

void G_ShowcaseFrame(void) {
    const Com_ShowcaseStep step = Com_ShowcaseAdvance(&s_clock, scene_now(), G_OptionInt("g_lightingCycle"),
                                                      G_OptionInt("g_viewCycle"), FRAMES_PER_SECOND);
    if (step.started) {
        s_introDirection = 1;
        /* The wall clock places the scene in a screen recording. It never steers the game. */
        struct timespec now;
        if (timespec_get(&now, TIME_UTC) != TIME_UTC)
            G_Fatal("the showcase could not read the time");
        (void)printf("showcase: %s started at %lld.%03ld\n",
                     s_clock.scene == COM_SHOWCASE_INTRO ? "intro" : "play", (long long)now.tv_sec,
                     now.tv_nsec / 1000000L);
    }
    if (step.lighting >= 0)
        show_lighting(step.lighting);
    if (step.pass_view)
        pass_view();
    if (step.started || step.pass_view || step.lighting >= 0)
        (void)fflush(stdout);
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
