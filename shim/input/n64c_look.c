/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_look_host.h"
#include "n64c_binds.h"
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t look_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    int scheme;
    N64cModernInput input;
    N64cMouseLook step;
} look[N64C_PLAYERS];

N64cModernInput n64c_modern_input_read(int player)
{
    N64cModernInput input = {0};
    if ((unsigned)player < N64C_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        input = look[player].input;
        look[player].input.mouse = (N64cMouseLook){0};
        look[player].step = (N64cMouseLook){0};
        pthread_mutex_unlock(&look_lock);
    }
    return input;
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
    }
    pthread_mutex_unlock(&look_lock);
}
