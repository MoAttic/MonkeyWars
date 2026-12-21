/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "dbg_switches.h"

#include <stdlib.h>

const char *n64c_debug_env(NativeDebugSwitch option)
{
#ifdef RAGE_DEBUG_SWITCHES
    static const char *const names[] = {
        [Dbg_DebugAmmoLog] = "DBG_AMMO_LOG",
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
        [IN_DebugInputLog] = "IN_INPUT_LOG",
        [IN_DebugKeyScript] = "IN_KEY_SCRIPT",
        [Dbg_DebugLayoutGate] = "DBG_LAYOUT_GATE",
        [Dbg_DebugMissingSweep] = "DBG_MISSING_SWEEP",
        [Dbg_DebugModsTrace] = "RAGE_MODS_TRACE",
        [Dbg_DebugPads] = "IN_PADS",
        [Dbg_DebugPiCuts] = "DBG_PI_CUTS",
        [Dbg_DebugQuickMatchSeed] = "RAGE_QUICKMATCH_SEED",
        [NativeDebugReachRows] = "N64C_REACH_ROWS",
        [NativeDebugReplay] = "NATIVE_REPLAY",
        [NativeDebugRunOn] = "NATIVE_RUN_ON",
        [NativeDebugRunOnHang] = "NATIVE_RUN_ON_HANG",
        [NativeDebugRunOnLimit] = "DBG_RUN_ON_LIMIT",
        [NativeDebugSpeed] = "N64C_SPEED",
        [Dbg_DebugTasDumpAt] = "DBG_TAS_DUMP_AT",
        [Dbg_DebugTasDumpPath] = "DBG_TAS_DUMP_PATH",
        [Dbg_DebugTasExitAfter] = "DBG_TAS_EXIT_AFTER",
        [Dbg_DebugTasHash] = "DBG_TAS_HASH",
        [Dbg_DebugTasHostEnd] = "DBG_TAS_HOST_END",
        [Dbg_DebugTasHoldAt] = "DBG_TAS_HOLD_AT",
        [Dbg_DebugTasPlay] = "DBG_TAS_PLAY",
        [Dbg_DebugTasRecord] = "DBG_TAS_RECORD",
        [Dbg_DebugTasSkip] = "DBG_TAS_SKIP",
        [Dbg_DebugTasSkipHash] = "DBG_TAS_SKIP_HASH",
        [Dbg_DebugTasState] = "DBG_TAS_STATE",
        [Dbg_DebugTasStateAt] = "DBG_TAS_STATE_AT",
        [Dbg_DebugTasStateDir] = "DBG_TAS_STATE_DIR",
        [Dbg_DebugTasStateHash] = "DBG_TAS_STATE_HASH",
        [Dbg_DebugTasTakeAt] = "DBG_TAS_TAKE_AT",
        [Dbg_DebugTasTrace] = "DBG_TAS_TRACE",
        [Dbg_DebugTlbTrace] = "DBG_TLB_TRACE",
        [NativeDebugView] = "N64C_VIEW",
        [NativeDebugViewFps] = "N64C_VIEW_FPS",
        [IN_DebugVirtualPads] = "IN_VIRTUAL_PADS",
        [IN_DebugVpadScript] = "IN_VPAD_SCRIPT",
    };
    return getenv(names[option]);
#else
    (void)option;
    return NULL;
#endif
}
