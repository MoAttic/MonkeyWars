/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_look_host.h"
#include "in_binds.h"
#include "in_look_math.h"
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

NativeTurnTrack *IN_TurnTracker(int player)
{
    return (unsigned)player < NATIVE_PLAYERS ? &turn_track[player] : NULL;
}

float IN_TurnSpringScaleNow(void)
{
    float scale = 1.0f;
    for (int i = 0; i < NATIVE_PLAYERS; i++) {
        const float each = IN_TurnSpringScale(&turn_track[i]);
        if (each < scale) scale = each;
    }
    return scale;
}

NativeModernInput IN_ModernInputRead(int player)
{
    NativeModernInput input = {0};
    if ((unsigned)player < NATIVE_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        input = look[player].input;
        look[player].input.mouse = (NativeMouseLook){0};
        look[player].step = (NativeMouseLook){0};
        /* The step of this tick holds every count so far, so the pictures after it start from its pose. */
        IN_LateLatchTick(&look[player].late);
        pthread_mutex_unlock(&look_lock);
    }
    return input;
}

void IN_LookDeferMouse(int player, NativeMouseLook mouse)
{
    if ((unsigned)player >= NATIVE_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].input.mouse.x += mouse.x;
    look[player].input.mouse.y += mouse.y;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook IN_LookLateOffset(int player, double alpha)
{
    NativeMouseLook offset = {0};
    if ((unsigned)player < NATIVE_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        const NativeLateOffset shown = IN_LateLatchPicture(&look[player].late, alpha);
        pthread_mutex_unlock(&look_lock);
        offset = (NativeMouseLook){shown.x, shown.y};
    }
    return offset;
}

int IN_LookLatePrimary(NativeMouseLook *offset, double alpha)
{
    for (int i = 0; i < NATIVE_PLAYERS; i++) {
        const NativeMouseLook each = IN_LookLateOffset(i, alpha);
        if (each.x != 0.0 || each.y != 0.0) {
            *offset = each;
            return 1;
        }
    }
    *offset = (NativeMouseLook){0};
    return 0;
}

void IN_LookStage(int player, NativeMouseLook angles)
{
    if ((unsigned)player >= NATIVE_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].step = angles;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook IN_LookTakeStep(int player)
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

void IN_LookClear(int player)
{
    pthread_mutex_lock(&look_lock);
    clear_look(player);
    pthread_mutex_unlock(&look_lock);
}

int IN_LookScheme(int player, int scheme)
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
int IN_LookCurrentScheme(int player)
{
    pthread_mutex_lock(&look_lock);
    int scheme = look[player].scheme;
    pthread_mutex_unlock(&look_lock);
    return scheme;
}

void IN_ModernInputSample(int player, NativeStick move, NativeStick aim, NativeMouseLook mouse)
{
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme == 2) {
        NativeModernInput *input = &look[player].input;
        input->has_sample = 1;
        input->move = move;
        input->aim = aim;
        input->mouse.x += mouse.x;
        input->mouse.y += mouse.y;
        IN_LateLatchAdd(&look[player].late, mouse.x * NATIVE_LOOK_MOUSE_DEGREES_PER_UNIT * NATIVE_LOOK_RAD_PER_DEGREE,
                            -mouse.y * NATIVE_LOOK_MOUSE_DEGREES_PER_UNIT * NATIVE_LOOK_RAD_PER_DEGREE);
    }
    pthread_mutex_unlock(&look_lock);
}
