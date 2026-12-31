/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The memory of the cartridge, for a reader that knows the addresses of the USA v1.1 game and nothing of this port.
 *
 * Address 0 is the first byte of the console memory, which the processor sees at 0x80000000. The bytes come as an emulator keeps
 * them: each word of 32 bits is stored with its lowest byte first, so the byte at address A is byte A ^ 3 of the console.
 *
 * The window holds the four player profiles, the settings and counters of the match, the eight seats, the two gauges at the top of the
 * screen, the page of the menus and a few values of Player 1. Every value is read out of the variable that the game itself uses.
 * Nothing here writes one.
 */
#ifndef PORT_CARTRIDGE_MEMORY_H
#define PORT_CARTRIDGE_MEMORY_H

#include <stdint.h>

#include "motech/achievement_observer.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The bytes of the console memory, the 8 MiB of the Expansion Pak included. */
enum { CARTRIDGE_MEMORY_BYTES = 0x800000 };

/**
 * Copies bytes of the window. It is the read of MoTechMemoryPeek.
 * @param self Not read.
 * @param address The first address.
 * @param out Receives the bytes. A refused read leaves it alone or partly written.
 * @param bytes How many.
 * @return bytes, or 0 when the port has no variable for one of them.
 */
uint32_t CartridgeMemory_Read(void *self, uint32_t address, uint8_t *out, uint32_t bytes);

/**
 * Gives the window as the table that a service reads through.
 * @return The table, which needs no end.
 */
MoTechMemoryPeek CartridgeMemory_Peek(void);

#ifdef __cplusplus
}
#endif

#endif
