/**
 * @module MonkeyWars GameMod plugin: the MoTechGameModApi table and its six callbacks.
 *
 * G_Tick runs one retrace of the cartridge synchronously on the simulation thread and, every second retrace, builds a
 * cartridge frame and records it through R_FrameBegin and the R_Hud passes. G_Render presents on every render call: it
 * reads the picture window of the call, latches the turn of the view since the last tick onto the open frame and
 * publishes it, so a render with no new built frame still shows a fresh picture. Asset reads run as Sys_Jobs jobs and
 * complete on the simulation thread inside G_Tick.
 */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "game/g_public.h"
#include "input/in_look.h"
#include "input/in_plugin.h"
#include "motech/engine.h"
#include "motech/input.h"
#include "motech/interp.h"
#include "motech/plugin.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "renderer/r_plugin.h"
#include "sys/sys_noise_seed.h"

#include "COMMON/FRAMETIMING_RATE.H"
#include "COMMON/GAME_SESSION.H"
#include "ITEMMENU/ITEMMENU.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/CAPTURE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/LOAD_SOURCE.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ui/ui_screen.h"

typedef struct GameModule {
    const MoTechHost *host;
    double retraceSpan;  /* retraces one engine tick lasts, a fraction on a tick faster than the retrace clock */
    double retraceCarry; /* the part of a retrace the ticks so far left over */
    uint64_t renderedFrames;
    bool builtFrame; /* the last tick built a cartridge frame */
    double fixedDt;  /* seconds of one engine tick, from the last tick */
    double lastPictureSeconds; /* engine clock at the last render call, or the first when none ran */
    bool havePicture;          /* a render call has read the clock */
} GameModule;

static GameModule s_module;

static const MoTechGameModApi s_api = {
    .table = MOTECH_TABLE_HEADER(MoTechGameModApi),
    .self = &s_module,
    .init = G_Init,
    .shutdown = G_Shutdown,
    .tick = G_Tick,
    .render = G_Render,
    .on_input = G_OnInput,
    .reseed = G_Reseed,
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
        .table = MOTECH_TABLE_HEADER(MoTechPluginInfo),
        .kind = MOTECH_PLUGIN_GAMEMOD,
        .api_size = sizeof s_api,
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
    /* The boot draws random numbers, and the engine reseeds only after this returns. The layers start
     * from the seed of the run here, and that reseed restarts them from the same seed. */
    Com_RngReseed(motech_engine_rng_seed(host->engine));
    ItemMenu_RestoreBootMemory();
    Game_Boot(&g_gameSession);
    return MOTECH_OK;
}

void G_Tick(void *self, double fixed_dt) {
    GameModule *module = self;
    Com_RngSharedAdvance();
    module->fixedDt = fixed_dt;
    module->retraceSpan = Game_TickRetraceSpan(fixed_dt);
    const uint32_t retraces = Game_TickRetraces(fixed_dt, &module->retraceCarry);
    /* A tick capture waits for the reads: how many ticks a load lasts would else move every seeded draw after it. */
    if (Capture_FixedStep()) {
        Cache_WaitForResourceLoads();
    } else {
        Cache_PumpLoads();
    }
    module->builtFrame = Game_Tick(&g_gameSession, retraces);
    /* the cartridge steps its frontend once a built frame, never once a retrace. The alpha compare
     * noise moves with these frames too, at most 30 a second at any render rate. */
    if (module->builtFrame) {
        Sys_NoiseSeedSet(motech_rng_next_u32(Com_RngLocal(COM_RNG_NOISE)));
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
    return Game_FramePhase((double)Game_RetracesSinceFrame() + s_module.retraceCarry, s_module.retraceSpan,
                           Game_FrameHoldTicks(), alpha);
}

void G_Render(void *self, double alpha) {
    GameModule *module = self;
    if (!(module->fixedDt > 0.0)) {
        return; /* no tick has run, so no frame was built and none is open */
    }
    /* The window of this picture: the seconds since the last one, and the alpha the tick accumulator leaves. A clock that
     * went back, a tick of no length or an alpha outside 0 to 1 is a defect of the loop, never a value to repair. */
    const double now = module->host->clock(module->host);
    if (!module->havePicture) {
        module->havePicture = true;
        module->lastPictureSeconds = now;
    }
    MoTechInterpPictureWindow window;
    if (motech_interp_picture_window(module->lastPictureSeconds, now, alpha * module->fixedDt, module->fixedDt,
                                     &window) != MOTECH_OK) {
        G_Fatal("render picture window refused: clock %.6f then %.6f, tick %.6f, alpha %.6f", module->lastPictureSeconds, now,
                module->fixedDt, alpha);
    }
    module->lastPictureSeconds = now;
    /* Before the first built frame, and after the target size changed, no frame is open and there is nothing to present:
     * the next built frame draws the new target. Any other render presents. */
    if (!Hud_FrameIsOpen()) {
        return;
    }
    /* Late latch: the turn of the view since the last tick is put on the frame at present, on top of the world as built. */
    NativeMouseLook turn;
    if (IN_LookLatePrimary(&turn, window.alpha) != 0) {
        const int latched = R_FrameLatch(turn.x, turn.y);
        if (latched != MOTECH_OK) {
            G_Fatal("the late latch turn %.6f, %.6f was refused with status %d", turn.x, turn.y, latched);
        }
    }
    Hud_FramePublish(++module->renderedFrames, window.alpha);
}

void G_OnInput(void *self, const MoTechInputEvent *event) {
    (void)self;
    MoTechInputMap *map = IN_Map();
    if (event == NULL || map == NULL) {
        G_Fatal("an input event reached the game with %s", event == NULL ? "no event" : "no input map");
    }
    motech_input_handle_event(map, event);
}

void G_Reseed(void *self, uint64_t seed) {
    (void)self;
    Com_RngReseed(seed);
}

void G_Shutdown(void *self) {
    GameModule *module = self;
    Cache_LoadStop();
    module->host = NULL;
}
