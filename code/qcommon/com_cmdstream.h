/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_CMDSTREAM_H
#define COM_CMDSTREAM_H
#include "com_public.h"

/* The client command channel (Quake 3 style): one command per simulation tick, sent redundantly until acknowledged.
 *
 * The sender keeps every command the receiver has not acknowledged and puts all of them in each packet, so a lost,
 * late or duplicated packet costs nothing: any later packet carries the same commands again. The receiver takes
 * commands in any order, ignores ones it already holds and hands them out strictly in tick order, so the simulation
 * (com_sim.h) sees one command per tick whatever the link did. The acknowledgement is one number, the next tick the
 * receiver needs, and a lost acknowledgement is repaired by the next one.
 *
 * A command is an opaque block of command_size bytes. Nothing here limits a player count or a command size, and the
 * unacknowledged count grows with the link's loss, not with a constant. The receiver takes a window, the most ticks
 * ahead of the next one it will store, so a corrupt or hostile packet cannot ask for unbounded memory. The window is a
 * value the caller sets for the match, not a constant of the module.
 *
 * Packet: u64 first tick, u32 count, then count commands, integers low byte first (the same bytes on every byte order
 * and pointer width). Ack: u64 next tick. */

typedef struct {
    size_t command_size;
    uint8_t *commands;  /* unacknowledged commands, oldest first */
    size_t count, cap;  /* commands held, commands the buffer fits */
    uint64_t base;      /* tick of the oldest held command, the next tick the receiver needs as far as the sender knows */
} Com_CmdOut;

typedef struct {
    size_t command_size;
    uint64_t window;    /* the most ticks ahead of next that are stored */
    uint8_t *commands;  /* slot i holds tick next + i */
    uint8_t *have;      /* one byte a slot: 1 once received */
    size_t cap;         /* slots the buffers fit */
    uint64_t next;      /* the next tick Com_CmdInPop hands out */
} Com_CmdIn;

/* False (nothing held) for a zero size or no memory. start_tick is the tick of the first command to be pushed. */
bool Com_CmdOutInit(Com_CmdOut *out, size_t command_size, uint64_t start_tick);
void Com_CmdOutClose(Com_CmdOut *out);
/* Adds the command of `tick`, which must be the tick after the last one pushed. False for another tick or no memory. */
bool Com_CmdOutPush(Com_CmdOut *out, uint64_t tick, const void *command);
/* Drops every command below next_tick. False for a next_tick beyond what was pushed (nothing dropped). */
bool Com_CmdOutAck(Com_CmdOut *out, uint64_t next_tick);
/* The bytes a packet of every unacknowledged command takes, and the packet itself. Write is 0 if cap is too small. */
size_t Com_CmdOutPacketSize(const Com_CmdOut *out);
size_t Com_CmdOutWrite(const Com_CmdOut *out, void *packet, size_t cap);

/* False (nothing held) for a zero size or window. */
bool Com_CmdInInit(Com_CmdIn *in, size_t command_size, uint64_t window, uint64_t start_tick);
void Com_CmdInClose(Com_CmdIn *in);
/* Takes the commands of a packet. False, and nothing taken, for a packet that is short, long or not of this command
 * size, or on no memory. Commands already handed out or already held, and those past the window, are skipped. */
bool Com_CmdInRead(Com_CmdIn *in, const void *packet, size_t size);
/* The next tick needed: every tick below it was handed out. This is the acknowledgement. */
uint64_t Com_CmdInNext(const Com_CmdIn *in);
/* Hands out the command of the next tick if it has arrived. False while it is missing. */
bool Com_CmdInPop(Com_CmdIn *in, void *command);
size_t Com_CmdInWriteAck(const Com_CmdIn *in, void *packet, size_t cap);
/* False for a packet that is not an acknowledgement. */
bool Com_CmdOutReadAck(Com_CmdOut *out, const void *packet, size_t size);

#define COM_CMD_ACK_SIZE 8u
#define COM_CMD_HEADER_SIZE 12u
#endif
