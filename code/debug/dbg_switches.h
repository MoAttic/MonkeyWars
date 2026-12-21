/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_DEBUG_SWITCHES_H
#define NATIVE_DEBUG_SWITCHES_H

typedef enum {
    NativeDebugAmmoLog,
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
    NativeDebugInputLog,
    NativeDebugKeyScript,
    NativeDebugLayoutGate,
    NativeDebugMissingSweep,
    NativeDebugModsTrace,
    NativeDebugPads,
    NativeDebugPiCuts,
    NativeDebugQuickMatchSeed,
    NativeDebugReachRows,
    NativeDebugReplay,
    NativeDebugRunOn,
    NativeDebugRunOnHang,
    NativeDebugRunOnLimit,
    NativeDebugSpeed,
    NativeDebugTasDumpAt,
    NativeDebugTasDumpPath,
    NativeDebugTasExitAfter,
    NativeDebugTasHash,
    NativeDebugTasHostEnd,
    NativeDebugTasHoldAt,
    NativeDebugTasPlay,
    NativeDebugTasRecord,
    NativeDebugTasSkip,
    NativeDebugTasSkipHash,
    NativeDebugTasState,
    NativeDebugTasStateAt,
    NativeDebugTasStateDir,
    NativeDebugTasStateHash,
    NativeDebugTasTakeAt,
    NativeDebugTasTrace,
    NativeDebugTlbTrace,
    NativeDebugView,
    NativeDebugViewFps,
    NativeDebugVirtualPads,
    NativeDebugVpadScript,
} NativeDebugSwitch;

/* Returns NULL in package builds, which omit the environment names entirely. */
const char *n64c_debug_env(NativeDebugSwitch option);

#endif
