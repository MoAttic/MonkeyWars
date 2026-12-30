/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The seats of the gamepad layer: the prompt family and the confirm layout of the pad in each seat, the
 * tuning of each seat read through MoTech seat.h, and the rumble of each seat by its own switch and strength.
 *
 * in_sdl.c binds an opened pad to a seat and unbinds it on removal and drives the motor with the level a seat gives. A
 * seat never reads the row of another seat, and the
 * mouse rows never reach a seat tuning.
 */
#ifndef IN_SEAT_H
#define IN_SEAT_H

#include <stdint.h>

#include "motech/prompt.h"
#include "motech/seat.h"

struct SDL_Gamepad;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Binds an opened pad to a seat. The family comes from motech_prompt_detect over the SDL type, the ids and the label of
 * the east face button. A Nintendo family pad starts with the east confirm layout, every other pad with the south one.
 * @param seat Zero based seat below IN_PLAYERS.
 * @param pad The open pad, read once for its type, ids and button label. The seat keeps no handle.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a seat out of range, a null pad or a pad type MoTech does not know.
 */
int IN_SeatBind(int seat, struct SDL_Gamepad *pad);

/**
 * Releases the pad of a seat. The seat reads as the keyboard family with the south confirm layout again.
 * @param seat Zero based seat below IN_PLAYERS. A seat out of range is ignored.
 */
void IN_SeatUnbind(int seat);

/**
 * Gives the prompt family of a seat.
 * @param seat Zero based seat.
 * @return The family of the bound pad, MOTECH_PROMPT_KEYBOARD for an empty seat, or MOTECH_PROMPT_FAMILY_COUNT for a
 * seat out of range.
 */
MoTechPromptFamily IN_SeatFamily(int seat);

/**
 * Gives the prompt family of the pad a seat plays on, whatever device the seat touched last.
 * @param seat Zero based seat.
 * @return The family of the pad, MOTECH_PROMPT_KEYBOARD for a seat with no pad, or MOTECH_PROMPT_FAMILY_COUNT for a seat
 * out of range.
 */
MoTechPromptFamily IN_SeatPadFamily(int seat);

/**
 * Sets the prompt family of a seat, for a seat that plays on the keyboard or a scripted pad.
 * @param seat Zero based seat.
 * @param family A family below MOTECH_PROMPT_FAMILY_COUNT.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID with no change for a seat or a family out of range.
 */
int IN_SeatFamilySet(int seat, MoTechPromptFamily family);

/**
 * Shows the keyboard family on a seat because keyboard or mouse input arrived for it. The family of the pad the seat plays
 * on is kept, so IN_SeatInputPad brings it back.
 * @param seat Zero based seat. A seat out of range is ignored.
 */
void IN_SeatInputKeyboard(int seat);

/**
 * Shows the family of the pad of a seat because pad input arrived for it. A seat with no pad stays as it is.
 * @param seat Zero based seat. A seat out of range is ignored.
 */
void IN_SeatInputPad(int seat);

/**
 * Gives the confirm layout of a seat.
 * @param seat Zero based seat.
 * @return The layout of the seat. A seat out of range reads as the south layout.
 */
MoTechSeatLayout IN_SeatLayout(int seat);

/**
 * Sets the confirm layout of a seat.
 * @param seat Zero based seat.
 * @param layout A MoTechSeatLayout value.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID with no change for a seat or a layout out of range.
 */
int IN_SeatLayoutSet(int seat, MoTechSeatLayout layout);

/**
 * Maps a pad key number to the key number the menu owner of a seat receives.
 * @param layout The confirm layout of the seat.
 * @param index Pad key number, where 0 to 3 are the south, east, west and north faces.
 * @return For a face button, the face the south confirm layout gives the same meaning, so the menu bind of confirm sits
 * on the button the layout names. Any other key number comes back unchanged.
 */
int IN_SeatMenuIndex(MoTechSeatLayout layout, int index);

/**
 * Reads the tuning of a seat from its own cvars.
 * @param seat Zero based seat.
 * @param out Receives the tuning.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID with out unchanged when the seat is out of range or its rows fail
 * motech_seat_validate. The failure is logged once per seat.
 */
int IN_SeatTuningRead(int seat, MoTechSeatTuning *out);

/**
 * Scales a rumble request by the vibration switch and strength of a tuning.
 * @param tuning A tuning.
 * @param strength The request, 0 to 1.
 * @return The motor level, 0 when vibration is off.
 */
float IN_SeatRumbleLevel(const MoTechSeatTuning *tuning, float strength);

/**
 * Gives the motor level of a rumble request for a seat, by the vibration switch and strength rows of that seat.
 * @param seat Zero based seat.
 * @param strength The request, 0 to 1.
 * @param motor Receives the 16 bit motor speed, 0 when vibration is off or the request is 0.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID with motor unchanged for a bad seat, strength or tuning.
 */
int IN_SeatMotor(int seat, float strength, uint16_t *motor);

/**
 * Takes a trigger as a button for a seat, with the threshold and hysteresis of that seat.
 * @param seat Zero based seat.
 * @param travel Trigger travel 0 to 1.
 * @param was_down Whether the button was down.
 * @return The new state. A seat whose tuning fails validation reads as up.
 */
bool IN_SeatTriggerDown(int seat, float travel, bool was_down);

#ifdef __cplusplus
}
#endif

#endif
