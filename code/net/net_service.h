/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one network match a program plays at a time, behind the net_ console commands. The program lends its world
 * once, then calls Net_ServiceFrame every frame and Net_ServiceStep for every step of a hosted world.
 */
#ifndef NET_SERVICE_H
#define NET_SERVICE_H

#include <stdbool.h>
#include <stddef.h>

#include "net/net_match.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct NetService NetService;

/**
 * Creates the service with no match.
 * @param machine The world, the clock and the console of the program, copied.
 * @return The service, or nullptr without memory.
 */
[[nodiscard]] NetService *Net_ServiceCreate(const NetMachine *machine);

/** Ends the match and frees the service. A null service is ignored. */
void Net_ServiceDestroy(NetService *service);

/**
 * Hosts a match. The passphrase of the service applies.
 * @param service The service.
 * @param options The options, whose passphrase is not read.
 * @param error Receives why it was refused.
 * @param size Bytes of error.
 * @return True when the match runs.
 */
[[nodiscard]] bool Net_ServiceHost(NetService *service, const NetHostOptions *options, char *error, size_t size);

/**
 * Joins a match.
 * @param service The service.
 * @param options The options.
 * @param error Receives why it was refused.
 * @param size Bytes of error.
 * @return True when the connection is on its way.
 */
[[nodiscard]] bool Net_ServiceJoin(NetService *service, const NetJoinOptions *options, char *error, size_t size);

/**
 * Leaves the match, or closes it on its host.
 * @param service The service.
 * @return False when there was none.
 */
bool Net_ServiceLeave(NetService *service);

/**
 * Sets the passphrase of the next match this program hosts. It stays in memory and is never saved or printed.
 * @param service The service.
 * @param text The passphrase, empty for none.
 * @return False for a length that no match takes.
 */
[[nodiscard]] bool Net_ServicePassphrase(NetService *service, const char *text);

/** Gives the match, or nullptr. */
NetMatch *Net_ServiceMatch(const NetService *service);

/** Runs one frame of the match and leaves it once it has ended, after a line that says why. */
void Net_ServiceFrame(NetService *service);

/**
 * Steps the world of a hosted match once.
 * @param service The service.
 * @return True when the match stepped the world, false when the program steps it alone.
 */
bool Net_ServiceStep(NetService *service);

#ifdef __cplusplus
}
#endif

#endif
