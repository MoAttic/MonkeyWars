/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_GUESTQ_H
#define N64C_GUESTQ_H
#include "../n64c_os.h"
#if __SIZEOF_POINTER__ > 4
/* The 64-bit host has two queue layouts, each made by its own entry point and never told apart by where it lies:
 * osCreateMesgQueue makes the host layout, n64c_guest_osCreateMesgQueue the 24 byte guest layout of the game's own queues
 * (the game links to it through the renaming in boot/native.h, which is why these are not in n64c_os.h). The latter records
 * the queue, and n64c_mesg_queue_is_guest answers from that record. */
void n64c_guest_osCreateMesgQueue(void *mq, u32 *buf, s32 count);
s32 n64c_guest_osRecvMesg(OSMesgQueue *mq, u32 *msg, s32 flag); /* receives into the word the guest keeps */
int n64c_mesg_queue_is_guest(const void *mq);
#include "n64c_completion_queue.h"
#endif
#endif
