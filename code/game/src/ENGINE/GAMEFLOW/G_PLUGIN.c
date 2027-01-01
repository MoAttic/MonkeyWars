/**
 * @module The game module of Turok: Rage Wars: the MoTechGameModApi table and its eight callbacks.
 *
 * G_Init sets the tick rate of the engine from sim_hz. G_Tick runs one simulation step as long as the engine tick,
 * synchronously on the simulation thread, builds a game frame and records it through R_FrameBegin and the R_Hud passes.
 * G_Render presents on every render call: it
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
#include "input/in_players.h"
#include "motech/engine.h"
#include "motech/input.h"
#include "motech/interp.h"
#include "motech/plugin.h"
#include "motech/status.h"
#include "qcommon/com_game.h"
#include "qcommon/com_rng.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_noise_seed.h"
#include "sys/sys_public.h"

#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "ITEMMENU/ITEMMENU.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/CAPTURE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/LOAD_SOURCE.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/NET_GAME.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/WORLD_SNAPSHOT.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "ui/ui_screen.h"

typedef struct GameModule {
    const MoTechHost *host;
    uint64_t renderedFrames;
    double fixedDt;  /* seconds of one engine tick, from the last tick */
    double lastPictureSeconds; /* engine clock at the last render call, or the first when none ran */
    bool havePicture;          /* a render call has read the clock */
    bool saidUnlatched;        /* the log names the first turn the renderer refused */
} GameModule;

static GameModule s_module;

/** The engine's table header, built with an unsigned shift count. */
#define G_TABLE_HEADER(type) {(uint32_t)sizeof(type), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR}

static const MoTechGameModApi s_api = {
    .table = G_TABLE_HEADER(MoTechGameModApi),
    .self = &s_module,
    .init = G_Init,
    .shutdown = G_Shutdown,
    .tick = G_Tick,
    .render = G_Render,
    .on_input = G_OnInput,
    .reseed = G_Reseed,
    .state = G_State,
    .on_event = G_OnEvent,
};

void G_Fatal(const char *format, ...) {
    char message[256];
    va_list args;
    va_start(args, format);
    const bool formatted = vsnprintf(message, sizeof message, format, args) >= 0;
    va_end(args);
    const char *shown = formatted ? message : format;
    if (s_module.host != NULL && s_module.host->log != NULL) {
        s_module.host->log(s_module.host, MOTECH_LOG_ERROR, shown);
    } else {
        (void)fprintf(stderr, "%s\n", shown);
    }
    abort();
}

/**
 * Reads the platform clock for the frame build timing and the frame rate readout. Both run inside a tick, where the
 * engine clock is refused, and neither feeds the simulation.
 * @param user Unused.
 * @return Seconds from the platform monotonic clock.
 */
static double frameClock(void *user) {
    (void)user;
    return (double)(Sys_Nanoseconds()) / 1e9;
}

/**
 * Sets the tick rate of the engine from sim_hz, so the step of the simulation is as long as the player's setting asks.
 * @param engine The engine that runs the game.
 * @return MOTECH_OK, or the refusal of a missing cvar or of the rate.
 */
static int startTickRate(MoTechEngine *engine) {
    int hz = 0;
    const int status = Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_SIM_HZ, &hz);
    if (status != MOTECH_OK) {
        return status;
    }
    return motech_engine_set_tick_rate(engine, (MoTechTickRate){.ticks = (uint64_t)hz, .period_ns = MOTECH_NS_PER_SECOND});
}

MoTechPluginInfo G_Plugin(void) {
    return (MoTechPluginInfo){
        .table = G_TABLE_HEADER(MoTechPluginInfo),
        .kind = MOTECH_PLUGIN_GAMEMOD,
        .api_size = sizeof s_api,
        .name = COM_GAME_RAGEWARS,
        .api = &s_api,
    };
}

/** Tells whether the engine gave the host functions the game calls. */
static bool host_usable(const MoTechHost *host) {
    return host != NULL && host->log != NULL && host->clock != NULL;
}

int G_Init(void *self, const MoTechHost *host) {
    GameModule *module = self;
    if (module != &s_module || !host_usable(host)) {
        return MOTECH_ERR_CONTRACT;
    }
    module->host = host;
    const int rateStatus = startTickRate(host->engine);
    if (rateStatus != MOTECH_OK) {
        host->log(host, MOTECH_LOG_ERROR, "the tick rate of " SYS_CVAR_SIM_HZ " was refused");
        return rateStatus;
    }
    const int loadStatus = Cache_LoadStart();
    if (loadStatus != MOTECH_OK) {
        host->log(host, MOTECH_LOG_ERROR, "the shared worker pool is absent, the game cannot start its load queue");
        return loadStatus;
    }
    Game_ClockBind(frameClock, nullptr);
    /* The boot draws random numbers, and the engine reseeds only after this returns. The layers start
     * from the seed of the run here, and that reseed restarts them from the same seed. */
    Com_RngReseed(motech_engine_rng_seed(host->engine));
    ItemMenu_RestoreBootMemory();
    Game_Boot(&g_gameSession);
    return MOTECH_OK;
}

void G_Tick(void *self, double fixed_dt) {
    GameModule *module = self;
    if (!Game_IsTickLength(fixed_dt)) {
        G_Fatal("the simulation cannot step by an engine tick of %.9f seconds", fixed_dt);
    }
    Com_RngSharedAdvance();
    module->fixedDt = fixed_dt;
    /* A tick capture waits for the reads: how many ticks a load lasts would else move every seeded draw after it. */
    if (Capture_FixedStep()) {
        Cache_WaitForResourceLoads();
    } else {
        Cache_PumpLoads();
    }
    if (!Net_GameTick(fixed_dt)) {
        Game_Tick(&g_gameSession, fixed_dt);
    }
    IN_LookFrameBuilt();
    /* The alpha compare noise moves once a built frame, at any render rate. */
    Sys_NoiseSeedSet(motech_rng_next_u32(Com_RngLocal(COM_RNG_NOISE)));
    G_MenuFrameTick(fixed_dt, G_TickAuthoredFrame());
    /* A scenario runner's or a console command's match starts where the idle demo starts, without the idle wait: from
     * the main menu or the press prompt, once no mode transition runs. */
    const int owner = UI_ScreenTop(UI_LAYER_MENU);
    const bool waiting = owner == 3 || owner == 24;
    if (waiting && g_gameSettings.counters.transitionActive == 0) {
        (void)Frontend_RunRunnerRequest(owner);
    }
    Preview_RunSweep(owner);
}

void G_TickUnseen(bool unseen) {
    Hud_FramesUnseen(unseen);
}

bool G_TickBuiltFrame(void) {
    return s_module.fixedDt > 0.0; /* every tick builds one */
}

bool G_TickAuthoredFrame(void) {
    return G_TickBuiltFrame() && Game_AuthoredFrameDue();
}

double G_FramePhase(double alpha) {
    return alpha; /* a frame stays up for one tick */
}

double G_FrameClockPassed(double alpha) {
    return Game_AuthoredPassed(alpha);
}

/**
 * Late latch: the turn the built frame lacks is put on it at present, on top of the world as built. Each input device of this
 * machine turns the view of its own seat alone, which is the seat of its number (Com_SplitPortOf). Every other seat, as that of
 * a watched bot, has no device and no late turn. A turn the renderer refuses leaves the view as built: the next built frame holds
 * the whole turn, so no motion is lost.
 * @param module The game module.
 */
static void latch_views(GameModule *module) {
    for (int player = 0; player < IN_PLAYERS; ++player) {
        const NativeMouseLook turn = IN_LookLateOffset(player);
        if (turn.x == 0.0 && turn.y == 0.0) {
            continue;
        }
        const int latched = R_FrameLatch(player, turn.x, turn.y);
        if (latched == MOTECH_OK || module->saidUnlatched) {
            continue;
        }
        module->saidUnlatched = true;
        char message[160];
        const int length = snprintf(message, sizeof message, "late latch refused (%s), the picture stays as built: %.6f, %.6f",
                                    motech_status_name(latched), turn.x, turn.y);
        /* The numbers come last, so a turn too long to print is cut and the reason still stands. */
        if (length > 0) {
            module->host->log(module->host, MOTECH_LOG_INFO, message);
        }
    }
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
    latch_views(module);
    if (Hud_FramePublish(++module->renderedFrames, window.alpha)) {
        G_PictureShown();
    }
}

void G_OnInput(void *self, const MoTechInputEvent *event) {
    /* The Input plugin feeds its map as it hands each event out, so the tick has nothing left to apply. */
    (void)self;
    (void)event;
}

int G_State(void *self, MoTechStateSet *out) {
    (void)self;
    if (out == NULL) {
        return MOTECH_ERR_INVALID;
    }
    *out = *World_StateSet(); /* the random numbers alone: the world has no part that restores itself */
    return MOTECH_OK;
}

void G_OnEvent(void *self, const MoTechTickEvent *event) {
    (void)self;
    G_Fatal("a tick event of kind %u reached the game, which emits none", event == NULL ? 0u : (unsigned)event->kind);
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
