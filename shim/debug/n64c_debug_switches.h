/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_DEBUG_SWITCHES_H
#define N64C_DEBUG_SWITCHES_H

typedef enum {
    N64cDebugAmmoLog,
    N64cDebugCalls,
    N64cDebugCallsFirst,
    N64cDebugCallsPolls,
    N64cDebugCrashHang,
    N64cDebugFaultFrame,
    N64cDebugFirstGfxDl,
    N64cDebugFpsTrace,
    N64cDebugFpsUnlock,
    N64cDebugFpsUnlockCheck,
    N64cDebugInput,
    N64cDebugInputLog,
    N64cDebugKeyScript,
    N64cDebugLayoutGate,
    N64cDebugMissingSweep,
    N64cDebugModsTrace,
    N64cDebugPads,
    N64cDebugPiCuts,
    N64cDebugQuickMatchSeed,
    N64cDebugReachRows,
    N64cDebugReplay,
    N64cDebugRunOn,
    N64cDebugRunOnHang,
    N64cDebugRunOnLimit,
    N64cDebugSpeed,
    N64cDebugTasDumpAt,
    N64cDebugTasDumpPath,
    N64cDebugTasExitAfter,
    N64cDebugTasHash,
    N64cDebugTasHostEnd,
    N64cDebugTasHoldAt,
    N64cDebugTasPlay,
    N64cDebugTasRecord,
    N64cDebugTasSkip,
    N64cDebugTasSkipHash,
    N64cDebugTasState,
    N64cDebugTasStateAt,
    N64cDebugTasStateDir,
    N64cDebugTasStateHash,
    N64cDebugTasTakeAt,
    N64cDebugTasTrace,
    N64cDebugTasTraceDraws,
    N64cDebugTlbTrace,
    N64cDebugView,
    N64cDebugViewFps,
    N64cDebugVirtualPads,
    N64cDebugVpadScript,
} N64cDebugSwitch;

/* Returns NULL in package builds, which omit the environment names entirely. */
const char *n64c_debug_env(N64cDebugSwitch option);

#endif
