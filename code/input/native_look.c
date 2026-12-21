/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_look_host.h"
#include "native_binds.h"
#include "native_look_math.h"
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t look_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    int scheme;
    NativeModernInput input;
    NativeMouseLook step;
    NativeLateLatch late;
} look[NATIVE_PLAYERS];
/* The game thread alone reads and writes these. */
static NativeTurnTrack turn_track[NATIVE_PLAYERS];

NativeTurnTrack *native_turn_tracker(int player)
{
    return (unsigned)player < NATIVE_PLAYERS ? &turn_track[player] : NULL;
}

float native_turn_spring_scale_now(void)
{
    float scale = 1.0f;
    for (int i = 0; i < NATIVE_PLAYERS; i++) {
        const float each = native_turn_spring_scale(&turn_track[i]);
        if (each < scale) scale = each;
    }
    return scale;
}

NativeModernInput native_modern_input_read(int player)
{
    NativeModernInput input = {0};
    if ((unsigned)player < NATIVE_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        input = look[player].input;
        look[player].input.mouse = (NativeMouseLook){0};
        look[player].step = (NativeMouseLook){0};
        /* The step of this tick holds every count so far, so the pictures after it start from its pose. */
        native_late_latch_tick(&look[player].late);
        pthread_mutex_unlock(&look_lock);
    }
    return input;
}

void native_look_defer_mouse(int player, NativeMouseLook mouse)
{
    if ((unsigned)player >= NATIVE_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].input.mouse.x += mouse.x;
    look[player].input.mouse.y += mouse.y;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook native_look_late_offset(int player, double alpha)
{
    NativeMouseLook offset = {0};
    if ((unsigned)player < NATIVE_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        const NativeLateOffset shown = native_late_latch_picture(&look[player].late, alpha);
        pthread_mutex_unlock(&look_lock);
        offset = (NativeMouseLook){shown.x, shown.y};
    }
    return offset;
}

int native_look_late_primary(NativeMouseLook *offset, double alpha)
{
    for (int i = 0; i < NATIVE_PLAYERS; i++) {
        const NativeMouseLook each = native_look_late_offset(i, alpha);
        if (each.x != 0.0 || each.y != 0.0) {
            *offset = each;
            return 1;
        }
    }
    *offset = (NativeMouseLook){0};
    return 0;
}

void native_look_stage(int player, NativeMouseLook angles)
{
    if ((unsigned)player >= NATIVE_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].step = angles;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook native_look_take_step(int player)
{
    NativeMouseLook step = {0};
    if ((unsigned)player < NATIVE_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        step = look[player].step;
        look[player].step = (NativeMouseLook){0};
        pthread_mutex_unlock(&look_lock);
    }
    return step;
}

static void clear_look(int player)
{
    look[player].input = (NativeModernInput){0};
    look[player].step = (NativeMouseLook){0};
    look[player].late = (NativeLateLatch){0};
}

void native_look_clear(int player)
{
    pthread_mutex_lock(&look_lock);
    clear_look(player);
    pthread_mutex_unlock(&look_lock);
}

int native_look_scheme(int player, int scheme)
{
    if (player < 0 || player >= NATIVE_PLAYERS || scheme < 0 || scheme >= NATIVE_SCHEMES) {
        fprintf(stderr, "native_look: scheme %d for player %d refused\n", scheme, player);
        return 0;
    }
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme != scheme) {
        look[player].scheme = scheme;
        clear_look(player);
    }
    pthread_mutex_unlock(&look_lock);
    return 1;
}

/* Both the window and the guest read the selected scheme for a valid port. */
int native_look_current_scheme(int player)
{
    pthread_mutex_lock(&look_lock);
    int scheme = look[player].scheme;
    pthread_mutex_unlock(&look_lock);
    return scheme;
}

void native_modern_input_sample(int player, NativeStick move, NativeStick aim, NativeMouseLook mouse)
{
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme == 2) {
        NativeModernInput *input = &look[player].input;
        input->has_sample = 1;
        input->move = move;
        input->aim = aim;
        input->mouse.x += mouse.x;
        input->mouse.y += mouse.y;
        native_late_latch_add(&look[player].late, mouse.x * NATIVE_LOOK_MOUSE_DEGREES_PER_UNIT * NATIVE_LOOK_RAD_PER_DEGREE,
                            -mouse.y * NATIVE_LOOK_MOUSE_DEGREES_PER_UNIT * NATIVE_LOOK_RAD_PER_DEGREE);
    }
    pthread_mutex_unlock(&look_lock);
}
