/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MonkeyWars cvar table: every setting the player archives, registered once on the MoTech cvar registry.
 */
#ifndef SYS_CVARS_H
#define SYS_CVARS_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The config file the engine writes and runs: config.cfg under the user folder. */
#define SYS_CONFIG_FILE "config.cfg"

/** The Controller Pak card file or off, set with seta in config.cfg. */
#define SYS_CVAR_CONTROLLER_PAK "com_controllerPak"
/** The active mod folder name, empty for the base game. */
#define SYS_CVAR_FS_GAME "fs_game"
/** Worker pool size: -1 selects automatic, 0 runs jobs on the caller, otherwise a thread count. */
#define SYS_CVAR_WORKER_THREADS "com_workerThreads"
/** 1 presents on its own thread, 0 presents on the simulation thread. */
#define SYS_CVAR_SMP "r_smp"
/** Window width in pixels. */
#define SYS_CVAR_WINDOW_WIDTH "r_windowWidth"
/** Window height in pixels. */
#define SYS_CVAR_WINDOW_HEIGHT "r_windowHeight"
/** Window mode: 0 windowed, 1 borderless, 2 fullscreen. */
#define SYS_CVAR_FULLSCREEN "r_fullscreen"
/** Aspect ratio choice: 0 auto, then the fixed ratios in menu order. */
#define SYS_CVAR_ASPECT_RATIO "r_aspectRatio"
/** 1 draws extra interpolated pictures between simulation ticks. */
#define SYS_CVAR_FPS_UNLOCK "r_fpsUnlock"
/** Simulation steps a second, read when the game starts. Every rate plays at the same speed. */
#define SYS_CVAR_SIM_HZ "sim_hz"
/** Frame cap: auto, max or a whole rate in Hz. */
#define SYS_CVAR_FPS_CAP "r_fpsCap"
/** 1 waits for the display refresh when presenting. */
#define SYS_CVAR_VSYNC "r_vsync"
/** 1 follows a variable refresh display when vsync is on. */
#define SYS_CVAR_VRR "r_vrr"
/** Screen Orientation: auto, system, landscape, 0, 90, 180 or 270. */
#define SYS_CVAR_ORIENTATION "r_orientation"
/** The Screen Orientation of a device that has saved none, as MoTech sets it for a phone and a PC. */
#ifdef __ANDROID__
#define SYS_ORIENTATION_DEFAULT "landscape"
#else
#define SYS_ORIENTATION_DEFAULT "0"
#endif
/** Renderer choice: auto, opengl, vulkan or software. */
#define SYS_CVAR_RENDERER "r_renderer"
/** Adapter name or auto. */
#define SYS_CVAR_ADAPTER "r_adapter"
/** Monitor index that fullscreen and borderless modes cover. */
#define SYS_CVAR_DISPLAY "r_display"
/** Seconds of silence from the frame loop before the crash watchdog reports a hang, 0 turns it off. */
#define SYS_CVAR_HANG_SECONDS "com_hangSeconds"

/** 1 makes every native file picker refuse at once, for runs with no desktop portal to answer it. */
#define SYS_CVAR_NO_DIALOG "com_noDialog"
/** 1 prints one performance line a second on stderr: pictures, frame times, passes a picture and process memory. */
#define SYS_CVAR_PERF_LOG "com_perfLog"
/** Ticks of the arena flyover that leave a still, comma separated, thirty a second. Read when the run starts. */
#define SYS_CVAR_FLYOVER_SHOTS "cl_flyoverShots"
/** Ticks since play began that leave a still, comma separated, thirty a second. Read when the run starts. */
#define SYS_CVAR_MATCH_SHOTS "cl_matchShots"
/** The folder the stills are written to. */
#define SYS_CVAR_SHOT_DIR "cl_shotDir"
/** Above 0 fills every new player profile with the badges, statistics and unlocks of that seed. */
#define SYS_CVAR_BADGE_SEED "g_badgeSeed"
/** UDP port a host listens on and a join uses when the address names none. The passphrase of a match has no cvar: it
 * stays in memory and never reaches config.cfg. */
#define SYS_CVAR_NET_PORT "net_port"
/** Who may reach a hosted match: lan for local addresses alone, direct for any address. */
#define SYS_CVAR_NET_SCOPE "net_scope"
/** Name the other players of a match see. */
#define SYS_CVAR_NET_NAME "net_name"
/** Most machines that may join a hosted match. The host itself is not counted, and a machine may bring several players. */
#define SYS_CVAR_NET_MAX_PEERS "net_max_peers"
/** Fighters of a hosted match: people and bots of all machines. */
#define SYS_CVAR_NET_MAX_PLAYERS "net_max_players"
/** Snapshots a second that a host sends to each machine. */
#define SYS_CVAR_NET_RATE "net_rate"
/** 1 moves the own fighters of a joined machine ahead of the host. */
#define SYS_CVAR_NET_PREDICT "net_predict"

/** Longest player name in bytes, without the end of the text. */
#define SYS_NET_NAME_MAX 31
/** The highest number of machines beside the host: the 16 links of a session, one of them for the seats of the host. */
#define SYS_NET_PEERS_MAX 15
/** The longest name of a cvar of one seat, with the end of the text. */
#define SYS_SEAT_CVAR_BYTES 32
/** World steps, and so snapshots, a second. */
#define SYS_NET_RATE_MAX 30

/** The narrowest and the widest field of view of the camera, in degrees up and down a 4:3 picture. */
#define SYS_FOV_MIN 60
#define SYS_FOV_MAX 110
/** The field of view that is the lens of the cartridge. */
#define SYS_FOV_N64 75
/** The highest monitor index the display cvar accepts. */
#define SYS_DISPLAY_MAX 15
/** The slowest simulation rate: the menus step thirty times a second, and no tick may hold two of those steps. */
#define SYS_SIM_HZ_MIN 30
/** The fastest simulation rate: the engine runs up to eight ticks a picture, so this one still keeps time at 30. */
#define SYS_SIM_HZ_MAX 240
/** The fastest frame cap in Hz a fixed cap accepts. */
#define SYS_FPS_CAP_HZ_MAX 100000
/** The slowest frame cap in Hz a fixed cap accepts. */
#define SYS_FPS_CAP_HZ_MIN 2

/**
 * Registers every MonkeyWars cvar with its default, flags and validator.
 * @param registry Registry owned by the engine.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a cvar or its validator is refused.
 */
[[nodiscard]] int Sys_CvarsRegister(MoTechCvarRegistry *registry);

/** The settings that hold all dynamic light: the level, the shots and weapons, and the pickups. */
static const char *const SYS_LIGHTING_CVARS[] = {"r_levelDynamicLighting", "r_weaponDynamicLighting", "r_propDynamicLighting"};
enum { SYS_LIGHTING_CVAR_COUNT = sizeof SYS_LIGHTING_CVARS / sizeof SYS_LIGHTING_CVARS[0] };

/**
 * Switches all dynamic light at once, so the picture shows either the light of the original alone or all of ours.
 * @param registry Registry owned by the engine.
 * @param dynamic True for ours.
 * @return MOTECH_OK, or the refusal of a setting.
 */
[[nodiscard]] static inline int Sys_LightingSet(MoTechCvarRegistry *registry, bool dynamic) {
    int status = MOTECH_OK;
    for (int i = 0; status == MOTECH_OK && i < SYS_LIGHTING_CVAR_COUNT; ++i)
        status = motech_cvar_set(registry, SYS_LIGHTING_CVARS[i], dynamic ? "1" : "0");
    return status;
}

/**
 * Reads the text of a cvar that registration created.
 * @param registry Registry owned by the engine.
 * @param name Cvar name.
 * @return The cvar text, or nullptr after printing the name of the missing cvar to stderr.
 */
const char *Sys_CvarText(const MoTechCvarRegistry *registry, const char *name);

/**
 * Reads a cvar as a whole number.
 * @param registry Registry owned by the engine.
 * @param name Cvar name.
 * @param value Receives the integer value.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the cvar was never registered.
 */
[[nodiscard]] int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value);

/**
 * Tests a frame cap text: auto, max, 0 (no cap, the same as max) or a whole rate from SYS_FPS_CAP_HZ_MIN to
 * SYS_FPS_CAP_HZ_MAX.
 * @param text Cap text.
 * @param hz Receives the fixed rate, or 0 for auto, max and 0.
 * @return True when the text is a cap.
 */
bool Sys_FpsCapParse(const char *text, unsigned *hz);

#ifdef __cplusplus
}
#endif

#endif
