/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_look_host.h"
#include "in_actions.h"
#include "in_ranges.h"
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t look_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    int scheme;
    IN_ModernInput input;
    NativeMouseLook step;
    MoTechLook late;
} look[IN_PLAYERS];
/* The game thread alone writes these. The window owner and the game state set them between polls. */
static struct {
    bool console_open, paused, touch_mode;
} capture;

/* Linear and nothing else: every count turns the view by the same angle. Pitch is up positive, a mouse count down is
 * positive, so the pitch sign is flipped. */
static MoTechLookTune mouse_tune(void)
{
    return (MoTechLookTune){.yaw_per_count = IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE,
                            .pitch_per_count = IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE,
                            .invert_pitch = true};
}

NativeMouseLook IN_LookMouseAngles(NativeMouseLook units)
{
    const MoTechLookTune tune = mouse_tune();
    MoTechLook turn = {0};
    MoTechLookOffset angles = {0};
    if (motech_look_add(&turn, &tune, units.x, units.y) != MOTECH_OK) {
        fprintf(stderr, "in_look: mouse counts %g, %g refused\n", units.x, units.y);
        return (NativeMouseLook){0};
    }
    (void)motech_look_take(&turn, &angles);
    return (NativeMouseLook){angles.yaw, angles.pitch};
}

float IN_TurnSpringScaleNow(void)
{
    return 1.0f;
}

IN_ModernInput IN_ModernInputRead(int player)
{
    IN_ModernInput input = {0};
    if ((unsigned)player < IN_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        input = look[player].input;
        input.turn = IN_LookMouseAngles(input.mouse);
        look[player].input.mouse = (NativeMouseLook){0};
        look[player].step = (NativeMouseLook){0};
        /* The step of this tick holds every count so far, so the pictures after it start from its pose. */
        motech_look_tick(&look[player].late);
        pthread_mutex_unlock(&look_lock);
    }
    return input;
}

void IN_LookDeferMouse(int player, NativeMouseLook mouse)
{
    if ((unsigned)player >= IN_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].input.mouse.x += mouse.x;
    look[player].input.mouse.y += mouse.y;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook IN_LookLateOffset(int player, double alpha)
{
    NativeMouseLook offset = {0};
    if ((unsigned)player < IN_PLAYERS) {
        MoTechLookOffset shown = {0};
        pthread_mutex_lock(&look_lock);
        const int status = motech_look_picture(&look[player].late, alpha, &shown);
        pthread_mutex_unlock(&look_lock);
        if (status != MOTECH_OK) {
            fprintf(stderr, "in_look: late offset of player %d refused\n", player);
            return offset;
        }
        offset = (NativeMouseLook){shown.yaw, shown.pitch};
    }
    return offset;
}

int IN_LookLatePrimary(NativeMouseLook *offset, double alpha)
{
    for (int i = 0; i < IN_PLAYERS; i++) {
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
    if ((unsigned)player >= IN_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    look[player].step = angles;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook IN_LookTakeStep(int player)
{
    NativeMouseLook step = {0};
    if ((unsigned)player < IN_PLAYERS) {
        pthread_mutex_lock(&look_lock);
        step = look[player].step;
        look[player].step = (NativeMouseLook){0};
        pthread_mutex_unlock(&look_lock);
    }
    return step;
}

static void clear_look(int player)
{
    look[player].input = (IN_ModernInput){0};
    look[player].step = (NativeMouseLook){0};
    look[player].late = (MoTechLook){0};
}

void IN_LookClear(int player)
{
    pthread_mutex_lock(&look_lock);
    clear_look(player);
    pthread_mutex_unlock(&look_lock);
}

int IN_LookScheme(int player, int scheme)
{
    if (player < 0 || player >= IN_PLAYERS || scheme < 0 || scheme >= IN_SCHEMES) {
        fprintf(stderr, "in_look: scheme %d for player %d refused\n", scheme, player);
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

void IN_ModernInputSample(int player, IN_Stick move, IN_Stick aim, NativeMouseLook mouse)
{
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme == 2) {
        IN_ModernInput *input = &look[player].input;
        const MoTechLookTune tune = mouse_tune();
        if (motech_look_add(&look[player].late, &tune, mouse.x, mouse.y) != MOTECH_OK) {
            fprintf(stderr, "in_look: mouse counts %g, %g of player %d refused\n", mouse.x, mouse.y, player);
        } else {
            input->mouse.x += mouse.x;
            input->mouse.y += mouse.y;
        }
        input->has_sample = 1;
        input->move = move;
        input->aim = aim;
    }
    pthread_mutex_unlock(&look_lock);
}

void IN_LookCaptureSet(bool console_open, bool paused, bool touch_mode)
{
    capture.console_open = console_open;
    capture.paused = paused;
    capture.touch_mode = touch_mode;
}

MoTechCaptureDecision IN_LookCaptureDecide(bool has_mouse, bool focused, bool active, bool menu_open)
{
    const MoTechCaptureInput facts = {.has_mouse = has_mouse,
                                      .focused = focused && active,
                                      .menu_open = menu_open,
                                      .console_open = capture.console_open,
                                      .paused = capture.paused,
                                      .touch_mode = capture.touch_mode};
    return motech_look_capture_decide(&facts);
}
