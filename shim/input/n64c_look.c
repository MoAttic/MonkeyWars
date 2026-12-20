/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_look_host.h"
#include "n64c_binds.h"
#include "n64c_look_math.h"
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t look_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    int scheme;
    N64cModernInput input;
    N64cMouseLook step;
    N64cLateLatch late;
} look[N64C_PLAYERS];
/* The game thread alone reads and writes these. */
static N64cTurnTrack turn_track[N64C_PLAYERS];

N64cTurnTrack *n64c_turn_tracker(int player)
{
    return (unsigned)player < N64C_PLAYERS ? &turn_track[player] : NULL;
}

float n64c_turn_spring_scale_now(void)
{
    float scale = 1.0f;
    for (int i = 0; i < N64C_PLAYERS; i++) {
        const float each = n64c_turn_spring_scale(&turn_track[i]);
        if (each < scale) scale = each;
    }
    return scale;
}

N64cModernInput n64c_modern_input_read(int player)
{
    N64cModernInput input = {0};
    if ((unsigned)player < N64C_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        input = look[player].input;
        look[player].input.mouse = (N64cMouseLook){0};
        look[player].step = (N64cMouseLook){0};
        /* The step of this tick holds every count so far, so the pictures after it start from its pose. */
        n64c_late_latch_tick(&look[player].late);
        pthread_mutex_unlock(&look_lock);
    }
    return input;
}

void n64c_look_defer_mouse(int player, N64cMouseLook mouse)
{
    if ((unsigned)player >= N64C_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].input.mouse.x += mouse.x;
    look[player].input.mouse.y += mouse.y;
    pthread_mutex_unlock(&look_lock);
}

N64cMouseLook n64c_look_late_offset(int player, double alpha)
{
    N64cMouseLook offset = {0};
    if ((unsigned)player < N64C_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        const N64cLateOffset shown = n64c_late_latch_picture(&look[player].late, alpha);
        pthread_mutex_unlock(&look_lock);
        offset = (N64cMouseLook){shown.x, shown.y};
    }
    return offset;
}

int n64c_look_late_primary(N64cMouseLook *offset, double alpha)
{
    for (int i = 0; i < N64C_PLAYERS; i++) {
        const N64cMouseLook each = n64c_look_late_offset(i, alpha);
        if (each.x != 0.0 || each.y != 0.0) {
            *offset = each;
            return 1;
        }
    }
    *offset = (N64cMouseLook){0};
    return 0;
}

void n64c_look_stage(int player, N64cMouseLook angles)
{
    if ((unsigned)player >= N64C_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].step = angles;
    pthread_mutex_unlock(&look_lock);
}

N64cMouseLook n64c_look_take_step(int player)
{
    N64cMouseLook step = {0};
    if ((unsigned)player < N64C_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        step = look[player].step;
        look[player].step = (N64cMouseLook){0};
        pthread_mutex_unlock(&look_lock);
    }
    return step;
}

static void clear_look(int player)
{
    look[player].input = (N64cModernInput){0};
    look[player].step = (N64cMouseLook){0};
    look[player].late = (N64cLateLatch){0};
}

void n64c_look_clear(int player)
{
    pthread_mutex_lock(&look_lock);
    clear_look(player);
    pthread_mutex_unlock(&look_lock);
}

int n64c_look_scheme(int player, int scheme)
{
    if (player < 0 || player >= N64C_PLAYERS || scheme < 0 || scheme >= N64C_SCHEMES) {
        fprintf(stderr, "n64c_look: scheme %d for player %d refused\n", scheme, player);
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
int n64c_look_current_scheme(int player)
{
    pthread_mutex_lock(&look_lock);
    int scheme = look[player].scheme;
    pthread_mutex_unlock(&look_lock);
    return scheme;
}

void n64c_modern_input_sample(int player, N64cStick move, N64cStick aim, N64cMouseLook mouse)
{
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme == 2) {
        N64cModernInput *input = &look[player].input;
        input->has_sample = 1;
        input->move = move;
        input->aim = aim;
        input->mouse.x += mouse.x;
        input->mouse.y += mouse.y;
        n64c_late_latch_add(&look[player].late, mouse.x * N64C_LOOK_MOUSE_DEGREES_PER_UNIT * N64C_LOOK_RAD_PER_DEGREE,
                            -mouse.y * N64C_LOOK_MOUSE_DEGREES_PER_UNIT * N64C_LOOK_RAD_PER_DEGREE);
    }
    pthread_mutex_unlock(&look_lock);
}
