/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "net/net_service.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"

struct NetService {
    NetMachine machine;
    NetMatch *match;
    char passphrase[MOTECH_NET_PASSPHRASE_MAX_BYTES + 1];
};

NetService *Net_ServiceCreate(const NetMachine *machine) {
    NetService *service = calloc(1, sizeof *service);
    if (service)
        service->machine = *machine;
    return service;
}

void Net_ServiceDestroy(NetService *service) {
    if (!service)
        return;
    Net_MatchEnd(service->match);
    free(service);
}

/** Refuses a second match beside a running one. */
static bool idle(const NetService *service, char *error, size_t size) {
    if (service->match)
        Com_Text(error, size, "a match is running, leave it with net_disconnect");
    return !service->match;
}

bool Net_ServiceHost(NetService *service, const NetHostOptions *options, char *error, size_t size) {
    NetHostOptions own = *options;
    own.passphrase = service->passphrase;
    return idle(service, error, size) && Net_MatchHost(&service->machine, &own, &service->match, error, size);
}

bool Net_ServiceJoin(NetService *service, const NetJoinOptions *options, char *error, size_t size) {
    return idle(service, error, size) && Net_MatchJoin(&service->machine, options, &service->match, error, size);
}

/** Prints how well a joined machine kept up with its host, which is what a report of a bad match needs. */
static void print_digests(const NetService *service) {
    char line[NET_ERROR_BYTES];
    NetStatus status;
    Net_MatchStatus(service->match, &status);
    if (status.digest_checks == 0)
        return;
    Com_Text(line, sizeof line, "net: %llu of %llu compared steps equal those of the host",
             (unsigned long long)status.digest_matches, (unsigned long long)status.digest_checks);
    service->machine.print(service->machine.print_user, line);
}

bool Net_ServiceLeave(NetService *service) {
    NetMatch *match = service->match;
    if (match)
        print_digests(service);
    service->match = nullptr;
    Net_MatchEnd(match);
    return match != nullptr;
}

bool Net_ServicePassphrase(NetService *service, const char *text) {
    const size_t length = strlen(text);
    const bool wrong = length < MOTECH_NET_PASSPHRASE_MIN_BYTES || length > MOTECH_NET_PASSPHRASE_MAX_BYTES;
    if (length != 0 && wrong)
        return false;
    memset(service->passphrase, 0, sizeof service->passphrase);
    memcpy(service->passphrase, text, length);
    return true;
}

NetMatch *Net_ServiceMatch(const NetService *service) {
    return service->match;
}

/** Prints why the match ended and leaves it. */
static void finish(NetService *service) {
    char line[NET_ERROR_BYTES];
    NetStatus status;
    Net_MatchStatus(service->match, &status);
    Com_Text(line, sizeof line, "net: the match is over: %s", Net_ReasonText(status.reason, status.reason_detail));
    service->machine.print(service->machine.print_user, line);
    (void)Net_ServiceLeave(service);
}

void Net_ServiceFrame(NetService *service) {
    if (service->match && !Net_MatchFrame(service->match))
        finish(service);
}

bool Net_ServiceStep(NetService *service) {
    if (!service->match || !Net_MatchHosts(service->match))
        return false;
    const int status = Net_MatchStep(service->match);
    if (status != MOTECH_OK) {
        char line[NET_ERROR_BYTES];
        Com_Text(line, sizeof line, "net: the match stops: %s", motech_status_name(status));
        service->machine.print(service->machine.print_user, line);
        (void)Net_ServiceLeave(service);
    }
    return true;
}
