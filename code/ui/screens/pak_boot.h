/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Accessing Controller Pak screen of the boot (session mode 0): the words ACCESSING CONTROLLER PAK in the bold
 * menu font at the middle of the screen, and one line for each of the four Controller Pak slots that
 * says what the probe found. The probe visits the slots one after the other, each for a few ticks, so the screen shows
 * for as long as it takes to look at all four.
 */
#ifndef PAK_BOOT_H
#define PAK_BOOT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The screen owner of the boot probe, among the native pages. */
enum { PAK_BOOT_OWNER = 20036 };

/** The slots the probe visits and the ticks it stays on each one. */
enum { PAK_BOOT_PORTS = 4, PAK_BOOT_TICKS_PER_PORT = 15 };

/** What the probe found in one slot. */
typedef enum PakBootResult {
    PAK_BOOT_PENDING = 0, /* not visited yet */
    PAK_BOOT_READY,       /* a Controller Pak that reads */
    PAK_BOOT_ABSENT,      /* no Controller Pak */
    PAK_BOOT_UNUSABLE     /* a folder, a file that is no Controller Pak, or a damaged one */
} PakBootResult;

/** Looks at one slot, the real probe of the controller and its pak, and says what it found. */
typedef PakBootResult (*PakBootProbeFn)(int port);

/**
 * Looks at the Controller Pak of a slot by the one check the Controller Pak pages use too.
 * @param port Zero based slot.
 * @return What the slot holds, never PAK_BOOT_PENDING.
 */
PakBootResult PakBoot_Look(int port);

/** Starts a probe: every slot pending, the first slot next. */
void PakBoot_Begin(void);

/**
 * Runs one tick of the probe. The slot in turn is looked at once it has had its ticks, and the probe moves to the next.
 * @param probe Looks at one slot.
 * @return True when all four slots were looked at, from then on and until PakBoot_Begin.
 */
bool PakBoot_Tick(PakBootProbeFn probe);

/**
 * What the probe found in a slot.
 * @param port Zero based slot.
 * @return The result, PAK_BOOT_PENDING for a slot not visited yet or a port out of range.
 */
PakBootResult PakBoot_Result(int port);

/**
 * The slot the probe is on.
 * @return Zero to PAK_BOOT_PORTS minus one, or PAK_BOOT_PORTS once all were looked at.
 */
int PakBoot_Port(void);

/** The words of the screen's title, in capitals. */
const char *PakBoot_Title(void);

/** Registers the screen. Stops the game when the registry refuses it. */
void PakBoot_Register(void);

#ifdef __cplusplus
}
#endif

#endif
