/**
 * @module MonkeyWars GameMod plugin: the MoTechGameModApi table and its five callbacks.
 *
 * G_Tick runs one cartridge frame synchronously on the simulation thread. G_Render takes the frame that tick captured
 * and submits it through R_FrameBegin, R_FramePass and R_FrameEnd. Asset reads run as Sys_Jobs jobs and complete on the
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

#include "COMMON/GAME_SESSION.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "ITEMMENU/ITEMMENU.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/LOAD_SOURCE.H"

enum {
    G_VI_RETRACES_PER_SECOND = 60
};

typedef struct GameModule {
    const MoTechHost *host;
    uint32_t retracesPerTick;
    uint64_t renderedFrames;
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
    double retraces = round(fixed_dt * (double)G_VI_RETRACES_PER_SECOND);
    module->retracesPerTick = retraces < 1.0 ? 1u : (uint32_t)retraces;
    Cache_PumpLoads();
    Game_Tick(&g_gameSession, module->retracesPerTick);
}

/**
 * Hands one pass of the captured frame to the renderer.
 * @param pass Pass to record.
 * @param user Unused.
 * @return MOTECH_OK or the renderer status.
 */
static int emitPass(const R_Pass *pass, void *user) {
    (void)user;
    return R_FramePass(pass);
}

void G_Render(void *self, double alpha) {
    GameModule *module = self;
    R_Scene scene;
    if (!Game_TakeBuiltScene(&scene)) {
        return;
    }
    int status = R_FrameBegin((uint32_t)g_hudReferenceViewportWidth, (uint32_t)g_hudReferenceViewportHeight);
    if (status != MOTECH_OK) {
        G_Fatal("R_FrameBegin failed with status %d", status);
    }
    status = R_SceneEachPass(&scene, alpha, emitPass, NULL);
    if (status != MOTECH_OK) {
        G_Fatal("recording the frame passes failed with status %d", status);
    }
    R_FrameQueue *queue = R_LiveFrameQueue();
    R_FramePacket *packet = R_FrameQueueBeginWrite(queue);
    if (packet == NULL) {
        R_ListFree(&scene.items);
        return;
    }
    status = R_FrameEnd(packet);
    if (status != MOTECH_OK) {
        R_FrameQueueCancelWrite(queue, packet);
        G_Fatal("R_FrameEnd failed with status %d", status);
    }
    packet->tick = ++module->renderedFrames;
    packet->alpha = alpha;
    R_FrameQueuePublish(queue, packet);
    R_ListFree(&scene.items);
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
