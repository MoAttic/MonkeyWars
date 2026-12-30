#include "ui/ui_scene.h"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "ui/ui_screen.h"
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
#include "input/in_look.h"
#include "input/in_look_host.h"
#include "weapon_select.h"
#include "PORT/MOUSE_LOOK.H"
#include <math.h>
#include "WEAPONS/WEAPON_RACK.H"

extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon);
extern s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId);
extern s32 Weaponai_NextAvailableWeapon(void *player);
extern s32 Playerai_IsRoundEndState(void *player);
extern s32 Cinema_IsSequenceActive(void);

/* The button words of an input record are signed fields that hold bit sets. */
static int has_bits(s32 word, u32 bits) {
    return ((u32)word & bits) != 0U;
}

static void set_bits(s32 *word, u32 bits) {
    *word = (s32)((u32)*word | bits);
}

static void clear_bits(s32 *word, u32 bits) {
    *word = (s32)((u32)*word & ~bits);
}

static int apply_native_control_scheme(Shared_PlayerSettingsRecord *profile, int port) {
    if (port < 0) return 0;
    /* Every player runs Modern (scheme 2, BIND_PC) with legacy look-spring and button-remap off so Controls
       (Key Bindings, Mouse and Keyboard, Gamepad) owns all controls cleanly. */
    profile->profileMode = 2;
    profile->pitchMode = 0;
    profile->remap = 0;
    IN_LookScheme(port, 2);
    return 1;
}

static int weapon_is_selectable(SharedPlayer *actor, int weapon) {
    if (!Playerai_PlayerHasAmmoForWeapon(actor, weapon)) return 0;
    if (weapon >= 18 && weapon < WEAPON_COUNT && Playerai_GetWeaponAmmo(actor, weapon) <= 0) return 0;
    return 1;
}

/* The game's weapon selector walks the primary categories 1 through 7
   and uses the first weapon in each category. Walk that same order in reverse. */
static s16 previous_available_weapon(SharedPlayer *player) {
    enum { FIRST_CATEGORY = 1, CATEGORY_COUNT = 7 };
    const s16 current = player->selectedWeapon;
    if (Weapon_Info(player, current) == NULL) return current;
    const int selected = Weapon_PlaceOf(player, current);
    const int anchor = selected >= FIRST_CATEGORY && selected <= CATEGORY_COUNT ? selected : FIRST_CATEGORY;
    int step;
    for (step = 1; step < CATEGORY_COUNT + (selected != anchor); ++step) {
        const int category = FIRST_CATEGORY + (anchor - FIRST_CATEGORY + CATEGORY_COUNT - step) % CATEGORY_COUNT;
        const int weapon = Weapon_InPlace(player, category);
        if (weapon >= 0 && weapon_is_selectable(player, weapon)) return (s16)weapon;
    }
    return current;
}

typedef struct {
    int count;
    s16 weapon[WEAPON_COUNT + WEAPON_PLACES];
} WeaponInventory;

typedef struct {
    const SharedPlayer *owner;
    unsigned serial;
    int tracking, blocked, open, target;
    float mouseX, mouseY;
} WeaponGesture;

static WeaponGesture weaponGesture[IN_PLAYERS];

static CBarrel *player_weapon_barrel(SharedPlayer *player) {
    return &player->weaponWheel;
}

int ContPad_NativeWeaponWheelHeld(const void *player) {
    int port;
    for (port = 0; port < IN_PLAYERS; ++port)
        if (weaponGesture[port].owner == (const SharedPlayer *)player && weaponGesture[port].open) return 1;
    return 0;
}

static WeaponInventory available_weapons(SharedPlayer *actor) {
    WeaponInventory inventory = {0};
    int weapon;
    /* The original barrel stores a holding flag and an ordered slot per weapon.
       Insert by slot and keep weapon ID order within a shared slot. */
    for (int row = 0; row < WEAPON_COUNT + WEAPON_PLACES; ++row) {
        const WeaponHeld *held = row < WEAPON_COUNT ? NULL : &actor->packs[row - WEAPON_COUNT];
        const int place = held == NULL ? actor->slots[row].category : row - WEAPON_COUNT;
        int at;
        weapon = held == NULL ? row : held->number;
        /* The game falls back to weapon zero when the barrel has no melee entry. */
        if ((row && (!(held == NULL ? (u8)actor->slots[row].kind : held->owned) || place < 0)) || !weapon_is_selectable(actor, weapon)) continue;
        for (at = inventory.count; at > 0 && inventory.weapon[at - 1] != 0 &&
             Weapon_PlaceOf(actor, inventory.weapon[at - 1]) > place; --at)
            inventory.weapon[at] = inventory.weapon[at - 1];
        inventory.weapon[at] = (s16)weapon;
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

static void open_weapon_wheel(WeaponGesture *gesture, CBarrel *barrel, SharedPlayer *player, int current) {
    SharedPlayer *actor = (SharedPlayer *)player;
    barrel->m_DisplaySlot = -1;
    barrel->m_Time = 0.0f;
    TeamSelect_InitWeaponChoices(barrel, 1, (SharedPlayer *)player);
    barrel->m_Mode = 1;
    if (barrel->m_Selected < 0) {
        const int currentSlot = Weapon_PlaceOf(actor, current);
        if ((unsigned)currentSlot < 8 && barrel->m_WeaponList[currentSlot].m_Weapon >= 0)
            barrel->m_Selected = currentSlot;
    }
    barrel->m_WheelIndexLastFrame = barrel->m_Selected;
    gesture->open = 1;
    gesture->target = (unsigned)barrel->m_Selected < 8 ? barrel->m_WeaponList[barrel->m_Selected].m_Weapon : current;
}

static void close_weapon_wheel(CBarrel *barrel) {
    if (barrel->m_Mode == 1 || barrel->m_Mode == 2) {
        barrel->m_Mode = 3;
        barrel->m_DisplaySlot = -1;
        barrel->m_Selected = -1;
    }
}

/* Native CBarrel slots sit clockwise from twelve o'clock at slot->m_Rot radians. */
static void aim_weapon_wheel(WeaponGesture *gesture, CBarrel *barrel, WeaponWheelInput input) {
    float x = input.stick_x, y = input.stick_y;
    const int stickActive = x * x + y * y >= WHEEL_STICK_DEAD * WHEEL_STICK_DEAD;
    const int mouseMoved = input.mouse_x != 0.0f || input.mouse_y != 0.0f;
    if (stickActive && !mouseMoved) {
        gesture->mouseX = 0.0f;
        gesture->mouseY = 0.0f;
    }
    gesture->mouseX += input.mouse_x;
    gesture->mouseY += input.mouse_y;
    const float distance = hypotf(gesture->mouseX, gesture->mouseY);
    if (distance > WHEEL_MOUSE_RADIUS) {
        gesture->mouseX *= WHEEL_MOUSE_RADIUS / distance;
        gesture->mouseY *= WHEEL_MOUSE_RADIUS / distance;
    }
    if (distance >= WHEEL_MOUSE_DEAD) {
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
        if (slot->m_Weapon < 0 || !slot->m_bEnabled) continue;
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

static int update_weapon_gesture(SharedPlayer *player, int port, WeaponWheelInput input, int cycle) {
    SharedPlayer *actor = (SharedPlayer *)player;
    CBarrel *barrel = player_weapon_barrel(player);
    WeaponGesture *gesture = &weaponGesture[port];
    if (gesture->owner != player || gesture->serial != input.serial) {
        if (gesture->open && gesture->owner == player) close_weapon_wheel(barrel);
        *gesture = (WeaponGesture){.owner = player, .serial = input.serial, .target = -1,
                                   .blocked = input.held && !input.pressed};
    }
    if (!input.active || player->locked || actor->health <= 0 || actor->slot == 17 || actor->slot == 18 ||
        Playerai_IsRoundEndState(player) ||
        Cinema_IsSequenceActive()) {
        if (gesture->open) close_weapon_wheel(barrel);
        *gesture = (WeaponGesture){.owner = player, .serial = input.serial, .target = -1, .blocked = input.held};
        return 0;
    }
    if (!input.held) gesture->blocked = 0;
    if (!input.direct && !cycle && !input.pressed && !input.held && !gesture->tracking) return 0;

    const WeaponInventory inventory = available_weapons(actor);
    const int current = actor->selectedWeapon;
    /* Cycling walks on from a switch still pending (selectedAction only changes once the weapon state machine reaches
       its idle switch), so repeated taps advance instead of recomputing one target. Feel quirk kept: the wheel and the
       equipped-weapon highlight still anchor on selectedAction. legacy control modes never reach here: native builds
       force Modern, so the legacy button remap that moved NEXT and PREVIOUS is gone. */
    const int pending = actor->requestedWeapon;
    const int anchor = pending != current && weapon_index(&inventory, pending) >= 0 ? pending : current;
    if (input.direct || cycle) {
        if (input.direct) {
            if ((unsigned)(input.direct - 1) < (unsigned)inventory.count)
                actor->requestedWeapon = inventory.weapon[input.direct - 1];
        } else {
            actor->requestedWeapon = (s16)cycle_weapon(&inventory, anchor, cycle);
        }
        if (gesture->open) close_weapon_wheel(barrel);
        gesture->blocked = input.held;
        gesture->tracking = gesture->open = 0;
    } else if (!gesture->blocked && (input.held || input.pressed || gesture->tracking)) {
        if (!gesture->tracking) {
            gesture->tracking = 1;
            gesture->target = -1;
            gesture->mouseX = gesture->mouseY = 0.0f;
        }
        if (input.held) {
            if (!gesture->open) open_weapon_wheel(gesture, barrel, player, current);
            aim_weapon_wheel(gesture, barrel, input);
        } else {
            if (!input.cancel && gesture->open && gesture->target >= 0 && gesture->target != current &&
                weapon_is_selectable(actor, gesture->target))
                actor->requestedWeapon = (s16)gesture->target;
            if (gesture->open) close_weapon_wheel(barrel);
            gesture->tracking = gesture->open = 0;
        }
    }
    return input.held;
}

static int apply_modern_actions(SharedPlayer *player, ControllerInput *input, int port) {
    const u32 ITEM_MENU_BUTTON = 0x0020U, NEXT_WEAPON = 0x0100U, PREVIOUS_WEAPON = 0x0200U;
    SharedPlayer *weapons = (SharedPlayer *)player;
    const u8 itemMenuState = *(const u8 *)&((const SharedPlayer *)player)->toggleMenu;
    const int itemMenuActive = has_bits(input->buttons, ITEM_MENU_BUTTON) || itemMenuState != 0;
    const WeaponWheelInput weaponInput = IN_TakeWeaponInput(port);
    if (Cinema_IsSequenceActive() != 0 && weaponInput.pressed) {
        set_bits(&input->pressedButtons, 0x8000U);
    }
    int cycle = 0;
    if (!itemMenuActive) {
        if (has_bits(input->pressedButtons, PREVIOUS_WEAPON))
            cycle = -1;
        else if (has_bits(input->pressedButtons, NEXT_WEAPON))
            cycle = 1;
    }
    const int selecting = update_weapon_gesture(player, port, weaponInput, cycle);
    if (!itemMenuActive && !weaponInput.active && !player->locked && weapons->health > 0 &&
        Weapon_Info(weapons, weapons->selectedWeapon) != NULL) {
        if (cycle < 0)
            weapons->requestedWeapon = previous_available_weapon(weapons);
        else if (cycle > 0)
            weapons->requestedWeapon = (s16)Weaponai_NextAvailableWeapon(weapons);
    }
    if (!itemMenuActive) {
        const u32 consumed = NEXT_WEAPON | PREVIOUS_WEAPON;
        clear_bits(&input->buttons, consumed);
        clear_bits(&input->pressedButtons, consumed);
        clear_bits(&input->history[0], consumed);
        clear_bits(&input->history[1], consumed);
        clear_bits(&input->buttonState, consumed);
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
 */
void ContPad_BuildControllerState(ControllerInput *input, SharedPlayer *player) {
    Shared_PlayerSettingsRecord *profile;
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

    profile = (Shared_PlayerSettingsRecord *)player->record;
#line 51
    sensitivity = 1.0f - (player->smoothedZoom * 0.99f);
    controller = ((struct ControllerProfile *)(input->controller));
#line 53
    const int nativePort = Port_LocalControllerPort(controller);
    if (apply_native_control_scheme(profile, nativePort) && UI_ScreenTop(UI_LAYER_MENU) >= 0) {
        /* The menu shares the raw pad. Keep input neutral while preserving
         * the controller and current pitch. */
        *input = (ControllerInput){.pitch = input->pitch, .shapedPitch = input->pitch};
        ((input->controller) = (controller));
        return;
    }
    pitchStep = (f32)profile->sensitivity * 0.0078125f - 1.0f;
    pitchStep = pitchStep * 0.75f + 1.0f;
    pitchStep *= g_frameElapsedTime * (sensitivity * 0.1f);
    remap = NULL;
    if (profile->profileMode < 2) {
        if (profile->profileMode >= 0 && profile->remap == 1) {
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
                if (has_bits(controller->buttons, (u32)sourceButtons)) {
                    set_bits(&input->buttons, (u32)mappedButtons);
                }
                if ((controller->pressedButtons & (u32)sourceButtons) != 0U) {
                    set_bits(&input->pressedButtons, (u32)mappedButtons);
                }
                if (has_bits(controller->history[0], (u32)sourceButtons)) {
                    set_bits(&input->history[0], (u32)mappedButtons);
                }
                if (has_bits(controller->history[1], (u32)sourceButtons)) {
                    set_bits(&input->history[1], (u32)mappedButtons);
                }
                remap++;
                if ((controller->buttonState & (u32)sourceButtons) != 0U) {
                    set_bits(&input->buttonState, (u32)mappedButtons);
                }
            } while (remap->source != 0);
        }
    } else {
        input->buttons = controller->buttons;
        input->pressedButtons = (s32)controller->pressedButtons;
        input->history[0] = controller->history[0];
        input->history[1] = controller->history[1];
        input->buttonState = (s32)controller->buttonState;
    }
    controlMode = profile->profileMode;
    switch (controlMode) {
    case 0:
        strafeButtons = input->buttons;
        if (has_bits(strafeButtons, 1U)) {
            input->strafe = 1.0f;
        } else if (has_bits(strafeButtons, 2U)) {
            input->strafe = -1.0f;
        } else {
            input->strafe = 0.0f;
        }
        forwardButtons = input->buttons;
        input->turn = (f32)controller->previousStickX * 0.0125f;
        if (has_bits(forwardButtons, 8U)) {
            input->forward = 1.0f;
        } else if (has_bits(forwardButtons, 4U)) {
            input->forward = -1.0f;
        } else {
            input->forward = 0.0f;
        }
        if (profile->pitchMode != 0) {
            input->pitch = (f32)controller->previousStickY * 0.0125f;
        } else if (player->locked == 0) {
            stickY = controller->previousStickY;
            if (stickY != 0) {
                input->pitch += pitchStep * 0.0125f * (f32)stickY;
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
        input->turn = (f32)controller->previousStickX * 0.0125f;
        if (has_bits(moveButtons, 1U)) {
            input->strafe = 1.0f;
        } else if (has_bits(moveButtons, 2U)) {
            input->strafe = -1.0f;
        } else {
            input->strafe = 0.0f;
        }
        if (player->locked == 0) {
            input->forward = (f32)controller->previousStickY * 0.0125f;
        } else {
            input->forward = 0.0f;
        }
        pitchButtons = input->buttons;
        if (!has_bits(pitchButtons, 0x10U)) {
            if (has_bits(pitchButtons, 8U)) {
                nextPitch = input->pitch + pitchStep * 0.75f;
                pitchLimit = 1.0f;
                if (pitchLimit < nextPitch) {
                    nextPitch = pitchLimit;
                }
                input->pitch = nextPitch;
            } else if (has_bits(pitchButtons, 4U)) {
                nextPitch = input->pitch - pitchStep * 0.75f;
                pitchLimit = -1.0f;
                if (nextPitch < pitchLimit) {
                    nextPitch = pitchLimit;
                }
                input->pitch = nextPitch;
            } else if (profile->pitchMode != 0) {
                forward = input->forward;
                if (forward != 0.0f && player->zoomed == 0) {
                    recenterStep = forward * (sensitivity * 0.1f);
                    if (recenterStep < 0.0f) {
                        recenterStep = -recenterStep;
                    }
                    input->pitch = Graphu64_DecayToZero(input->pitch, recenterStep, g_frameElapsedTime);
                }
            }
        }
        break;
    case 2: {
        s32 buttons = input->buttons;

        const int selectingWeapon = nativePort >= 0 && apply_modern_actions(player, input, nativePort);
        /* C directions are look actions in PC, including for held and edge readers. */
        clear_bits(&input->buttons, 0xFU);
        clear_bits(&input->pressedButtons, 0xFU);
        clear_bits(&input->history[0], 0xFU);
        clear_bits(&input->history[1], 0xFU);
        clear_bits(&input->buttonState, 0xFU);
        input->forward = 0.0f;
        input->strafe = 0.0f;
        input->turn = 0.0f;
        if (nativePort >= 0) {
            const IN_ModernInput modern = IN_ModernInputRead(nativePort);
            if (!player->locked) {
                /* Recorded pads still supply the cartridge stick bytes. */
                input->forward = modern.has_sample ? modern.move.y : (f32)controller->previousStickY * 0.0125f;
                input->strafe = modern.has_sample ? modern.move.x : (f32)controller->previousStickX * 0.0125f;
                /* A view that cannot turn this tick loses what the mouse moved in it, so it goes on from where it stood. */
                if (!selectingWeapon && !(0.0f < player->jumpCooldown)) {
                    const NativeMouseLook moved = modern.turn;
                    const double stick_step = IN_LOOK_STICK_DEGREES_PER_CLOCK_UNIT * IN_LOOK_RAD_PER_DEGREE * (double)g_frameElapsedTime;
                    const double digital_x = IN_LOOK_DIGITAL_LEVEL * (has_bits(buttons, 1U) - has_bits(buttons, 2U));
                    const double digital_y = IN_LOOK_DIGITAL_LEVEL * (has_bits(buttons, 4U) - has_bits(buttons, 8U));
                    const NativeMouseLook stick = {((double)modern.aim.x + digital_x) * stick_step,
                                                   ((double)modern.aim.y + digital_y) * stick_step};
                    IN_LookStage(nativePort, (NativeMouseLook){moved.x + stick.x, moved.y + stick.y}, stick);
                }
            }
            input->shapedStrafe = input->strafe;
            input->shapedForward = input->forward;
            input->shapedTurn = 0.0f;
            input->pitch = input->shapedPitch = player->pitchInput;
            return;
        }
        if (player->locked == 0) {
            /* Synthetic controllers still use their game-authored input path. */
            f32 horizontal = (f32)profile->yawSensitivity * 0.0078125f - 1.0f;
            f32 yawScale = horizontal * 0.5f + 0.875f;
            f32 yawStep = g_frameElapsedTime * (sensitivity * 0.1f) * 0.75f;
            input->forward = (f32)controller->previousStickY * 0.0125f;
            input->strafe = (f32)controller->previousStickX * 0.0125f;
            input->turn += (f32)(has_bits(buttons, 1U)) * yawStep * yawScale;
            input->turn -= (f32)(has_bits(buttons, 2U)) * yawStep * yawScale;
            input->pitch += (f32)(has_bits(buttons, 4U)) * pitchStep * 0.75f;
            input->pitch -= (f32)(has_bits(buttons, 8U)) * pitchStep * 0.75f;
            if (input->pitch > 1.0f) input->pitch = 1.0f;
            if (input->pitch < -1.0f) input->pitch = -1.0f;
        }
        break;
    }
    default:
        break;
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
    input->shapedForward = input->forward;
    input->shapedPitch = input->pitch;
    if (controlMode == 2) {
        input->shapedForward = input->forward * input->forward * input->forward;
        /* PC pad look retains its linear response. */
        input->shapedTurn = input->turn;
    }
}

void ContPad_InitControllerInput(void *input, void *attributes) {
    ContPad_ClearControllerInput(input);
    ((Shared_Input *)input)->controller = attributes;
}

/** Tells the pad behind a player's input where the player stands, for the rumble of effects around it. */
void ContPad_PlaceController(void *input, CVector3 position) {
    ((Shared_Input *)input)->controller->position = position;
}

/* 802631D0_2.CPP */
/** Clear the object's fields, preserving the field at offset 0x10. */
/* A player holds its input record in the fields from tuning on: it ends before the movement state. */
_Static_assert(offsetof(struct SharedPlayer, inputFlags) - offsetof(struct SharedPlayer, tuning) == offsetof(Shared_Input, held),
               "the held buttons of the input record");
_Static_assert(offsetof(struct SharedPlayer, movementSpeed) - offsetof(struct SharedPlayer, tuning) == sizeof(Shared_Input),
               "the input record covers no movement field");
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
  /* Exchanges bit 3 with bit 16 and bit 2 with bit 19. */
  const u32 bits = (u32)buttons;
  return (s32)((bits & 0xFFF6FFF3U) | ((bits & 0x10000U) >> 13U) | ((bits & 8U) << 13U) |
               ((bits & 0x80000U) >> 17U) | ((bits & 4U) << 17U));
}

#if defined(VERSION_US)
char s_ContpadLEIMPACTSAText[12] =
    "LE_IMPACTS_A";
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
