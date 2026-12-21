/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef DBG_DEBUG_SWITCHES_H
#define DBG_DEBUG_SWITCHES_H

typedef enum {
    Dbg_DebugAmmoLog,
    NativeDebugCalls,
    NativeDebugCallsFirst,
    NativeDebugCallsPolls,
    N64cDebugCrashHang,
    N64cDebugFaultFrame,
    NativeDebugFirstGfxDl,
    NativeDebugFpsTrace,
    NativeDebugFpsUnlock,
    NativeDebugFpsUnlockCheck,
    NativeDebugInput,
    IN_DebugInputLog,
    IN_DebugKeyScript,
    Dbg_DebugLayoutGate,
    Dbg_DebugMissingSweep,
    Dbg_DebugModsTrace,
    Dbg_DebugPads,
    Dbg_DebugPiCuts,
    Dbg_DebugQuickMatchSeed,
    NativeDebugReachRows,
    NativeDebugReplay,
    NativeDebugRunOn,
    NativeDebugRunOnHang,
    NativeDebugRunOnLimit,
    NativeDebugSpeed,
    Dbg_DebugTasDumpAt,
    Dbg_DebugTasDumpPath,
    Dbg_DebugTasExitAfter,
    Dbg_DebugTasHash,
    Dbg_DebugTasHostEnd,
    Dbg_DebugTasHoldAt,
    Dbg_DebugTasPlay,
    Dbg_DebugTasRecord,
    Dbg_DebugTasSkip,
    Dbg_DebugTasSkipHash,
    Dbg_DebugTasState,
    Dbg_DebugTasStateAt,
    Dbg_DebugTasStateDir,
    Dbg_DebugTasStateHash,
    Dbg_DebugTasTakeAt,
    Dbg_DebugTasTrace,
    Dbg_DebugTlbTrace,
    NativeDebugView,
    NativeDebugViewFps,
    IN_DebugVirtualPads,
    IN_DebugVpadScript,
} NativeDebugSwitch;

/* Returns NULL in package builds, which omit the environment names entirely. */
const char *n64c_debug_env(NativeDebugSwitch option);

#endif
