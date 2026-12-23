/**
 * @module MonkeyWars GameMod plugin: the MoTechGameModApi table and its five callbacks.
 *
 * G_Tick runs one retrace of the cartridge synchronously on the simulation thread and, every second retrace, builds a
 * cartridge frame and records it through R_FrameBegin and the R_Hud passes. G_Render finishes the frame that tick recorded with R_FrameEnd and publishes it. Asset reads run as Sys_Jobs jobs and complete on the
 * simulation thread inside G_Tick.
 */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "game/g_public.h"
#include "input/in_plugin.h"
#include "motech/input.h"
#include "motech/plugin.h"
#include "motech/status.h"
#include "renderer/r_plugin.h"

#include "COMMON/FRAMETIMING_RATE.H"
#include "COMMON/GAME_SESSION.H"
#include "ITEMMENU/ITEMMENU.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/LOAD_SOURCE.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ui/ui_screen.h"

typedef struct GameModule {
    const MoTechHost *host;
    uint32_t retracesPerTick;
    uint64_t renderedFrames;
    bool builtFrame; /* the last tick built a cartridge frame */
} GameModule;

static GameModule s_module;

static const MoTechGameModApi s_api = {
    .self = &s_module,
    .init = G_Init,
    .shutdown = G_Shutdown,
    .tick = G_Tick,
    .render = G_Render,
    .on_input = G_OnInput,
};

void G_Fatal(const char *format, ...) {
    char message[256];
    va_list args;
    va_start(args, format);
    (void)vsnprintf(message, sizeof message, format, args);
    va_end(args);
    if (s_module.host != NULL && s_module.host->log != NULL) {
        s_module.host->log(s_module.host, 0, message);
    } else {
        (void)fprintf(stderr, "%s\n", message);
    }
    abort();
}

/**
 * Reads the engine clock for the frame timing.
 * @param user The MoTechHost the engine lent to the game.
 * @return Seconds from the engine monotonic clock.
 */
static double hostClock(void *user) {
    const MoTechHost *host = user;
    return host->clock(host);
}

MoTechPluginInfo G_Plugin(void) {
    return (MoTechPluginInfo){
        .kind = MOTECH_PLUGIN_GAMEMOD,
        .abi_version = MOTECH_ABI_VERSION,
        .name = "monkeywars",
        .api = &s_api,
    };
}

int G_Init(void *self, const MoTechHost *host) {
    GameModule *module = self;
    if (module != &s_module || host == NULL || host->log == NULL || host->clock == NULL) {
        return MOTECH_ERR_CONTRACT;
    }
    module->host = host;
    const int loadStatus = Cache_LoadStart();
    if (loadStatus != MOTECH_OK) {
        host->log(host, 0, "the shared worker pool is absent, the game cannot start its load queue");
        return loadStatus;
    }
    Game_ClockBind(hostClock, (void *)host);
    ItemMenu_RestoreBootMemory();
    Game_Boot(&g_gameSession);
    return MOTECH_OK;
}

void G_Tick(void *self, double fixed_dt) {
    GameModule *module = self;
    module->retracesPerTick = Game_TickRetraces(fixed_dt);
    Cache_PumpLoads();
    module->builtFrame = Game_Tick(&g_gameSession, module->retracesPerTick);
    /* the cartridge steps its frontend once a built frame, never once a retrace */
    if (module->builtFrame) {
        G_MenuFrameTick();
    }
    /* A scenario runner's or a console command's match starts where the idle demo starts, without the idle wait: from
     * the main menu or the press prompt, once no mode transition runs. */
    const int owner = UI_ScreenTop(UI_LAYER_MENU);
    if ((owner == 3 || owner == 24) && g_gameSettings.counters.transitionActive == 0) {
        (void)Frontend_RunRunnerRequest(owner);
    }
}

bool G_TickBuiltFrame(void) {
    return s_module.builtFrame;
}

double G_FramePhase(double alpha) {
    return Game_FramePhase(Game_RetracesSinceFrame(), s_module.retracesPerTick, Game_FrameHoldTicks(), alpha);
}

void G_Render(void *self, double alpha) {
    GameModule *module = self;
    if (!Hud_FrameIsOpen()) {
        return;
    }
    Hud_FramePublish(++module->renderedFrames, alpha);
}

void G_OnInput(void *self, const MoTechInputEvent *event) {
    (void)self;
    MoTechInputMap *map = IN_Map();
    if (event == NULL || map == NULL) {
        G_Fatal("an input event reached the game with %s", event == NULL ? "no event" : "no input map");
    }
    motech_input_handle_event(map, event);
}

void G_Shutdown(void *self) {
    GameModule *module = self;
    Cache_LoadStop();
    module->host = NULL;
}
