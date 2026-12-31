/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The seats of the gamepad layer: prompt family, confirm layout, tuning and rumble of each seat.
 */
#include "in_seat.h"

#include <SDL3/SDL_gamepad.h>

#include "in_actions.h"
#include "in_log.h"
#include "in_tune.h"


enum { FACES = 4 };

typedef struct Seat {
    MoTechPromptFamily family;
    MoTechPromptFamily pad_family; /* the family of the pad the seat plays on, the keyboard family for none */
    MoTechSeatLayout layout;
    bool reported; /* the tuning failure of the seat was logged */
} Seat;

static Seat seats[IN_PLAYERS];

/**
 * Tells whether a seat number exists.
 * @param seat Zero based seat.
 * @return True for a seat below IN_PLAYERS.
 */
static bool seat_ok(int seat)
{
    return seat >= 0 && seat < IN_PLAYERS;
}

/**
 * Maps the type SDL reports for a pad to the type MoTech classifies.
 * @param type The SDL gamepad type.
 * @return The MoTech pad type. A type MoTech has no name for is MOTECH_PAD_UNKNOWN, which MoTech classifies itself.
 */
static MoTechPadType pad_type_of(SDL_GamepadType type)
{
    switch (type) {
    case SDL_GAMEPAD_TYPE_STANDARD: return MOTECH_PAD_STANDARD;
    case SDL_GAMEPAD_TYPE_XBOX360: return MOTECH_PAD_XBOX360;
    case SDL_GAMEPAD_TYPE_XBOXONE: return MOTECH_PAD_XBOXONE;
    case SDL_GAMEPAD_TYPE_PS3: return MOTECH_PAD_PS3;
    case SDL_GAMEPAD_TYPE_PS4: return MOTECH_PAD_PS4;
    case SDL_GAMEPAD_TYPE_PS5: return MOTECH_PAD_PS5;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return MOTECH_PAD_NINTENDO_PRO;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: return MOTECH_PAD_JOYCON_LEFT;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: return MOTECH_PAD_JOYCON_RIGHT;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return MOTECH_PAD_JOYCON_PAIR;
    case SDL_GAMEPAD_TYPE_UNKNOWN:
    case SDL_GAMEPAD_TYPE_COUNT:
    default: return MOTECH_PAD_UNKNOWN;
    }
}

/**
 * Binds an opened pad to a seat.
 * @param seat Zero based seat below IN_PLAYERS.
 * @param pad The open pad.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID.
 */
int IN_SeatBind(int seat, SDL_Gamepad *pad)
{
    if (!seat_ok(seat) || !pad)
        return MOTECH_ERR_INVALID;
    const bool east_is_a = SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_EAST) == SDL_GAMEPAD_BUTTON_LABEL_A;
    MoTechPromptFamily family;
    const int status = motech_prompt_detect((int)(pad_type_of(SDL_GetGamepadType(pad))), SDL_GetGamepadVendor(pad),
                                            SDL_GetGamepadProduct(pad), east_is_a, &family);
    if (status != MOTECH_OK) {
        IN_Log(MOTECH_LOG_ERROR, "seat %d: the prompt family of the pad is not known", seat + 1);
        return status;
    }
    seats[seat] = (Seat){.family = family,
                         .pad_family = family,
                         .layout = family == MOTECH_PROMPT_NINTENDO ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM};
    IN_Log(MOTECH_LOG_INFO, "seat %d shows %s prompts and confirms on the %s button", seat + 1,
           motech_prompt_family_name(family), seats[seat].layout == MOTECH_SEAT_EAST_CONFIRM ? "east" : "south");
    return MOTECH_OK;
}

/**
 * Releases the pad of a seat.
 * @param seat Zero based seat below IN_PLAYERS.
 */
void IN_SeatUnbind(int seat)
{
    if (seat_ok(seat))
        seats[seat] = (Seat){.family = MOTECH_PROMPT_KEYBOARD,
                             .pad_family = MOTECH_PROMPT_KEYBOARD,
                             .layout = MOTECH_SEAT_SOUTH_CONFIRM};
}

/**
 * Shows the keyboard family on a seat because keyboard or mouse input arrived for it.
 * @param seat Zero based seat below IN_PLAYERS. A seat out of range is ignored.
 */
void IN_SeatInputKeyboard(int seat)
{
    if (seat_ok(seat))
        seats[seat].family = MOTECH_PROMPT_KEYBOARD;
}

/**
 * Shows the family of the pad of a seat because pad input arrived for it.
 * @param seat Zero based seat below IN_PLAYERS. A seat out of range is ignored.
 */
void IN_SeatInputPad(int seat)
{
    if (seat_ok(seat))
        seats[seat].family = seats[seat].pad_family;
}

/**
 * Gives the prompt family of a seat.
 * @param seat Zero based seat.
 * @return The family, or MOTECH_PROMPT_FAMILY_COUNT for a seat out of range.
 */
MoTechPromptFamily IN_SeatFamily(int seat)
{
    return seat_ok(seat) ? seats[seat].family : MOTECH_PROMPT_FAMILY_COUNT;
}

/**
 * Gives the prompt family of the pad a seat plays on, whatever device the seat touched last.
 * @param seat Zero based seat.
 * @return The family of the pad, MOTECH_PROMPT_KEYBOARD for a seat with no pad, or MOTECH_PROMPT_FAMILY_COUNT for a seat
 * out of range.
 */
MoTechPromptFamily IN_SeatPadFamily(int seat)
{
    return seat_ok(seat) ? seats[seat].pad_family : MOTECH_PROMPT_FAMILY_COUNT;
}

/**
 * Sets the prompt family of a seat.
 * @param seat Zero based seat.
 * @param family A family below MOTECH_PROMPT_FAMILY_COUNT.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID.
 */
int IN_SeatFamilySet(int seat, MoTechPromptFamily family)
{
    if (!seat_ok(seat) || (int)family < 0 || family >= MOTECH_PROMPT_FAMILY_COUNT)
        return MOTECH_ERR_INVALID;
    seats[seat].family = family;
    seats[seat].pad_family = family;
    return MOTECH_OK;
}

/**
 * Gives the confirm layout of a seat.
 * @param seat Zero based seat.
 * @return The layout of the seat, south for a seat out of range.
 */
MoTechSeatLayout IN_SeatLayout(int seat)
{
    return seat_ok(seat) ? seats[seat].layout : MOTECH_SEAT_SOUTH_CONFIRM;
}

/**
 * Sets the confirm layout of a seat.
 * @param seat Zero based seat.
 * @param layout A MoTechSeatLayout value.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID.
 */
int IN_SeatLayoutSet(int seat, MoTechSeatLayout layout)
{
    const bool known = layout == MOTECH_SEAT_SOUTH_CONFIRM || layout == MOTECH_SEAT_EAST_CONFIRM;
    if (!seat_ok(seat) || !known)
        return MOTECH_ERR_INVALID;
    seats[seat].layout = layout;
    return MOTECH_OK;
}

/**
 * Maps a pad key number to the key number the menu owner of a seat receives.
 * @param layout The confirm layout of the seat.
 * @param index Pad key number.
 * @return The face the south layout gives the same meaning, or the index itself for a key that is no face button.
 */
int IN_SeatMenuIndex(MoTechSeatLayout layout, int index)
{
    MoTechSeatSemantic meaning;
    if (index < 0 || index >= FACES || motech_seat_semantic(layout, (MoTechSeatFace)index, &meaning) != MOTECH_OK)
        return index;
    for (int face = 0; face < FACES; ++face) {
        MoTechSeatSemantic south;
        if (motech_seat_semantic(MOTECH_SEAT_SOUTH_CONFIRM, (MoTechSeatFace)face, &south) == MOTECH_OK && south == meaning)
            return face;
    }
    return index;
}

/**
 * Reads the tuning of a seat from its own cvars.
 * @param seat Zero based seat.
 * @param out Receives the tuning.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID with out unchanged.
 */
int IN_SeatTuningRead(int seat, MoTechSeatTuning *out)
{
    if (!seat_ok(seat) || !out)
        return MOTECH_ERR_INVALID;
    /* Every field is the row of this seat. The mouse rows are global and have no field in a seat tuning. */
    const MoTechSeatTuning tuning = {
        .move_dead_zone = IN_TuneGet(seat, IN_TUNE_MOVE_DEAD_ZONE),
        .look_dead_zone = IN_TuneGet(seat, IN_TUNE_LOOK_DEAD_ZONE),
        .outer_dead_zone = IN_TuneGet(seat, IN_TUNE_OUTER_DEAD_ZONE),
        .shape = IN_TuneGet(seat, IN_TUNE_DEAD_ZONE_SHAPE),
        .curve = IN_TuneGet(seat, IN_TUNE_LOOK_CURVE),
        .trigger_threshold = IN_TuneGet(seat, IN_TUNE_TRIGGER_THRESHOLD),
        .move_sensitivity = IN_TuneGet(seat, IN_TUNE_MOVE_SENSITIVITY),
        .look_sensitivity = IN_TuneGet(seat, IN_TUNE_LOOK_SENSITIVITY),
        .look_vertical_ratio = IN_TuneGet(seat, IN_TUNE_LOOK_VERTICAL),
        .stick_invert_x = IN_TuneGet(seat, IN_TUNE_LOOK_INVERT_X),
        .stick_invert_y = IN_TuneGet(seat, IN_TUNE_LOOK_INVERT_Y),
        .move_invert_x = IN_TuneGet(seat, IN_TUNE_MOVE_INVERT_X),
        .move_invert_y = IN_TuneGet(seat, IN_TUNE_MOVE_INVERT_Y),
        .stick_layout = IN_TuneGet(seat, IN_TUNE_STICK_LAYOUT),
        .vibration = IN_TuneGet(seat, IN_TUNE_VIBRATION),
        .vibration_strength = IN_TuneGet(seat, IN_TUNE_VIBRATION_STRENGTH),
    };
    if (motech_seat_validate(&tuning) != MOTECH_OK) {
        if (!seats[seat].reported) {
            seats[seat].reported = true;
            IN_Log(MOTECH_LOG_ERROR, "seat %d: the tuning rows are outside the ranges of MoTech seat tuning", seat + 1);
        }
        return MOTECH_ERR_INVALID;
    }
    *out = tuning;
    return MOTECH_OK;
}

/**
 * Scales a rumble request by the vibration switch and strength of a tuning.
 * @param tuning A tuning.
 * @param strength The request, 0 to 1.
 * @return The motor level, 0 for a null tuning or a request that is not 0 to 1.
 */
float IN_SeatRumbleLevel(const MoTechSeatTuning *tuning, float strength)
{
    const bool asked = strength >= 0.0f && strength <= 1.0f;
    if (!tuning || !asked)
        return 0.0f;
    return strength * motech_seat_rumble(tuning);
}

/**
 * Gives the motor level of a rumble request for a seat.
 * @param seat Zero based seat.
 * @param strength The request, 0 to 1.
 * @param motor Receives the 16 bit motor speed.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID.
 */
int IN_SeatMotor(int seat, float strength, uint16_t *motor)
{
    const bool asked = strength >= 0.0f && strength <= 1.0f;
    if (!seat_ok(seat) || !motor || !asked)
        return MOTECH_ERR_INVALID;
    MoTechSeatTuning tuning;
    if (IN_SeatTuningRead(seat, &tuning) != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    *motor = (uint16_t)(IN_SeatRumbleLevel(&tuning, strength) * 65535.0f);
    return MOTECH_OK;
}

/**
 * Takes a trigger as a button for a seat.
 * @param seat Zero based seat.
 * @param travel Trigger travel 0 to 1.
 * @param was_down Whether the button was down.
 * @return The new state.
 */
bool IN_SeatTriggerDown(int seat, float travel, bool was_down)
{
    MoTechSeatTuning tuning;
    if (IN_SeatTuningRead(seat, &tuning) != MOTECH_OK)
        return false;
    return motech_seat_trigger_down(&tuning, travel, was_down);
}
