/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/ITEMRECAT20V1.H"
#include "MATH/math_controller_events.H"
#include <stdio.h>
#include <stdlib.h>

enum { PROFILE_PICKER = 19, MAIN_MENU = 3, PAD_A = 0x8000 };
enum { UP = 5, DOWN, LEFT, RIGHT };
enum { PAD_UP = 0x0800, PAD_DOWN = 0x0400, PAD_LEFT = 0x0200, PAD_RIGHT = 0x0100 };

typedef struct {
    s32 code, control, value;
} MenuEvent;

static Callback controller_events;
Callback *g_controllerEventState = &controller_events;
static s32 owner;
static MenuEvent events[8];
static size_t event_count;

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "Profile picker line %d: %s\n", __LINE__, #test); \
    exit(1); \
} } while (0)

extern void Controller_DispatchControllerProfileChanges(char *profile);

s32 GetMenuScreenOwner(void) { return owner; }
s32 Smos_GetControlRepeatLimit(void) { return 3000; }

s32 Menu_RouteElementEvent(s32 target, s32 code, s32 source, s32 control, s32 value)
{
    CHECK(target == owner);
    CHECK(source == (3 << 16));
    CHECK(event_count < sizeof events / sizeof events[0]);
    events[event_count++] = (MenuEvent){code, control, value};
    return 0;
}

static void sample(s32 buttons, s32 previous, s8 x, s8 y)
{
    struct ControllerProfile profile = {
        .buttons = buttons, .previousButtons = previous, .stickX = x, .stickY = y,
    };
    event_count = 0;
    Controller_DispatchControllerProfileChanges((char *)&profile);
}

static void check_event(size_t index, s32 code, s32 control, s32 value)
{
    CHECK(index < event_count);
    CHECK(events[index].code == code);
    CHECK(events[index].control == control);
    CHECK(events[index].value == value);
}

int main(void)
{
    const struct {
        s32 button, event, magnitude;
    } moves[] = {
        {PAD_UP, UP, 8000}, {PAD_DOWN, DOWN, -8000},
        {PAD_LEFT, LEFT, -8000}, {PAD_RIGHT, RIGHT, 8000},
    };

    for (size_t i = 0; i < sizeof moves / sizeof moves[0]; ++i) {
        owner = PROFILE_PICKER;
        sample(moves[i].button, 0, 0, 0);
#if RAGE_NATIVE_SETTINGS
        CHECK(event_count == 1);
        check_event(0, moves[i].event, 1, moves[i].magnitude);
#else
        CHECK(event_count == 4);
        check_event(0, moves[i].event, 1, 10000);
#endif
        sample(moves[i].button, moves[i].button, 0, 0);
        CHECK(event_count == 0);
        sample(0, moves[i].button, 0, 0);

        owner = MAIN_MENU;
        sample(moves[i].button, 0, 0, 0);
        CHECK(event_count == 4);
        check_event(0, moves[i].event, 1, 10000);
        sample(0, moves[i].button, 0, 0);
    }

    owner = PROFILE_PICKER;
#if RAGE_NATIVE_SETTINGS
    sample(PAD_LEFT | PAD_RIGHT, 0, 0, 0);
    CHECK(event_count == 0);
    sample(PAD_RIGHT, 0, -67, 0);
    CHECK(event_count == 1);
    check_event(0, LEFT, 1, -6700);
    sample(0, PAD_RIGHT, 0, 0);
#endif
    sample(PAD_A, 0, 0, 0);
    CHECK(event_count == 3);
    check_event(0, 1, 11, 0);
    sample(0, PAD_A, 0, 0);
    return 0;
}
