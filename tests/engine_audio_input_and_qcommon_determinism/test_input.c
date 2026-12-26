/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bit identical input output over repeated fresh engines: the factory keymap, the ticks a key and
 * mouse stream reads, the key script replay of the rig and the touch bridge. */
#include "det.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_scancode.h>

#include "../test_text.h"
#include "in_actions.h"
#include "in_keymap.h"
#include "in_life.h"
#include "in_look.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_rig.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_touch.h"

static const int keys[] = {SDL_SCANCODE_W,    SDL_SCANCODE_A,      SDL_SCANCODE_S,
                           SDL_SCANCODE_D,    SDL_SCANCODE_SPACE,  SDL_SCANCODE_TAB,
                           SDL_SCANCODE_1,    SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UP,
                           SDL_SCANCODE_DOWN, SDL_SCANCODE_RETURN};
enum { KEYS = sizeof keys / sizeof keys[0] };

/* A new engine, file system and plugin state for each run. */
static void fresh_start(void) {
    Test_Check(InTest_Engine() != nullptr, "the engine starts");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(info.kind == MOTECH_PLUGIN_INPUT, "the input plugin describes itself");
    (void)InTest_Frame();
}

static void fresh_stop(void) {
    IN_Shutdown();
    InTest_Destroy();
}

static void det_event(Det *det, const MoTechInputEvent *event) {
    DET(det, event->type);
    DET(det, event->device);
    DET(det, event->code);
    DET(det, event->value);
    DET(det, event->dx);
    DET(det, event->dy);
}

static size_t det_ring(Det *det, int poison) {
    MoTechInputEvent event;
    memset(&event, poison, sizeof event);
    size_t count = 0;
    for (; IN_SdlPop(&event) == 1; ++count)
        det_event(det, &event);
    return count;
}

static void keymap_scenario(Det *det, int poison, uint32_t index) {
    (void)index;
    fresh_start();
    Test_Check(IN_KeymapInit() == MOTECH_OK, "the key table builds");
    MoTechConfig *config = IN_Config();
    Test_Check(config != nullptr, "the plugin holds a config");
    det_u64(det, (uint64_t)IN_KeymapFactory(config));
    det_u64(det, IN_KeymapSignature(config));
    for (int scancode = 0; scancode < SDL_SCANCODE_COUNT; ++scancode)
        det_u64(det, IN_KeymapKeyCode(scancode));
    for (size_t i = 0; i < IN_KeymapNameCount(); ++i)
        det_bytes(det, IN_KeymapName(i), strlen(IN_KeymapName(i)) + 1);
    for (int player = 0; player < IN_PLAYERS; ++player) {
        for (int target = 0; target < IN_ACT_GAME_COUNT; ++target) {
            const char *names[8];
            memset((void *)names, poison, sizeof names);
            const size_t found = IN_KeymapKeysFor(config, player, target, names, 8);
            det_u64(det, found);
            for (size_t i = 0; i < found; ++i)
                det_bytes(det, names[i], strlen(names[i]) + 1);
        }
    }
    fresh_stop();
}

/* One second of render frames at a rate, each fed the same keys and mouse and read by one tick. */
static void ticks_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    fresh_start();
    uint32_t state = 17u;
    bool held[KEYS] = {false};
    unsigned pressed = 0;
    for (uint32_t frame = 0; frame < hz; ++frame) {
        const uint32_t key = det_next(&state) % KEYS;
        held[key] = !held[key];
        InTest_Key(keys[key], held[key]);
        const float dx = det_unit(&state) * 20.0f, dy = det_unit(&state) * 20.0f;
        const SDL_Event motion = {
            .motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = dx, .yrel = dy}};
        IN_SdlMouseCaptured(true);
        IN_SdlEvent(&motion);
        det_u64(det, (uint64_t)InTest_Frame());
        for (int player = 0; player < IN_PLAYERS; ++player) {
            IN_PadFrame pad;
            memset(&pad, poison, sizeof pad);
            const int status = IN_PadRead(player, &pad);
            det_u64(det, (uint64_t)status);
            if (status != MOTECH_OK)
                continue;
            DET(det, pad.buttons);
            DET(det, pad.stick_x);
            DET(det, pad.stick_y);
            det_u64(det, pad.connected);
            pressed |= pad.buttons;
        }
        const IN_ModernInput modern = IN_ModernInputRead(0);
        DET(det, modern.mouse.x);
        DET(det, modern.mouse.y);
    }
    Test_Check(hz == 1 || pressed != 0, "the ticks read pressed buttons");
    fresh_stop();
}

/* The rig replays a key script by input frame: the events it queues are the same on every replay.
 */
static void rig_scenario(Det *det, int poison, uint32_t index) {
    const uint32_t hz = det_rates[index];
    static const char path[] = "determinism_keys.txt";
    FILE *script = fopen(path, "w");
    Test_Check(script != nullptr, "the key script opens");
    uint32_t state = 23u;
    for (uint32_t line = 0; line < 48; ++line) {
        const int written = fprintf(script, "%u %d %u\n", 1u + line * hz / 48u,
                                    keys[det_next(&state) % KEYS], (line + 1u) % 2u);
        Test_Check(written > 0, "the key script takes a line");
    }
    Test_Check(fclose(script) == 0, "the key script is written");
    Test_Check(IN_KeymapInit() == MOTECH_OK, "the key table builds");
    IN_RigStop();
    Test_Check(IN_RigLoad(nullptr, path) == MOTECH_OK, "the key script loads");
    size_t events = 0;
    for (uint32_t frame = 0; frame < hz; ++frame) {
        IN_RigTick();
        det_u64(det, frame);
        events += det_ring(det, poison);
    }
    Test_Check(events == 48, "the rig replays every line");
    IN_RigStop();
    IN_SdlShutdown();
    Test_Remove(path);
}

/* Fingers over a surface: a stick finger, a look finger and a tap, then every finger lifted. */
static void touch_scenario(Det *det, int poison, uint32_t index) {
    const DetSize size = det_sizes[index];
    fresh_start();
    Test_Check(motech_cvar_set(motech_engine_cvars(InTest_Engine()), "in_touch", "1") == MOTECH_OK,
               "the touch bridge switches on");
    det_u64(det, (uint64_t)IN_TouchSurface((float)size.width, (float)size.height));
    uint32_t state = 29u;
    size_t events = 0;
    for (int step = 0; step < 96; ++step) {
        const uint32_t finger = det_next(&state) % 3u;
        const float x = (float)(det_next(&state) % 1001u) / 1000.0f;
        const float y = (float)(det_next(&state) % 1001u) / 1000.0f;
        const bool down = det_next(&state) % 4u != 0u;
        det_u64(det, (uint64_t)IN_TouchFinger(finger, x, y, down));
        events += det_ring(det, poison);
    }
    IN_TouchReset();
    events += det_ring(det, poison);
    Test_Check(events > 0, "the fingers make events");
    fresh_stop();
}

int main(void) {
    (void)det_repeat("factory keymap", keymap_scenario, 0);
    det_sweep("input ticks", ticks_scenario, DET_RATES);
    det_sweep("rig replay", rig_scenario, DET_RATES);
    det_sweep("touch bridge", touch_scenario, DET_SIZES);
    puts("input determinism passed");
    return 0;
}
