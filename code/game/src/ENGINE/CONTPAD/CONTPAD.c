#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT5F14.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/AIPROFILE.H"
#include "FX/EXTERNS.H"
#include "FX/CONTROLLER_INPUT.H"
#include "stddef.h"
#include "COMMON/PAKQUEUESTATE.H"
#include "CONTPAD/CONTPAD.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/VECTOR4F.H"
#include "MENU/TEAMMENU.H"
#include "input/native_look.h"
#include "input/native_look_host.h"
#include "n64c_weapon_select.h"
#include "PORT/MOUSE_LOOK.H"
#include <math.h>

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon);
extern s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId);
extern s32 Weaponai_NextAvailableWeapon(void *player);
extern s32 Playerai_IsRoundEndState(void *player);
extern s32 Cinema_IsSequenceActive(void);
extern int mwui_control_scheme(void);
extern unsigned UI_MenuCurrent(void);

static int apply_native_control_scheme(AiProfile *profile, int port) {
    if (port < 0) return 0;
    if (mwui_control_scheme() >= 0) {
        /* Native builds keep every player in Modern (scheme 2, BIND_PC) with N64 look-spring and button-remap off so
           Player Options (Game Bindings + Input Devices) owns all controls cleanly. */
        profile->controlMode = 2;
        profile->pitchMode = 0;
        profile->remap = 0;
        native_look_scheme(port, 2);
    } else {
        native_look_scheme(port, profile->controlMode);
    }
    return 1;
}

static int weapon_is_selectable(Shared_ActorView *actor, int weapon) {
    if (!Playerai_PlayerHasAmmoForWeapon(actor, weapon)) return 0;
    if (weapon >= 18 && Playerai_GetWeaponAmmo(actor, weapon) <= 0) return 0;
    return 1;
}

/* The game's weapon selector walks the primary categories 1 through 7
   and uses the first weapon in each category. Walk that same order in reverse. */
static s16 previous_available_weapon(Shared_ActorView *player) {
    enum { FIRST_CATEGORY = 1, CATEGORY_COUNT = 7 };
    const s16 current = player->selectedAction;
    const int slots = sizeof player->actions / sizeof player->actions[0];
    if ((unsigned)current >= (unsigned)slots) return current;
    const int selected = player->actions[current].category;
    const int anchor = selected >= FIRST_CATEGORY && selected <= CATEGORY_COUNT ? selected : FIRST_CATEGORY;
    int step;
    for (step = 1; step < CATEGORY_COUNT + (selected != anchor); ++step) {
        const int category = FIRST_CATEGORY + (anchor - FIRST_CATEGORY + CATEGORY_COUNT - step) % CATEGORY_COUNT;
        int slot;
        for (slot = 0; slot < slots && player->actions[slot].category != category; ++slot) {}
        if (slot < slots && weapon_is_selectable(player, slot)) return slot;
    }
    return current;
}

typedef struct {
    int count;
    s16 weapon[N64C_WEAPON_TYPES];
} WeaponInventory;

typedef struct {
    const Player *owner;
    unsigned serial;
    int tracking, blocked, open, target;
    float mouseX, mouseY;
} WeaponGesture;

static WeaponGesture weaponGesture[N64C_WEAPON_PORTS];

static CBarrel *player_weapon_barrel(Player *player) {
    return (CBarrel *)(void *)&((SharedPlayer *)player)->views5E8.view938_162.weaponWheel;
}

int ContPad_NativeWeaponWheelHeld(const void *player) {
    int port;
    for (port = 0; port < N64C_WEAPON_PORTS; ++port)
        if (weaponGesture[port].owner == (const Player *)player && weaponGesture[port].open) return 1;
    return 0;
}

static WeaponInventory available_weapons(Shared_ActorView *actor) {
    WeaponInventory inventory = {0};
    int weapon;
    /* The original barrel stores a holding flag and an ordered slot per weapon.
       Insert by slot and keep weapon ID order within a shared slot. */
    for (weapon = 0; weapon < N64C_WEAPON_TYPES; ++weapon) {
        const Shared_ActionSlot action = actor->actions[weapon];
        int at;
        /* The game falls back to weapon zero when the barrel has no melee entry. */
        if ((weapon && (!action.kind || action.category < 0)) || !weapon_is_selectable(actor, weapon)) continue;
        for (at = inventory.count; at > 0 && inventory.weapon[at - 1] != 0 &&
             actor->actions[inventory.weapon[at - 1]].category > action.category; --at)
            inventory.weapon[at] = inventory.weapon[at - 1];
        inventory.weapon[at] = weapon;
        ++inventory.count;
    }
    return inventory;
}

static int weapon_index(const WeaponInventory *inventory, int weapon) {
    int index;
    for (index = 0; index < inventory->count; ++index)
        if (weapon == inventory->weapon[index]) return index;
    return -1;
}

static int cycle_weapon(const WeaponInventory *inventory, int current, int step) {
    const int index = weapon_index(inventory, current);
    if (!inventory->count) return current;
    if (index < 0) return inventory->weapon[step > 0 ? 0 : inventory->count - 1];
    return inventory->weapon[(index + step + inventory->count) % inventory->count];
}

static void open_native_wheel(WeaponGesture *gesture, CBarrel *barrel, Player *player, int current) {
    Shared_ActorView *actor = (Shared_ActorView *)player;
    barrel->m_DisplaySlot = -1;
    barrel->m_Time = 0.0f;
    TeamSelect_InitWeaponChoices(barrel, 1, (TeamWeaponPlayer *)player);
    barrel->m_Mode = 1;
    if (barrel->m_Selected < 0 && (unsigned)current < N64C_WEAPON_TYPES) {
        const int currentSlot = actor->actions[current].category;
        if ((unsigned)currentSlot < 8 && barrel->m_WeaponList[currentSlot].m_Weapon >= 0)
            barrel->m_Selected = currentSlot;
    }
    barrel->m_WheelIndexLastFrame = barrel->m_Selected;
    gesture->open = 1;
    gesture->target = (unsigned)barrel->m_Selected < 8 ? barrel->m_WeaponList[barrel->m_Selected].m_Weapon : current;
}

static void close_native_wheel(CBarrel *barrel) {
    if (barrel->m_Mode == 1 || barrel->m_Mode == 2) {
        barrel->m_Mode = 3;
        barrel->m_DisplaySlot = -1;
        barrel->m_Selected = -1;
    }
}

/* Native CBarrel slots sit clockwise from twelve o'clock at slot->m_Rot radians. */
static void aim_native_wheel(WeaponGesture *gesture, CBarrel *barrel, N64cWeaponInput input) {
    float x = input.stick_x, y = input.stick_y;
    const int stickActive = x * x + y * y >= N64C_WHEEL_STICK_DEAD * N64C_WHEEL_STICK_DEAD;
    const int mouseMoved = input.mouse_x != 0.0f || input.mouse_y != 0.0f;
    if (stickActive && !mouseMoved) {
        gesture->mouseX = 0.0f;
        gesture->mouseY = 0.0f;
    }
    gesture->mouseX += input.mouse_x;
    gesture->mouseY += input.mouse_y;
    const float distance = hypotf(gesture->mouseX, gesture->mouseY);
    if (distance > N64C_WHEEL_MOUSE_RADIUS) {
        gesture->mouseX *= N64C_WHEEL_MOUSE_RADIUS / distance;
        gesture->mouseY *= N64C_WHEEL_MOUSE_RADIUS / distance;
    }
    if (distance >= N64C_WHEEL_MOUSE_DEAD) {
        x = gesture->mouseX;
        y = gesture->mouseY;
    } else if (!stickActive) {
        return;
    }
    const float length = hypotf(x, y);
    if (length <= 0.0f) return;
    const float dx = x / length, dy = y / length;
    int bestSlot = -1;
    float bestDot = -2.0f;
    int i;
    for (i = 0; i < 8; ++i) {
        const CBarrelWeapon *slot = &barrel->m_WeaponList[i];
        if (slot->m_Weapon < 0 || slot->m_Weapon >= N64C_WEAPON_TYPES || !slot->m_bEnabled) continue;
        const float dot = dx * sinf(slot->m_Rot) - dy * cosf(slot->m_Rot);
        if (dot > bestDot) {
            bestDot = dot;
            bestSlot = i;
        }
    }
    if (bestSlot >= 0) {
        barrel->m_Selected = bestSlot;
        barrel->m_WheelIndexLastFrame = bestSlot;
        gesture->target = barrel->m_WeaponList[bestSlot].m_Weapon;
    }
}

static int update_weapon_gesture(Player *player, int port, N64cWeaponInput input, int cycle) {
    Shared_ActorView *actor = (Shared_ActorView *)player;
    CBarrel *barrel = player_weapon_barrel(player);
    WeaponGesture *gesture = &weaponGesture[port];
    if (gesture->owner != player || gesture->serial != input.serial) {
        if (gesture->open && gesture->owner == player) close_native_wheel(barrel);
        *gesture = (WeaponGesture){.owner = player, .serial = input.serial, .target = -1,
                                   .blocked = input.held && !input.pressed};
    }
    if (!input.active || player->locked || actor->health <= 0 || actor->state == 17 || actor->state == 18 ||
        Playerai_IsRoundEndState(player) ||
        Cinema_IsSequenceActive()) {
        if (gesture->open) close_native_wheel(barrel);
        *gesture = (WeaponGesture){.owner = player, .serial = input.serial, .target = -1, .blocked = input.held};
        return 0;
    }
    if (!input.held) gesture->blocked = 0;
    if (!input.direct && !cycle && !input.pressed && !input.held && !gesture->tracking) return 0;

    const WeaponInventory inventory = available_weapons(actor);
    const int current = actor->selectedAction;
    /* Cycling walks on from a switch still pending (selectedAction only changes once the weapon state machine reaches
       its idle switch), so repeated taps advance instead of recomputing one target. Feel quirk kept: the wheel and the
       equipped-weapon highlight still anchor on selectedAction. N64 control modes never reach here: native builds
       force Modern, so the N64 button remap that moved NEXT and PREVIOUS is gone. */
    const int pending = actor->nextWeapon;
    const int anchor = pending != current && weapon_index(&inventory, pending) >= 0 ? pending : current;
    if (input.direct || cycle) {
        if (input.direct) {
            if ((unsigned)(input.direct - 1) < (unsigned)inventory.count)
                actor->nextWeapon = inventory.weapon[input.direct - 1];
        } else {
            actor->nextWeapon = cycle_weapon(&inventory, anchor, cycle);
        }
        if (gesture->open) close_native_wheel(barrel);
        gesture->blocked = input.held;
        gesture->tracking = gesture->open = 0;
    } else if (!gesture->blocked && (input.held || input.pressed || gesture->tracking)) {
        if (!gesture->tracking) {
            gesture->tracking = 1;
            gesture->target = -1;
            gesture->mouseX = gesture->mouseY = 0.0f;
        }
        if (input.held) {
            if (!gesture->open) open_native_wheel(gesture, barrel, player, current);
            aim_native_wheel(gesture, barrel, input);
        } else {
            if (!input.cancel && gesture->open && gesture->target >= 0 && gesture->target != current &&
                weapon_is_selectable(actor, gesture->target))
                actor->nextWeapon = gesture->target;
            if (gesture->open) close_native_wheel(barrel);
            gesture->tracking = gesture->open = 0;
        }
    }
    return input.held;
}

static int apply_modern_actions(Player *player, ControllerInput *input, int port) {
    enum { ITEM_MENU_BUTTON = 0x0020, NEXT_WEAPON = 0x0100, PREVIOUS_WEAPON = 0x0200 };
    Shared_ActorView *weapons = (Shared_ActorView *)player;
    const u8 itemMenuState = *(const u8 *)&((const SharedPlayer *)player)->views5E8.viewD40_165.toggleMenu;
    const int itemMenuActive = (input->buttons & ITEM_MENU_BUTTON) != 0 || itemMenuState != 0;
    const N64cWeaponInput weaponInput = n64c_weapon_input_take(port);
    const int cycle = itemMenuActive ? 0 : (input->pressedButtons & PREVIOUS_WEAPON ? -1 : (input->pressedButtons & NEXT_WEAPON ? 1 : 0));
    const int selecting = update_weapon_gesture(player, port, weaponInput, cycle);
    if (!itemMenuActive && !weaponInput.active && !player->locked && weapons->health > 0 &&
        (unsigned)weapons->selectedAction < sizeof weapons->actions / sizeof weapons->actions[0]) {
        if (cycle < 0)
            weapons->nextWeapon = previous_available_weapon(weapons);
        else if (cycle > 0)
            weapons->nextWeapon = Weaponai_NextAvailableWeapon(weapons);
    }
    if (!itemMenuActive) {
        const unsigned consumed = NEXT_WEAPON | PREVIOUS_WEAPON;
        input->buttons &= ~consumed;
        input->pressedButtons &= ~consumed;
        input->history[0] &= ~consumed;
        input->history[1] &= ~consumed;
        input->buttonState &= ~consumed;
    }
    return selecting;
}

extern void ContPad_ClearControllerInput(void *object);

/* 802631D0.CPP */
/* Builds the player's analog input from its controller: remaps the buttons through g_controllerButtonRemap when the
   profile asks for it (control modes 0 and 1), turns stick and C buttons into turn, pitch, strafe and
   forward for the profile's control mode (pitch steps scale with the profile sensitivity, the frame time
   g_frameElapsedTime and the player's 0x7EC damping; mode 1 recentres the pitch through Graphu64_DecayToZero while
   moving), then writes the cubic-shaped turn and strafe and the pitch and forward copies.
   The ROM keeps two pieces of dead source: a first per-mode table choice that the reset to NULL
   overrides, and a pitch-mode test whose two arms are the same. gcc deletes the dead stores and the
   merged branches, but their tests still load controlMode once more and keep the profile live
   in a saved register across Graphu64_DecayToZero. */
void ContPad_BuildControllerState(ControllerInput *input, Player *player) {
    AiProfile *profile;
    f32 forward;
    f32 sensitivity;
    f32 pitchStep;
    f32 pitch;
    f32 strafeSquared;
    f32 turnSquared;
    f32 strafe;
    f32 turn;
    f32 recenterStep;
    f32 pitchLimit;
    f32 nextPitch;
    f32 shapedStrafe;
    ButtonRemap *remap;
    s32 sourceButtons;
    s32 mappedButtons;
    s32 strafeButtons;
    s32 forwardButtons;
    s32 moveButtons;
    s32 pitchButtons;
    s8 stickY;
    s8 controlMode;
    struct ControllerProfile *controller;

#if __SIZEOF_POINTER__ > 4
    profile = GUEST_GET(player->profile, AiProfile *);
#else
#line 50
    profile = player->profile;
#endif
#line 51
    sensitivity = 1.0f - (player->state7EC * 0.99f);
#if __SIZEOF_POINTER__ > 4
    controller = GUEST_GET(input->controller, struct ControllerProfile *);
#else
#line 52
    controller = input->controller;
#endif
#line 53
    const int nativePort = Port_LocalControllerPort(controller);
    if (apply_native_control_scheme(profile, nativePort) && UI_MenuCurrent()) {
        /* The menu shares the raw pad. Keep input neutral while preserving
         * the controller and current pitch. */
        *input = (ControllerInput){.pitch = input->pitch, .shapedPitch = input->pitch};
        GUEST_SET(input->controller, controller);
        return;
    }
    pitchStep = (f32)profile->sensitivity * 0.0078125f - 1.0f;
    pitchStep = pitchStep * 0.75f + 1.0f;
    pitchStep *= g_frameElapsedTime * (sensitivity * 0.1f);
    switch (profile->controlMode) {
    case 0:
        remap = g_controllerButtonRemap;
        break;
    case 1:
        remap = g_controllerButtonRemap;
        break;
    }
    remap = NULL;
    if (profile->controlMode < 2) {
        if (profile->controlMode >= 0 && profile->remap == 1) {
            remap = g_controllerButtonRemap;
        }
    }
    if (remap != NULL) {
        input->buttons = 0;
        input->pressedButtons = 0;
        input->history[0] = 0;
        input->history[1] = 0;
        input->buttonState = 0;
        if (remap->source != 0) {
            do {
                sourceButtons = remap->source;
                mappedButtons = remap->mapped;
                if (controller->buttons & sourceButtons) {
                    input->buttons |= mappedButtons;
                }
                if (controller->pressedButtons & sourceButtons) {
                    input->pressedButtons |= mappedButtons;
                }
                if (controller->history[0] & sourceButtons) {
                    input->history[0] |= mappedButtons;
                }
                if (controller->history[1] & sourceButtons) {
                    input->history[1] |= mappedButtons;
                }
                remap++;
                if (controller->buttonState & sourceButtons) {
                    input->buttonState |= mappedButtons;
                }
            } while (remap->source != 0);
        }
    } else {
        input->buttons = controller->buttons;
        input->pressedButtons = controller->pressedButtons;
        input->history[0] = controller->history[0];
        input->history[1] = controller->history[1];
        input->buttonState = controller->buttonState;
    }
    controlMode = profile->controlMode;
    switch (controlMode) {
    case 0:
        strafeButtons = input->buttons;
        if (strafeButtons & 1) {
            input->strafe = 1.0f;
        } else if (strafeButtons & 2) {
            input->strafe = -1.0f;
        } else {
            input->strafe = 0.0f;
        }
        forwardButtons = input->buttons;
        input->turn = controller->previousStickX * 0.0125f;
        if (forwardButtons & 8) {
            input->forward = 1.0f;
        } else if (forwardButtons & 4) {
            input->forward = -1.0f;
        } else {
            input->forward = 0.0f;
        }
        if (profile->pitchMode != 0) {
            input->pitch = controller->previousStickY * 0.0125f;
        } else if (player->locked == 0) {
            stickY = controller->previousStickY;
            if (stickY != 0) {
                input->pitch += pitchStep * 0.0125f * stickY;
            }
            pitch = input->pitch;
            if (1.0f < pitch) {
                input->pitch = 1.0f;
            } else if (pitch < -1.0f) {
                input->pitch = -1.0f;
            }
        }
        break;
    case 1:
        moveButtons = input->buttons;
        input->turn = controller->previousStickX * 0.0125f;
        if (moveButtons & 1) {
            input->strafe = 1.0f;
        } else if (moveButtons & 2) {
            input->strafe = -1.0f;
        } else {
            input->strafe = 0.0f;
        }
        if (player->locked == 0) {
            input->forward = controller->previousStickY * 0.0125f;
        } else {
            input->forward = 0.0f;
        }
        pitchButtons = input->buttons;
        if (!(pitchButtons & 0x10)) {
            if (pitchButtons & 8) {
                nextPitch = input->pitch + pitchStep * 0.75f;
                pitchLimit = 1.0f;
                if (pitchLimit < nextPitch) {
                    nextPitch = pitchLimit;
                }
                input->pitch = nextPitch;
            } else if (pitchButtons & 4) {
                nextPitch = input->pitch - pitchStep * 0.75f;
                pitchLimit = -1.0f;
                if (nextPitch < pitchLimit) {
                    nextPitch = pitchLimit;
                }
                input->pitch = nextPitch;
            } else if (profile->pitchMode != 0) {
                forward = input->forward;
                if (forward != 0.0f && player->state7E8 == 0) {
                    recenterStep = forward * (sensitivity * 0.1f);
                    if (recenterStep < 0.0f) {
                        recenterStep = -recenterStep;
                    }
                    input->pitch = Graphu64_DecayToZero(input->pitch, recenterStep);
                }
            }
        }
        break;
    case 2: {
        s32 buttons = input->buttons;

        const int selectingWeapon = nativePort >= 0 && apply_modern_actions(player, input, nativePort);
        /* C directions are look actions in PC, including for held and edge readers. */
        input->buttons &= ~0xF;
        input->pressedButtons &= ~0xF;
        input->history[0] &= ~0xF;
        input->history[1] &= ~0xF;
        input->buttonState &= ~0xF;
        input->forward = 0.0f;
        input->strafe = 0.0f;
        input->turn = 0.0f;
        if (nativePort >= 0) {
            const NativeModernInput modern = native_modern_input_read(nativePort);
            if (!player->locked) {
                /* Recorded pads still supply the cartridge stick bytes. */
                input->forward = modern.has_sample ? modern.move.y : controller->previousStickY * 0.0125f;
                input->strafe = modern.has_sample ? modern.move.x : controller->previousStickX * 0.0125f;
                if (!selectingWeapon && !(0.0f < player->cooldown)) {
                    const double mouse_gain = NATIVE_LOOK_MOUSE_DEGREES_PER_UNIT * NATIVE_LOOK_RAD_PER_DEGREE;
                    const double stick_step = NATIVE_LOOK_STICK_DEGREES_PER_CLOCK_UNIT * NATIVE_LOOK_RAD_PER_DEGREE * g_frameElapsedTime;
                    const double digital_x = NATIVE_LOOK_DIGITAL_LEVEL * (((buttons & 1) != 0) - ((buttons & 2) != 0));
                    const double digital_y = NATIVE_LOOK_DIGITAL_LEVEL * (((buttons & 4) != 0) - ((buttons & 8) != 0));
                    native_look_stage(nativePort, (NativeMouseLook){
                        modern.mouse.x * mouse_gain + (modern.aim.x + digital_x) * stick_step,
                        -modern.mouse.y * mouse_gain + (modern.aim.y + digital_y) * stick_step,
                    });
                } else {
                    native_look_defer_mouse(nativePort, modern.mouse);
                }
            }
            input->shapedStrafe = input->strafe;
            input->shapedForward = input->forward;
            input->shapedTurn = 0.0f;
            input->pitch = input->shapedPitch = player->pitch;
            return;
        }
        if (player->locked == 0) {
            /* Synthetic controllers still use their game-authored input path. */
            f32 horizontal = (f32)profile->yawSensitivity * 0.0078125f - 1.0f;
            f32 yawScale = horizontal * 0.5f + 0.875f;
            f32 yawStep = g_frameElapsedTime * (sensitivity * 0.1f) * 0.75f;
            input->forward = controller->previousStickY * 0.0125f;
            input->strafe = controller->previousStickX * 0.0125f;
            input->turn += ((buttons & 1) != 0) * yawStep * yawScale;
            input->turn -= ((buttons & 2) != 0) * yawStep * yawScale;
            input->pitch += ((buttons & 4) != 0) * pitchStep * 0.75f;
            input->pitch -= ((buttons & 8) != 0) * pitchStep * 0.75f;
            if (input->pitch > 1.0f) input->pitch = 1.0f;
            if (input->pitch < -1.0f) input->pitch = -1.0f;
        }
        break;
    }
    }
    strafe = input->strafe;
    strafeSquared = strafe * strafe;
    if (strafeSquared < 0.0f) {
        shapedStrafe = strafe * -strafeSquared;
    } else {
        shapedStrafe = strafe * strafeSquared;
    }
    turn = input->turn;
    turnSquared = turn * turn;
    input->shapedStrafe = shapedStrafe;
    if (turnSquared < 0.0f) {
        input->shapedTurn = turn * -turnSquared;
    } else {
        input->shapedTurn = turn * turnSquared;
    }
    if (profile->pitchMode != 0) {
        input->shapedForward = input->forward;
        input->shapedPitch = input->pitch;
    } else {
        input->shapedForward = input->forward;
        input->shapedPitch = input->pitch;
    }
    if (controlMode == 2) {
        input->shapedForward = input->forward * input->forward * input->forward;
        /* PC pad look retains its linear response. */
        input->shapedTurn = input->turn;
    }
}

void ContPad_InitControllerInput(void *input, s32 attributes) {
    ContPad_ClearControllerInput(input);
    (((struct AnimationResourceHandleView *) ((s8 *) input))->resourceHandle) = attributes;
}

/* 802631D0_2.CPP */
/** Clear the object's fields, preserving the field at offset 0x10. */
void ContPad_ClearControllerInput(void *object) {
    Shared_Input *input = object;
    input->word0 = 0;
    input->word4 = 0;
    input->word8 = 0;
    input->wordC = 0;
    input->word14 = 0;
    input->word18 = 0;
    input->word1C = 0;
    input->word20 = 0;
    input->held = 0;
    input->pressed = 0;
    input->reservedWord = 0;
    input->reservedWord1 = 0;
    input->reservedWord2 = 0;
}

s32 ContPad_SwapButtonPairs(s32 buttons)
{
  int secondSourceMask;
  s32 remappedButtons;
  secondSourceMask = 0x80000;
  remappedButtons = buttons & 0xFFF6FFF3;
  if (buttons & 0x10000)
  {
    remappedButtons |= 8;
  }
  if (buttons & 8)
  {
    remappedButtons = remappedButtons | 0x10000;
  }
  if (buttons & secondSourceMask)
  {
    remappedButtons |= 4;
  }
  if (buttons & 4)
  {
    remappedButtons |= 0x80000;
  }
  return remappedButtons;
}

#if defined(VERSION_US)
char s_ContpadLEIMPACTSAText[12] =
    "LE_IMPACTS_A";
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CONTPAD_CONTPAD_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_CONTPAD_CONTPAD_C.H"
#endif
#endif
/* end of guest layout checks */
