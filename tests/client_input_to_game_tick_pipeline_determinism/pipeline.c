/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pipeline under test: SDL's own event queue, the game's Sys_PollInput, the Input
 * plugin, the MoTech engine loop and G_OnInput.
 */
#include "pipeline.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <stdio.h>
#include <stdlib.h>

#include "game/g_public.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "sys/sys_public.h"

static MoTechGameModApi mod;
static Pipe_TickFn tick_fn;
static void *tick_user;
static int forwarded;

static int mod_init(void *self, const MoTechHost *host) {
    (void)self;
    (void)host;
    return MOTECH_OK;
}

static void mod_shutdown(void *self) {
    (void)self;
}

static void mod_tick(void *self, double fixed_dt) {
    (void)self;
    (void)fixed_dt;
    if (tick_fn) {
        tick_fn(tick_user);
    }
}

static void mod_render(void *self, double alpha) {
    (void)self;
    (void)alpha;
}

static void mod_reseed(void *self, uint64_t seed) {
    (void)self;
    (void)seed;
}

/* Counts what the engine passes on, then does what the game does with it. */
static void mod_input(void *self, const MoTechInputEvent *event) {
    ++forwarded;
    G_OnInput(self, event);
}

void Pipe_Start(uint64_t hz, Pipe_TickFn tick, void *user) {
    TEST_CHECK(SDL_InitSubSystem(SDL_INIT_EVENTS));
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine != nullptr);
    TEST_CHECK(motech_engine_set_tick_rate(engine, (MoTechTickRate){hz, MOTECH_NS_PER_SECOND}) ==
               MOTECH_OK);
    const MoTechPluginInfo input = IN_Plugin();
    TEST_CHECK(motech_engine_register_plugin(engine, &input) == MOTECH_OK);

    MoTechPluginInfo game = G_Plugin();
    mod = *(const MoTechGameModApi *)game.api;
    TEST_CHECK(mod.on_input == G_OnInput);
    mod.init = mod_init;
    mod.shutdown = mod_shutdown;
    mod.tick = mod_tick;
    mod.render = mod_render;
    mod.reseed = mod_reseed;
    mod.on_input = mod_input;
    game.api = &mod;
    tick_fn = tick;
    tick_user = user;
    forwarded = 0;
    TEST_CHECK(motech_engine_register_plugin(engine, &game) == MOTECH_OK);
    TEST_CHECK(motech_engine_boot(engine) == MOTECH_OK);
    IN_SdlMouseCaptured(true); /* no window here can take the mouse, so the test states the capture */
}

void Pipe_Stop(void) {
    IN_SdlMouseCaptured(false);
    IN_Shutdown();
    InTest_Destroy();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

int Pipe_Poll(void) {
    Sys_Input window;
    TEST_CHECK(Sys_PollInput(&window));
    const int drained = motech_engine_pump_input(InTest_Engine());
    TEST_CHECK(drained >= 0);
    return drained;
}

int Pipe_Frame(double seconds) {
    (void)Pipe_Poll();
    const int ticks = motech_engine_advance(InTest_Engine(), seconds);
    TEST_CHECK(ticks >= 0);
    return ticks;
}

int Pipe_Forwarded(void) {
    return forwarded;
}

IN_PadFrame Pipe_Read(int player) {
    IN_PadFrame frame;
    TEST_CHECK(IN_PadRead(player, &frame) == MOTECH_OK);
    return frame;
}

static void push(SDL_Event *event) {
    TEST_CHECK(SDL_PushEvent(event));
}

void Pipe_Key(int scancode, bool down) {
    SDL_Event event = {0};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = (SDL_Scancode)scancode;
    event.key.down = down;
    push(&event);
}

void Pipe_Button(int button, bool down) {
    SDL_Event event = {0};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = (Uint8)button;
    event.button.down = down;
    push(&event);
}

void Pipe_Motion(float x, float y) {
    SDL_Event event = {0};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.xrel = x;
    event.motion.yrel = y;
    push(&event);
}

void Pipe_FocusLost(void) {
    SDL_Event event = {0};
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    push(&event);
}

void Pipe_Pad(uint32_t type, int owner, int code, float value) {
    const MoTechInputEvent event = {.type = type,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(owner, code),
                                    .value = value};
    TEST_CHECK(IN_SdlPush(&event) == MOTECH_OK);
}
