/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The press latch of one port: a button press lives until the game commits a sample that holds it.
 *
 * The window thread publishes the pad many times between two game frames (the retrace runs at 60 Hz and the game commits
 * about every second retrace, 30 game frames a second), and a tap that is pressed and released between two commits would
 * be gone if the guest only read the newest snapshot. So every rising edge is kept as pending. A read hands the guest the
 * snapshot with the pending presses ORed in and notes what it handed out as sampled. The game's commit then consumes the
 * buttons it acted on, and only a button the guest was handed (sampled) can be consumed: a press that arrived after the
 * read stays pending for the next game frame. The count of commits is the game frame number, the key a recorded command
 * stream and the input latch (qcommon com_inputlatch.h) use for this port.
 *
 * Pure bit logic with no host dependency, so the unit test runs it against the rules it replaced. */
#ifndef NATIVE_PRESS_LATCH_H
#define NATIVE_PRESS_LATCH_H
#include <stdint.h>

typedef struct {
    uint16_t pending; /* presses not yet consumed by the game */
    uint16_t sampled; /* the pending presses the last read handed out */
    uint64_t frame;   /* game frames committed: consume calls */
} NativePressLatch;

/* A new pad state. `before` is the buttons of the snapshot it replaces. Presses are kept when accept is set, otherwise
 * the latch is cleared (a port that takes no input). */
static inline void native_press_latch_publish(NativePressLatch *latch, uint16_t before, uint16_t now, int accept)
{
    if (accept) {
        latch->pending = (uint16_t)(latch->pending | (now & ~before));
    } else {
        latch->pending = 0;
        latch->sampled = 0;
    }
}

/* The buttons a read adds to the snapshot's: every press still pending. */
static inline uint16_t native_press_latch_read(NativePressLatch *latch)
{
    latch->sampled = latch->pending;
    return latch->sampled;
}

/* The game's commit: it acted on `buttons`. Only presses the last read handed out are consumed. */
static inline void native_press_latch_consume(NativePressLatch *latch, uint16_t buttons)
{
    const uint16_t consumed = (uint16_t)(buttons & latch->sampled);
    latch->pending = (uint16_t)(latch->pending & ~consumed);
    latch->sampled = (uint16_t)(latch->sampled & ~consumed);
    latch->frame++;
}
#endif
