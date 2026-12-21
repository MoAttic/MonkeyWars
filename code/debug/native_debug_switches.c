/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_debug_switches.h"

#include <stdlib.h>

const char *n64c_debug_env(NativeDebugSwitch option)
{
#ifdef RAGE_DEBUG_SWITCHES
    static const char *const names[] = {
        [NativeDebugAmmoLog] = "NATIVE_AMMO_LOG",
        [NativeDebugCalls] = "N64C_CALLS",
        [NativeDebugCallsFirst] = "NATIVE_CALLS_FIRST",
        [NativeDebugCallsPolls] = "NATIVE_CALLS_POLLS",
        [N64cDebugCrashHang] = "RAGE_CRASH_HANG",
        [N64cDebugFaultFrame] = "N64C_FAULT_FRAME",
        [NativeDebugFirstGfxDl] = "N64C_FIRST_GFX_DL",
        [NativeDebugFpsTrace] = "N64C_FPS_TRACE",
        [NativeDebugFpsUnlock] = "N64C_FPS_UNLOCK",
        [NativeDebugFpsUnlockCheck] = "N64C_FPS_UNLOCK_CHECK",
        [NativeDebugInput] = "NATIVE_INPUT",
        [NativeDebugInputLog] = "NATIVE_INPUT_LOG",
        [NativeDebugKeyScript] = "NATIVE_KEY_SCRIPT",
        [NativeDebugLayoutGate] = "NATIVE_LAYOUT_GATE",
        [NativeDebugMissingSweep] = "NATIVE_MISSING_SWEEP",
        [NativeDebugModsTrace] = "RAGE_MODS_TRACE",
        [NativeDebugPads] = "NATIVE_PADS",
        [NativeDebugPiCuts] = "NATIVE_PI_CUTS",
        [NativeDebugQuickMatchSeed] = "RAGE_QUICKMATCH_SEED",
        [NativeDebugReachRows] = "N64C_REACH_ROWS",
        [NativeDebugReplay] = "NATIVE_REPLAY",
        [NativeDebugRunOn] = "NATIVE_RUN_ON",
        [NativeDebugRunOnHang] = "NATIVE_RUN_ON_HANG",
        [NativeDebugRunOnLimit] = "NATIVE_RUN_ON_LIMIT",
        [NativeDebugSpeed] = "N64C_SPEED",
        [NativeDebugTasDumpAt] = "NATIVE_TAS_DUMP_AT",
        [NativeDebugTasDumpPath] = "NATIVE_TAS_DUMP_PATH",
        [NativeDebugTasExitAfter] = "NATIVE_TAS_EXIT_AFTER",
        [NativeDebugTasHash] = "NATIVE_TAS_HASH",
        [NativeDebugTasHostEnd] = "NATIVE_TAS_HOST_END",
        [NativeDebugTasHoldAt] = "NATIVE_TAS_HOLD_AT",
        [NativeDebugTasPlay] = "NATIVE_TAS_PLAY",
        [NativeDebugTasRecord] = "NATIVE_TAS_RECORD",
        [NativeDebugTasSkip] = "NATIVE_TAS_SKIP",
        [NativeDebugTasSkipHash] = "NATIVE_TAS_SKIP_HASH",
        [NativeDebugTasState] = "NATIVE_TAS_STATE",
        [NativeDebugTasStateAt] = "NATIVE_TAS_STATE_AT",
        [NativeDebugTasStateDir] = "NATIVE_TAS_STATE_DIR",
        [NativeDebugTasStateHash] = "NATIVE_TAS_STATE_HASH",
        [NativeDebugTasTakeAt] = "NATIVE_TAS_TAKE_AT",
        [NativeDebugTasTrace] = "NATIVE_TAS_TRACE",
        [NativeDebugTlbTrace] = "NATIVE_TLB_TRACE",
        [NativeDebugView] = "N64C_VIEW",
        [NativeDebugViewFps] = "N64C_VIEW_FPS",
        [NativeDebugVirtualPads] = "NATIVE_VIRTUAL_PADS",
        [NativeDebugVpadScript] = "NATIVE_VPAD_SCRIPT",
    };
    return getenv(names[option]);
#else
    (void)option;
    return NULL;
#endif
}
