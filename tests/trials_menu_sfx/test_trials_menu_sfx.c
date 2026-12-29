/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match left behind the mission tree keeps running. Its gunfire and explosions must not be heard there, while menu cues
 * are. The real screen registry, pause and mixer run. Only the data of the tree is faked. */
#include <stdio.h>
#include <string.h>

#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PAUSE_STATE.H"
#include "audio/s_mixer.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "test_mixer.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);

enum { RATE = 48000, BLOCK = 480, SHOT_FRAMES = 2400 };

/* ---- the stand ins for the data of the tree */

Preset *Achieve_CopyPreset(s32 trial, s32 row, s32 column)
{
    static Preset preset;
    (void)trial, (void)row, (void)column;
    preset = (Preset){0};
    return &preset;
}

void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity)
{
    (void)world;
    Test_Check(snprintf(name, (size_t)capacity, "level %d", (int)level) < capacity, "the name of the level fits");
}

int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons)
{
    (void)player;
    Test_Check(max_weapons >= 1, "the rack has a slot");
    weapons_out[0] = 205;
    return 1;
}

/* ---- the gameplay hold of the plugin, on the mixer of the test */

static S_Mixer *s_mixer;

/* The name the linker's --wrap option gives the stand in. */
int hold_on_mixer(bool held) __asm__("__wrap_S_GameplayHold");

int hold_on_mixer(bool held) { return S_MixerGameplayHold(s_mixer, held); }

/* ---- what is heard */

static int16_t s_samples[SHOT_FRAMES];
static const MoTechPcm s_pcm = {s_samples, SHOT_FRAMES, 1, RATE};

static size_t heard(size_t frames)
{
    int16_t out[BLOCK * 2];
    size_t count = 0;
    for (size_t done = 0; done < frames; done += BLOCK) {
        Test_Check(S_MixerMix(s_mixer, out, BLOCK) == BLOCK, "the mixer mixes");
        for (size_t i = 0; i < BLOCK; i++) count += out[i * 2] != 0 || out[i * 2 + 1] != 0;
    }
    return count;
}

static int start(uint32_t audio_class, bool loop)
{
    const MoTechPlayDesc desc = {.pcm = &s_pcm, .audio_class = audio_class, .gain = 1.0f, .loop = loop};
    const int voice = S_MixerPlay(s_mixer, &desc);
    Test_Check(voice > 0, "the sound starts");
    return voice;
}

/* What the game tick does after it ran the game. */
static void tick(void) { G_PauseWorldHidden(UI_ScreenHidesWorld()); }

static void silent_on_the_catalog(int players)
{
    g_gameSettings.controllerMode = players == 2 ? 2 : 1;
    g_gameSettings.playerSettings[1].enabled = players == 2;
    (void)start(MOTECH_AUDIO_SFX, true); /* a loop the match before left burning */
    tick();
    Test_Check(heard(BLOCK) > 0, "combat is heard with no page open");

    Test_Check(UI_ScreenOpen(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the mission tree opens");
    tick();
    (void)heard(BLOCK);                     /* the glide into the hold */
    (void)start(MOTECH_AUDIO_SFX, false);   /* an explosion */
    (void)start(MOTECH_AUDIO_SFX, true);    /* the loop of a gun */
    (void)start(MOTECH_AUDIO_VOICE, false); /* the cry of a fighter */
    Test_Check(heard((size_t)SHOT_FRAMES * 2) == 0, "no combat or explosion sound on the Trials catalog");

    (void)start(MOTECH_AUDIO_UI, false);
    Test_Check(heard(SHOT_FRAMES) > 0, "a menu cue is heard there");

    G_FrontendRequestClose();
    tick();
    Test_Check(heard(SHOT_FRAMES) > 0, "gameplay sounds come back with the world");
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the pages read");
    Sys_EngineBind(engine);
    Player_InitializeProfiles();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.playerSettings[0].enabled = 1;
    UI_ScreensRegisterAll();

    for (size_t i = 0; i < SHOT_FRAMES; i++) s_samples[i] = 8000;
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    const MoTechCvar *full = registry ? motech_cvar_register(registry, "s_volume", "1", 0) : nullptr;
    Test_Check(full != nullptr, "a full volume");
    for (int players = 1; players <= 2; players++) {
        s_mixer = test_mixer(RATE, full, full);
        Test_Check(s_mixer != nullptr, "a mixer");
        G_PauseStateReset();
        silent_on_the_catalog(players);
        S_MixerDestroy(s_mixer);
    }
    motech_cvar_registry_destroy(registry);
    return 0;
}
