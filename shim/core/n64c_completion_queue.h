/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_COMPLETION_QUEUE_H
#define N64C_COMPLETION_QUEUE_H
/* Drop the scheduler's record after the final reply, before the stack queue leaves scope. */
#if __SIZEOF_POINTER__ > 4 && RAGE_NATIVE_SETTINGS
void n64c_guest_release_queue(void *mq);
#endif
#endif
