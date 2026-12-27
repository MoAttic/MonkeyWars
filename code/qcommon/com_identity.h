/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The three numbers of a build, each with its own meaning: the version a player reads, the number of the network
 * messages and the hash of the simulation. The build writes the two texts (cmake/identity.cmake).
 */
#ifndef COM_IDENTITY_H
#define COM_IDENTITY_H

#ifdef __cplusplus
extern "C" {
#endif

/* The number of the network messages and of the content header. Any change of either raises it by one. */
enum { COM_NET_PROTOCOL = 1 };

/** The version of the program as SemVer, such as "1.1.0". It is shown to the player and never decides a comparison. */
extern const char com_engine_version[];

/**
 * The SHA-256 of the sources that decide a match, as 64 lowercase hex digits. Builds of the same sources have the same one
 * on every platform. A change of the rules gives another one, so nobody has to remember to raise a number.
 */
extern const char com_sim_abi[];

#ifdef __cplusplus
}
#endif

#endif
