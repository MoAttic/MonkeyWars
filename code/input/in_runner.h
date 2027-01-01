/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What an automatic run may do with what is the player's own. With gamepads: no real controller is opened and no seat
 * vibrates, except the one virtual pad a vibration test names. With saved players: none are read and none are written.
 */
#ifndef IN_RUNNER_H
#define IN_RUNNER_H

#include <stdint.h>

#include "motech/fs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** A make a virtual pad of the test rig may report, so SDL maps it to the gamepad type and prompts of that family. */
typedef struct IN_VirtualMake {
    const char *kind;
    const char *name;
    uint16_t vendor;
    uint16_t product;
} IN_VirtualMake;

/**
 * Finds a make of the virtual pads.
 * @param kind The word of the make: xbox, ps5 or switch.
 * @return The make, or nullptr for any other word.
 */
const IN_VirtualMake *IN_RunnerMake(const char *kind);

/**
 * Starts the rules of an automatic run for the rest of the process.
 * @param vibration_pad The one virtual pad that vibrates, a seat 1 to 4 or a make, or nullptr for none.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for any other word, with nothing changed.
 */
int IN_RunnerBegin(const char *vibration_pad);

/**
 * Tells whether the rules of an automatic run hold.
 * @return True after IN_RunnerBegin succeeded.
 */
bool IN_RunnerActive(void);

/**
 * Gives the file seam of the player's own data: the Controller Paks, the saves and the achievements. A script follows the
 * same menus on every machine, so an automatic run has a store of its own in memory, blank when the process starts.
 * @param disk The seam of the disk.
 * @return The disk, or in an automatic run the store in memory, which lives as long as the process.
 */
const MoTechFs *IN_RunnerStore(const MoTechFs *disk);

/**
 * Tells whether a device must stay closed. Call it before every gamepad open.
 * @param id The SDL joystick id.
 * @return True in an automatic run for every device that is not virtual.
 */
bool IN_RunnerRefuses(uint32_t id);

/**
 * Tells whether a pad is the one the vibration test named.
 * @param seat Zero based seat the pad is on.
 * @param vendor USB vendor the pad reports.
 * @param product USB product the pad reports.
 * @return True when the name is the seat or the make of the pad.
 */
bool IN_RunnerNames(int seat, uint16_t vendor, uint16_t product);

#ifdef __cplusplus
}
#endif

#endif
