/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_snapshot.h"
/* RENDER/80263760_8.CPP:272; original func_80264CB8_de.s:14-24.
 * Unsigned arithmetic preserves the original addiu word wrap. */
void In_TickSnapshot(In_Snapshot *snapshot) {
    if (snapshot->remaining_updates != 0 && --snapshot->remaining_updates == 0)
        snapshot->active = 0;
}
