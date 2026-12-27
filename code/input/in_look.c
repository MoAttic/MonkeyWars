/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_look_host.h"
#include "in_actions.h"
#include "in_ranges.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>

static pthread_mutex_t look_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    int scheme;
    IN_ModernInput input;
    NativeMouseLook step;
    MoTechLook late;
    NativeMouseLook waiting; /* polled since the last tick, so no tick holds it yet */
    IN_LookRoom room;
    bool bounded; /* room holds what the view of the built frame said */
    bool turned;  /* the view took the mouse since the last built frame */
    bool blocked; /* the view of the built frame took no mouse, so its pictures do not turn */
    bool read;    /* the game read the mouse since the last built frame */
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

static bool finite_look(NativeMouseLook value)
{
    return isfinite(value.x) && isfinite(value.y);
}

/* A stick that is not finite is at rest, after saying so: it must not reach the game. */
static IN_Stick checked_stick(IN_Stick stick, const char *name, int player)
{
    if (isfinite(stick.x) && isfinite(stick.y))
        return stick;
    (void)fprintf(stderr, "in_look: %s stick %g, %g of player %d refused\n", name, (double)stick.x, (double)stick.y, player);
    return (IN_Stick){0};
}

NativeMouseLook IN_LookMouseAngles(NativeMouseLook units)
{
    const MoTechLookTune tune = mouse_tune();
    MoTechLook turn = {0};
    MoTechLookOffset angles = {0};
    if (motech_look_add(&turn, &tune, units.x, units.y) != MOTECH_OK) {
        (void)fprintf(stderr, "in_look: mouse counts %g, %g refused\n", units.x, units.y);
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
        /* The frame this read builds holds every count so far and is not interpolated, so nothing of the offset shown
         * before stays on the pictures after it. */
        look[player].late = (MoTechLook){0};
        look[player].read = true;
        pthread_mutex_unlock(&look_lock);
    }
    return input;
}

void IN_LookFrameBuilt(void)
{
    pthread_mutex_lock(&look_lock);
    for (int player = 0; player < IN_PLAYERS; ++player) {
        if (!look[player].read) {
            look[player].input.mouse = (NativeMouseLook){0};
            look[player].late = (MoTechLook){0};
        }
        look[player].blocked = !look[player].turned;
        look[player].turned = false;
        look[player].read = false;
    }
    pthread_mutex_unlock(&look_lock);
}

void IN_LookDeferMouse(int player, NativeMouseLook mouse)
{
    if ((unsigned)player >= IN_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    const NativeMouseLook sum = {look[player].input.mouse.x + mouse.x, look[player].input.mouse.y + mouse.y};
    if (finite_look(sum))
        look[player].input.mouse = sum;
    else
        (void)fprintf(stderr, "in_look: deferred mouse counts %g, %g of player %d refused\n", mouse.x, mouse.y, player);
    pthread_mutex_unlock(&look_lock);
}

void IN_LookViewTurned(int player, IN_LookRoom room)
{
    if ((unsigned)player >= IN_PLAYERS) return;
    if (!(room.down >= 0.0) || !(room.up >= 0.0)) {
        (void)fprintf(stderr, "in_look: room %g down and %g up of player %d refused\n", room.down, room.up, player);
        return;
    }
    pthread_mutex_lock(&look_lock);
    look[player].room = room;
    look[player].bounded = true;
    look[player].turned = true;
    pthread_mutex_unlock(&look_lock);
}

void IN_LookWaiting(int player, NativeMouseLook mouse)
{
    if ((unsigned)player >= IN_PLAYERS) return;
    if (!finite_look(mouse)) {
        (void)fprintf(stderr, "in_look: waiting mouse counts %g, %g of player %d refused\n", mouse.x, mouse.y, player);
        return;
    }
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme == 2)
        look[player].waiting = mouse;
    pthread_mutex_unlock(&look_lock);
}

NativeMouseLook IN_LookLateOffset(int player)
{
    NativeMouseLook offset = {0};
    if ((unsigned)player < IN_PLAYERS) {
        MoTechLookOffset shown = {0};
        pthread_mutex_lock(&look_lock);
        const bool blocked = look[player].blocked, bounded = look[player].bounded;
        const IN_LookRoom room = look[player].room;
        const NativeMouseLook waiting = IN_LookMouseAngles(look[player].waiting);
        /* No carry is ever held, so the alpha of the picture plays no part. */
        const int status = motech_look_picture(&look[player].late, 1.0, &shown);
        pthread_mutex_unlock(&look_lock);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "in_look: late offset of player %d refused\n", player);
            return offset;
        }
        if (blocked)
            return offset;
        offset = (NativeMouseLook){shown.yaw + waiting.x, shown.pitch + waiting.y};
        if (bounded)
            offset = (NativeMouseLook){room.yaw ? offset.x : 0.0, fmax(-room.down, fmin(room.up, offset.y))};
    }
    return offset;
}

int IN_LookLatePrimary(NativeMouseLook *offset)
{
    if (!offset)
        return 0;
    for (int i = 0; i < IN_PLAYERS; i++) {
        const NativeMouseLook each = IN_LookLateOffset(i);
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
    if (!finite_look(angles)) {
        (void)fprintf(stderr, "in_look: staged angles %g, %g of player %d refused\n", angles.x, angles.y, player);
        return;
    }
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
    look[player].waiting = (NativeMouseLook){0};
    look[player].bounded = look[player].blocked = false;
}

void IN_LookClear(int player)
{
    if ((unsigned)player >= IN_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    clear_look(player);
    pthread_mutex_unlock(&look_lock);
}

int IN_LookScheme(int player, int scheme)
{
    if (player < 0 || player >= IN_PLAYERS || scheme < 0 || scheme >= IN_SCHEMES) {
        (void)fprintf(stderr, "in_look: scheme %d for player %d refused\n", scheme, player);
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
    if ((unsigned)player >= IN_PLAYERS) return 0;
    pthread_mutex_lock(&look_lock);
    int scheme = look[player].scheme;
    pthread_mutex_unlock(&look_lock);
    return scheme;
}

void IN_ModernInputSample(int player, IN_Stick move, IN_Stick aim, NativeMouseLook mouse)
{
    if ((unsigned)player >= IN_PLAYERS) return;
    pthread_mutex_lock(&look_lock);
    if (look[player].scheme == 2) {
        IN_ModernInput *input = &look[player].input;
        const MoTechLookTune tune = mouse_tune();
        const NativeMouseLook sum = {input->mouse.x + mouse.x, input->mouse.y + mouse.y};
        if (!finite_look(sum) || motech_look_add(&look[player].late, &tune, mouse.x, mouse.y) != MOTECH_OK)
            (void)fprintf(stderr, "in_look: mouse counts %g, %g of player %d refused\n", mouse.x, mouse.y, player);
        else
            input->mouse = sum;
        input->has_sample = 1;
        input->move = checked_stick(move, "move", player);
        input->aim = checked_stick(aim, "aim", player);
        look[player].waiting = (NativeMouseLook){0};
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
