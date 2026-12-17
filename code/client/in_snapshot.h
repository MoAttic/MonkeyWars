/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_SNAPSHOT_H
#define IN_SNAPSHOT_H
#include <stdint.h>
/* Original snapshot header at logical g_controllerActorSnapshot (us-rev1 8010FC40).
 * Actor snapshot payloads belong to the recorder when it is ported. */
typedef struct {
    uint32_t mode, active, remaining_updates;
} In_Snapshot;
void In_TickSnapshot(In_Snapshot *snapshot);
#endif
