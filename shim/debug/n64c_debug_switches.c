/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_debug_switches.h"

#include <stdlib.h>

const char *n64c_debug_env(N64cDebugSwitch option)
{
#ifdef RAGE_DEBUG_SWITCHES
    static const char *const names[] = {
        [N64cDebugAmmoLog] = "N64C_AMMO_LOG",
        [N64cDebugCalls] = "N64C_CALLS",
        [N64cDebugCallsFirst] = "N64C_CALLS_FIRST",
        [N64cDebugCallsPolls] = "N64C_CALLS_POLLS",
        [N64cDebugCrashHang] = "RAGE_CRASH_HANG",
        [N64cDebugFaultFrame] = "N64C_FAULT_FRAME",
        [N64cDebugFirstGfxDl] = "N64C_FIRST_GFX_DL",
        [N64cDebugFpsTrace] = "N64C_FPS_TRACE",
        [N64cDebugFpsUnlock] = "N64C_FPS_UNLOCK",
        [N64cDebugFpsUnlockCheck] = "N64C_FPS_UNLOCK_CHECK",
        [N64cDebugInput] = "N64C_INPUT",
        [N64cDebugInputLog] = "N64C_INPUT_LOG",
        [N64cDebugKeyScript] = "N64C_KEY_SCRIPT",
        [N64cDebugLayoutGate] = "N64C_LAYOUT_GATE",
        [N64cDebugMissingSweep] = "N64C_MISSING_SWEEP",
        [N64cDebugModsTrace] = "RAGE_MODS_TRACE",
        [N64cDebugPads] = "N64C_PADS",
        [N64cDebugPiCuts] = "N64C_PI_CUTS",
        [N64cDebugQuickMatchSeed] = "RAGE_QUICKMATCH_SEED",
        [N64cDebugReachRows] = "N64C_REACH_ROWS",
        [N64cDebugReleaseAudioCapture] = "N64C_RELEASE_AUDIO_CAPTURE",
        [N64cDebugReleaseAudioCaptureFx] = "N64C_RELEASE_AUDIO_CAPTURE_FX",
        [N64cDebugReplay] = "N64C_REPLAY",
        [N64cDebugRunOn] = "N64C_RUN_ON",
        [N64cDebugRunOnHang] = "N64C_RUN_ON_HANG",
        [N64cDebugRunOnLimit] = "N64C_RUN_ON_LIMIT",
        [N64cDebugSpeed] = "N64C_SPEED",
        [N64cDebugTasDumpAt] = "N64C_TAS_DUMP_AT",
        [N64cDebugTasDumpPath] = "N64C_TAS_DUMP_PATH",
        [N64cDebugTasExitAfter] = "N64C_TAS_EXIT_AFTER",
        [N64cDebugTasHash] = "N64C_TAS_HASH",
        [N64cDebugTasHostEnd] = "N64C_TAS_HOST_END",
        [N64cDebugTasHoldAt] = "N64C_TAS_HOLD_AT",
        [N64cDebugTasPlay] = "N64C_TAS_PLAY",
        [N64cDebugTasRecord] = "N64C_TAS_RECORD",
        [N64cDebugTasShotAt] = "N64C_TAS_SHOT_AT",
        [N64cDebugTasShotDir] = "N64C_TAS_SHOT_DIR",
        [N64cDebugTasShotEvery] = "N64C_TAS_SHOT_EVERY",
        [N64cDebugTasSkip] = "N64C_TAS_SKIP",
        [N64cDebugTasSkipHash] = "N64C_TAS_SKIP_HASH",
        [N64cDebugTasState] = "N64C_TAS_STATE",
        [N64cDebugTasStateAt] = "N64C_TAS_STATE_AT",
        [N64cDebugTasStateDir] = "N64C_TAS_STATE_DIR",
        [N64cDebugTasStateHash] = "N64C_TAS_STATE_HASH",
        [N64cDebugTasTakeAt] = "N64C_TAS_TAKE_AT",
        [N64cDebugTasTrace] = "N64C_TAS_TRACE",
        [N64cDebugTasTraceDraws] = "N64C_TAS_TRACE_DRAWS",
        [N64cDebugTlbTrace] = "N64C_TLB_TRACE",
        [N64cDebugView] = "N64C_VIEW",
        [N64cDebugViewFps] = "N64C_VIEW_FPS",
        [N64cDebugVirtualPads] = "N64C_VIRTUAL_PADS",
        [N64cDebugVpadScript] = "N64C_VPAD_SCRIPT",
    };
    return getenv(names[option]);
#else
    (void)option;
    return NULL;
#endif
}
