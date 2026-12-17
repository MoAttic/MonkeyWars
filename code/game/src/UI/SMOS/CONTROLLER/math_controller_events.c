#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/CALLBACK.H"
#include "MATH/INPUT_EVENT.H"
#include "MATH/MENU.H"
#include "MATH/math_controller_events.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RESMGR/resmgr_string_memory.H"
#if RAGE_NATIVE_SETTINGS
#include "ui/n64c_screens.h"
#endif

extern s32 Smos_GetControlRepeatLimit(void);
extern s32 GetMenuScreenOwner(void);

/* Turns one control event into manager events. Controls 4..7 and 11..12 first send their own event on a
 * press (controls 4..7 send it twice with amount 10000 when the control was not already held); then every control
 * sends event 10 (first press only) and 9 on a press, or 11 on a release. The per-device held-flag bit for the
 * control is set on a press and cleared otherwise. A control of -1 is ignored. */
static inline s32 ControllerButtonIsHeld(s16 device, s16 control) {
    s32 index = control / 8;
    s32 bit = 1 << (control - index * 8);
#if __SIZEOF_POINTER__ > 4
    return (s8)GUEST_GET(g_controllerEventState, Callback *)->flags[index + device * 4] & bit;
#else
#line 22
    return (s8)g_controllerEventState->flags[index + device * 4] & bit;
#endif
}

static inline void ControllerButtonSetHeld(s16 device, s16 control, s16 pressed) {
    s32 index = control / 8;
    s32 bit = 1 << (control - index * 8);
    if (pressed == 1) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_controllerEventState, Callback *)->flags[index + device * 4] |= bit;
#else
#line 29
        g_controllerEventState->flags[index + device * 4] |= bit;
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_controllerEventState, Callback *)->flags[index + device * 4] &= ~bit;
#else
#line 31
        g_controllerEventState->flags[index + device * 4] &= ~bit;
#endif
    }
}

void DispatchControllerButtonEvent(input_event *event) {
    s32 manager;
    s32 source;
    s32 control;
    s16 pressed;

    manager = GetMenuScreenOwner();
    source = ((u16)event->source << 16) | (u16)event->device;
    control = event->control;
    pressed = event->pressed == 1;
    if (control == -1) {
        return;
    }
    switch (control) {
    case 11:
        if (pressed && !ControllerButtonIsHeld((u16)event->device, control)) Menu_RouteElementEvent(manager, 1, source, control, 0);
        break;
    case 12:
        if (pressed && !ControllerButtonIsHeld((u16)event->device, control)) Menu_RouteElementEvent(manager, 2, source, control, 0);
        break;
    case 4:
        if (pressed) {
            if (!ControllerButtonIsHeld((u16)event->device, control)) Menu_RouteElementEvent(manager, 5, source, 1, 10000);
            Menu_RouteElementEvent(manager, 5, source, 0, 10000);
        }
        break;
    case 5:
        if (pressed) {
            if (!ControllerButtonIsHeld((u16)event->device, control)) Menu_RouteElementEvent(manager, 6, source, 1, 10000);
            Menu_RouteElementEvent(manager, 6, source, 0, 10000);
        }
        break;
    case 6:
        if (pressed) {
            if (!ControllerButtonIsHeld((u16)event->device, control)) Menu_RouteElementEvent(manager, 7, source, 1, 10000);
            Menu_RouteElementEvent(manager, 7, source, 0, 10000);
        }
        break;
    case 7:
        if (pressed) {
            if (!ControllerButtonIsHeld((u16)event->device, control)) Menu_RouteElementEvent(manager, 8, source, 1, 10000);
            Menu_RouteElementEvent(manager, 8, source, 0, 10000);
        }
        break;
    }
    if (pressed == 1) {
        if (!ControllerButtonIsHeld((u16)event->device, control)) {
            Menu_RouteElementEvent(manager, 10, source, control, 0);
        }
        Menu_RouteElementEvent(manager, 9, source, control, 0);
    } else {
        Menu_RouteElementEvent(manager, 11, source, control, 0);
    }
    ControllerButtonSetHeld((u16)event->device, control, pressed);
}

static inline ControllerAxisState *Controller_FindAxisState(s32 device, s16 control) {
#if __SIZEOF_POINTER__ > 4
    return &GUEST_GET(g_controllerEventState, Callback *)->axes[device][control];
#else
#line 92
    return &g_controllerEventState->axes[device][control];
#endif
}

void DispatchControllerAxisEvents(input_event *event) {
    s32 id, threshold, yValue, xValue, yCode, xCode, yCross, xCross;
    s16 dimensions;
    s32 device;
    u32 range;
    s32 hasZ;
    u16 sourceId;
    ControllerAxisState *state;
    sourceId = event->source;
    device = event->device;
    dimensions = (u16)event->kind;
    id = ((u32)sourceId << 16) | (u16)device;
    threshold = Smos_GetControlRepeatLimit();
    yValue = 0;
    xValue = 0;
    range = (u16)(dimensions - 3);
    hasZ = (s16)dimensions == 4;
    state = Controller_FindAxisState(device, event->control - 352);
    state->oldX = state->x;
    if (range < 2) state->oldY = state->y;
    if (hasZ) state->oldZ = state->z;
    state->x = event->x;
    if (range < 2) state->y = event->y;
    if (hasZ) state->z = event->z;
    yCode = 0; xCode = 0; yCross = 0; xCross = 0;
    if (state->y > state->oldY) {
        if (state->oldY < threshold) yCross = threshold < state->y;
        yCode = 5; yValue = state->y;
    } else if (state->y < state->oldY) {
        if (-threshold < state->oldY && state->y < -threshold) yCross = 1;
        yCode = 6; yValue = state->y;
    }
    if (state->x > state->oldX) {
        if (state->oldX < threshold && threshold < state->x) xCross = 1;
        xCode = 8; xValue = state->x;
    } else if (state->x < state->oldX) {
        if (-threshold < state->oldX && state->x < -threshold) xCross = 1;
        xCode = 7; xValue = state->x;
    }
    if (yCode != 0) Menu_RouteElementEvent(GetMenuScreenOwner(), yCode, id, yCross, yValue);
    if (xCode != 0) Menu_RouteElementEvent(GetMenuScreenOwner(), xCode, id, xCross, xValue);
    state->oldX = state->x;
    state->oldY = state->y;
}







void Controller_DispatchControllerEvent(input_event *event) {

    s32 source;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(GUEST_GET(g_controllerEventState, Callback *)->callback)!= 0 && GUEST_GET_CB(GUEST_GET(g_controllerEventState, Callback *)->callback, s32 (*)(void))() == 1) {
#else
#line 150
    if (g_controllerEventState->callback != 0 && g_controllerEventState->callback() == 1) {
#endif
#line 151
        return;
    }

    switch (event->kind) {
    case 0:
        source = ((u16)event->source << 16) | (u16)event->device;
        Menu_RouteElementEvent(GetMenuScreenOwner(), 17, source, event->pressed, event->control);
        break;
    case 1:
        if (event->source == 4) {
            event->source = 3;
            DispatchControllerButtonEvent(event);
        }
        break;
    case 2:
    case 3:
    case 4:
        if (event->source == 4) {
            event->source = 3;
            DispatchControllerAxisEvents(event);
        }
        break;
    }
}

/**
 * Dispatch the first controller-button edge since the previous sample.
 *
 * @name CInput__DispatchButtonEdges
 * @param controllerProfile Per-controller input context. Offset 0x04 is the controller
 *             port identifier carried by emitted events; 0xB0 and 0xAC are
 *             the current and previous button bitfields; 0xC4 and 0xC5 are
 *             the current analog-stick X and Y samples.
 *
 * The analog-stick sample is posted first through Controller_SendControllerStickEvent. If the
 * digital button bitfields differ, the masks are then tested in priority
 * order. The first 0-to-1 transition calls Controller_SendControllerButtonEvent(port, event, 1) for
 * a press, while the first 1-to-0 transition calls it with 0 for a release;
 * the function returns after dispatching that one digital edge.
 *
 * Button event map: Start 0x1000 -> 13; A 0x8000 -> 11; B 0x4000 -> 12;
 * L 0x0020 -> 9; R 0x0010 -> 8; Z 0x2000 -> 10; D-Up 0x0800 -> 4;
 * D-Left 0x0200 -> 6; D-Right 0x0100 -> 7; D-Down 0x0400 -> 5;
 * C-Up 0x0008 -> 0; C-Left 0x0002 -> 2; C-Right 0x0001 -> 3;
 * C-Down 0x0004 -> 1.
 *
 * Game role: Converts raw controller state into the press/release events used
 * by firing, jumping, weapon switching, menu navigation, and pausing.
 */
void Controller_DispatchControllerProfileChanges(char *controllerProfile) {
    s32 current;
    s32 previous;
    current = ((struct ControllerProfile *)(controllerProfile))->buttons;
    previous = ((struct ControllerProfile *)(controllerProfile))->previousButtons;
#if RAGE_NATIVE_SETTINGS
    const struct ControllerProfile *profile = (const struct ControllerProfile *)controllerProfile;
    s32 stickX = profile->stickX;
    s32 stickY = profile->stickY;
    enum { FULL_STICK = 80 };
    enum { DPAD_UP = 0x0800, DPAD_DOWN = 0x0400, DPAD_LEFT = 0x0200, DPAD_RIGHT = 0x0100 };
    const N64cScreen *screen = n64c_screen_find(GetMenuScreenOwner());
    if (screen != 0 && (screen->needs & N64C_NEEDS_DPAD_STICK)) {
        const s32 directions = DPAD_LEFT | DPAD_RIGHT | DPAD_UP | DPAD_DOWN;
        /* Feed the picker through its stick path while keeping menu taps in the existing button latch. */
        if (stickX == 0)
            stickX = FULL_STICK * (((current & DPAD_RIGHT) != 0) - ((current & DPAD_LEFT) != 0));
        if (stickY == 0)
            stickY = FULL_STICK * (((current & DPAD_UP) != 0) - ((current & DPAD_DOWN) != 0));
        current &= ~directions;
        previous &= ~directions;
    }
    Controller_SendControllerStickEvent(profile->port, stickX, stickY);
#else
#line 205
    Controller_SendControllerStickEvent(((struct ControllerProfile *)(controllerProfile))->port, ((struct ControllerProfile *)(controllerProfile))->stickX,
                  ((struct ControllerProfile *)(controllerProfile))->stickY);
#endif
#line 207
    if (current == previous) {
        return;
    }
    if (!(current & (0x1000))) goto release_start; if (previous & (0x1000)) goto select_start; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (13), 1); return; release_start: if (!(previous & (0x1000))) goto next_start; select_start: if (current & (0x1000)) goto next_start; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (13), 0); return; next_start: /* Start */
    if (!(current & (0x8000))) goto release_a; if (previous & (0x8000)) goto select_a; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (11), 1); return; release_a: if (!(previous & (0x8000))) goto next_a; select_a: if (current & (0x8000)) goto next_a; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (11), 0); return; next_a: /* A */
    if (!(current & (0x4000))) goto release_b; if (previous & (0x4000)) goto select_b; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (12), 1); return; release_b: if (!(previous & (0x4000))) goto next_b; select_b: if (current & (0x4000)) goto next_b; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (12), 0); return; next_b: /* B */
    if (!(current & (0x20))) goto release_l; if (previous & (0x20)) goto select_l; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (9), 1); return; release_l: if (!(previous & (0x20))) goto next_l; select_l: if (current & (0x20)) goto next_l; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (9), 0); return; next_l: /* L */
    if (!(current & (0x10))) goto release_r; if (previous & (0x10)) goto select_r; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (8), 1); return; release_r: if (!(previous & (0x10))) goto next_r; select_r: if (current & (0x10)) goto next_r; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (8), 0); return; next_r: /* R */
    if (!(current & (0x2000))) goto release_z; if (previous & (0x2000)) goto select_z; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (10), 1); return; release_z: if (!(previous & (0x2000))) goto next_z; select_z: if (current & (0x2000)) goto next_z; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (10), 0); return; next_z: /* Z */
    if (!(current & (0x800))) goto release_d_up; if (previous & (0x800)) goto select_d_up; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (4), 1); return; release_d_up: if (!(previous & (0x800))) goto next_d_up; select_d_up: if (current & (0x800)) goto next_d_up; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (4), 0); return; next_d_up: /* D-Up */
    if (!(current & (0x200))) goto release_d_left; if (previous & (0x200)) goto select_d_left; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (6), 1); return; release_d_left: if (!(previous & (0x200))) goto next_d_left; select_d_left: if (current & (0x200)) goto next_d_left; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (6), 0); return; next_d_left: /* D-Left */
    if (!(current & (0x100))) goto release_d_right; if (previous & (0x100)) goto select_d_right; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (7), 1); return; release_d_right: if (!(previous & (0x100))) goto next_d_right; select_d_right: if (current & (0x100)) goto next_d_right; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (7), 0); return; next_d_right: /* D-Right */
    if (!(current & (0x400))) goto release_d_down; if (previous & (0x400)) goto select_d_down; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (5), 1); return; release_d_down: if (!(previous & (0x400))) goto next_d_down; select_d_down: if (current & (0x400)) goto next_d_down; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (5), 0); return; next_d_down: /* D-Down */
    if (!(current & (8))) goto release_c_up; if (previous & (8)) goto select_c_up; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (0), 1); return; release_c_up: if (!(previous & (8))) goto next_c_up; select_c_up: if (current & (8)) goto next_c_up; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (0), 0); return; next_c_up: /* C-Up */
    if (!(current & (2))) goto release_c_left; if (previous & (2)) goto select_c_left; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (2), 1); return; release_c_left: if (!(previous & (2))) goto next_c_left; select_c_left: if (current & (2)) goto next_c_left; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (2), 0); return; next_c_left: /* C-Left */
    if (!(current & (1))) goto release_c_right; if (previous & (1)) goto select_c_right; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (3), 1); return; release_c_right: if (!(previous & (1))) goto next_c_right; select_c_right: if (current & (1)) goto next_c_right; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (3), 0); return; next_c_right: /* C-Right */
    if (!(current & (4))) goto release_c_down; if (previous & (4)) goto select_c_down; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (1), 1); return; release_c_down: if (!(previous & (4))) goto next_c_down; select_c_down: if (current & (4)) goto next_c_down; Controller_SendControllerButtonEvent(((struct ControllerProfile *)(controllerProfile))->port, (1), 0); return; next_c_down: /* C-Down */
}

void Controller_SetControllerEventFilter(s32 (*filter)(void)) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(GUEST_GET(g_controllerEventState, Callback *)->callback, filter);
#else
#line 227
    g_controllerEventState->callback = filter;
#endif
#line 228
}

void Controller_ClearControllerFlags(void) {
    s32 idx;
    s32 i;
    s32 j;
    Callback *context;

    j = 0;
    do {
        i = 0;
        do {
            idx = i + j * 4;
            i += 1;
#if __SIZEOF_POINTER__ > 4
            context = GUEST_GET(g_controllerEventState, Callback *);
#else
#line 242
            context = g_controllerEventState;
#endif
            context->flags[idx] = 0;
        } while (i < 4);
        j += 1;
    } while (j < 16);
}

/** Store a word through the global pointer at g_controllerEventState. */


extern void *Cache_AllocateMemory(s32 size);



void Controller_AllocateControllerContext(void) {
    Callback *callback;
    callback = Cache_AllocateMemory(3140);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_controllerEventState, callback);
#else
#line 259
    g_controllerEventState = callback;
#endif
    XPlus_FillBytes(callback, 0, 3140);
}

void Controller_FreeControllerContext(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_controllerEventState, Callback *));
#else
#line 264
    Cache_FreeMemory(g_controllerEventState);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_controllerEventState, 0);
#else
#line 265
    g_controllerEventState = 0;
#endif
}

void Controller_SendControllerButtonEvent(s16 device, s16 control, s32 pressed) {
    input_event m;

    m.source = 4;
    m.device = device;
    m.kind = 1;
    m.control = control;
    m.reserved08 = 0;
    m.pressed = pressed != 0;
    m.x = 0;
    m.y = 0;
    m.z = 0;
    Controller_DispatchControllerEvent(&m);
}

void Controller_SendControllerStickEvent(s16 device, s32 stickX, s32 stickY) {
    input_event m;

    m.source = 4;
    m.kind = 3;
    m.control = 354;
    m.x = stickX * 100;
    m.device = device;
    m.reserved08 = 0;
    m.pressed = 0;
    m.y = stickY * 100;
    m.z = 0;
    Controller_DispatchControllerEvent(&m);
}



#if !(defined(VERSION_EU) || defined(VERSION_US))
/* class: switch jump table (9 entries: 5 monotonic cases + 3 shared default + 2 early cases)
 * semantic proposal: k_controllerButtonDispatchJumpTable
 * member=rodata/DispatchControllerButtonEvent/800CA820 rom=0xC6290(de)+36B rom=0xC6570(eu-x)+36B rom=0xCB420(us-rev1)+36B vram=0x800CA820 sect=rodata seg=span_C76B0 status=open symbol=k_controllerButtonDispatchJumpTable_de(legacy-src)
 * cart rows: de 0xC6290->0xC62B4 = 36 B; eu-x 0xC6570->0xC6594 = 36 B; us-rev1 0xCB420->0xCB444 = 36 B. eu/us hold no row; parent withholds. Branch targets lie inside landed sibling funcs 0x80299EF8..0x8029A1F4 (de), 0x8029A048..0x8029A344 (eu-x), 0x8029AEF8..0x8029B1F4 (us-rev1). Values verbatim from src/rodata.DispatchControllerButtonEvent.800CA820.c with VERSION_US_REV -> VERSION_US_REV1 fixed. */
#endif

#if defined(VERSION_DE)
unsigned int k_MathControllerEventsEncodedWords[3] = {
    0x00000000, 0x3FF00000, 0x00000000,
};
#endif
