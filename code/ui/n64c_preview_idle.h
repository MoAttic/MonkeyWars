/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_PREVIEW_IDLE_H
#define N64C_PREVIEW_IDLE_H
/* The idle pose of a menu 3D preview (the bust of the Trial Catalog, Character Select and the Pause Bay).
 *
 * The cartridge advances an actor's pose by the frame's elapsed time, and only for an actor that is flagged to animate
 * while the world is in its menu mode. A menu preview is drawn when the world is paused or in menu mode, where that time
 * is zero and the flag is not set, so the model held its first pose and never breathed. The preview takes its own step
 * instead: the game's step when it has one, and otherwise the whole game ticks that passed since this same preview was
 * last drawn, so a faster frame rate never speeds the breathing up and a second draw inside one tick never doubles it.
 * Pure C: the tick counter and the preview identity are arguments, nothing reads time or a window. */
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The actor flag that lets a pose advance while the world is in its menu mode (Gobjinst_UpdateActorRootDisplacement and
 * Gobjinst_AdvanceActorRootMotion both return early without it). */
#define N64C_PREVIEW_ACTOR_MENU_ANIMATES 0x2000u
/* The most game ticks one draw advances: a stalled window that comes back does not jump the model through its idle loop. */
#define N64C_PREVIEW_IDLE_STEP_MAX 4.0f
/* How many previews are tracked at once: a four player split shows four busts. */
#define N64C_PREVIEW_IDLE_SLOTS 8

typedef struct {
    uintptr_t key[N64C_PREVIEW_IDLE_SLOTS];
    int32_t tick[N64C_PREVIEW_IDLE_SLOTS];
    uint8_t used[N64C_PREVIEW_IDLE_SLOTS];
    unsigned next; /* the slot a preview that is not tracked yet takes: the oldest goes first */
} N64cPreviewIdle;

static inline uint32_t n64c_preview_idle_flags(uint32_t flags)
{
    return flags | N64C_PREVIEW_ACTOR_MENU_ANIMATES;
}

/* The elapsed time to advance the pose of the preview named by key, drawn at game tick `tick`. game_step is the elapsed
 * time the game holds now. A positive one stands as it is. Otherwise the step is the ticks since this preview was last
 * drawn, at least one for a preview seen for the first time, held to N64C_PREVIEW_IDLE_STEP_MAX, and 0 for a second draw
 * inside the same tick. */
static inline float n64c_preview_idle_step(N64cPreviewIdle *state, uintptr_t key, int32_t tick, float game_step)
{
    unsigned i, slot = N64C_PREVIEW_IDLE_SLOTS;
    int32_t delta;
    if (!state) return game_step > 0.0f ? game_step : 0.0f;
    for (i = 0; i < N64C_PREVIEW_IDLE_SLOTS; ++i)
        if (state->used[i] && state->key[i] == key) {
            slot = i;
            break;
        }
    if (slot == N64C_PREVIEW_IDLE_SLOTS) {
        slot = state->next++ % N64C_PREVIEW_IDLE_SLOTS;
        state->used[slot] = 1;
        state->key[slot] = key;
        state->tick[slot] = tick - 1; /* a first draw advances one tick */
    }
    delta = tick - state->tick[slot];
    state->tick[slot] = tick;
    if (game_step > 0.0f) return game_step;
    if (delta <= 0) return 0.0f;
    return delta > (int32_t)N64C_PREVIEW_IDLE_STEP_MAX ? N64C_PREVIEW_IDLE_STEP_MAX : (float)delta;
}

#ifdef __cplusplus
}
#endif
#endif
