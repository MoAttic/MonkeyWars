/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Serial interface access lock and the cross-file hooks of the SI, controller and Pak adapters. */
#ifndef NATIVE_SI_H
#define NATIVE_SI_H
#include <stdint.h>
#include "../../shim/n64c_os.h"
#ifdef __cplusplus
extern "C" {
#endif
/* The SI is one device: a thread takes it before it starts a packet exchange and gives it back when done. A second
 * taker blocks until the first gives it back. */
void __osSiGetAccess(void);
void __osSiRelAccess(void);
/* native_cont.c: nonzero for either a configured memory pak or a host rumble device. */
int native_cont_pak_present(int channel);
int native_cont_rumble_present(int channel);
/* Motor delivery: nonzero on success, including a host without a rumble device. */
int native_cont_rumble(int channel, int on);
/* The card image (NATIVE_CPAK_BYTES) in the slot, NULL when none; after changing bytes of it, commit that range to
 * the file (0, or -1 when the file cannot be written). */
uint8_t *native_cont_pak_image(int channel);
int native_cont_pak_commit(uint32_t offset, uint32_t length);
/* Replace the card file with the card in memory when it changed (0 saved or nothing to save, -1 failed and kept for a
 * retry). Not forced, a card that failed to save is not saved again until it changes. Runs at each controller poll, at
 * shutdown and reset. */
int native_cont_pak_flush(int force);
/* Whether a changed card is handed to the writer now: always when forced, else unless the last save failed on this very
 * change (gen is the card's change count, failed the one the failed save carried). */
int native_cont_pak_save_due(int failing, unsigned gen, unsigned failed, int force);
/* One one-channel Joybus exchange (a status request or an accessory packet) waited out on mq; none when mq is NULL. */
void native_cont_channel_exchange(OSMesgQueue *mq, int channel);
/* libultra's accessory packet on channel, with the status request that follows an empty slot's bad CRC: 1 when a
 * card answered. */
int native_cont_accessory(OSMesgQueue *mq, int channel);
/* Re-scan the controller ports (reset command on every channel, then the status poll) and fill status[4]. No
 * completion message is left behind. Returns 0. */
int32_t native_cont_rescan(OSMesgQueue *mq, OSContStatus *status);
int32_t native_cont_bus_reset(OSMesgQueue *mq, OSContStatus *status); /* the game's controller bus reset: the rescan */
/* native_si.c: forget the lock (runs with native_cont_reset). */
void native_si_reset(void);
#ifdef __cplusplus
}
#endif
#endif
