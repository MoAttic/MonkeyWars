/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Probes: the points where a test rig watches the game. A probe is a function pointer the product leaves nullptr.
 * Only Dbg_Boot sets one, and only when the debug switches are on.
 */
#ifndef DBG_PROBE_H
#define DBG_PROBE_H

#ifdef __cplusplus
extern "C" {
#endif

/** The ammo a weapon slot of the local player holds, called when the heads up counter of that slot changes. */
typedef void (*DbgAmmoProbe)(int slot, int count);

/** The installed ammo probe, or nullptr. */
extern DbgAmmoProbe Dbg_AmmoProbe;

/** Reports one ammo count to the probe when one is installed. */
#define DBG_AMMO_PROBE(slot, count) \
    do { \
        if (Dbg_AmmoProbe) Dbg_AmmoProbe((slot), (count)); \
    } while (0)

#ifdef __cplusplus
}
#endif

#endif
