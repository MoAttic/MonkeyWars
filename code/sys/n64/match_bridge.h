/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bridge between the engine's match seed (Com_MatchSpec, code/qcommon/com_matchspec.h) and the game's match request
 * (NativeHarnessMatch, PORT/NATIVE_HARNESS.H). One conversion serves the scenario harness, the idle demos and the console
 * commands, and the console's request queue is the game's loader: the frontend asks it once per frame (through
 * Frontend_RunHarnessRequest) and seats the match with the cartridge's own attract or Quickplay start. Plain C, no SDL. */
#ifndef RAGE_MATCH_BRIDGE_H
#define RAGE_MATCH_BRIDGE_H
#include "../../game/include/PORT/NATIVE_HARNESS.H"
#include "../../qcommon/com_matchspec.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void NativeMatch_FromSpec(NativeHarnessMatch *match, const Com_MatchSpec *spec);
void NativeMatch_ToSpec(Com_MatchSpec *spec, const NativeHarnessMatch *match);

/* Screen owners (code/ui/n64c_screens.h numbering) a console request may start from: the cartridge starts its idle demo
 * from the main menu and from Press Any Button, and a Quickplay match from the main menu. */
enum { NATIVE_MATCH_OWNER_MAIN_MENU = 3, NATIVE_MATCH_OWNER_PRESS_ANY_BUTTON = 24 };

/* A console command asks for a match. The spec is validated and kept as the one pending request, replacing an older
 * one that has not started. False, with the reason in err, for an invalid spec. Any thread. */
bool NativeConsole_RequestMatch(const Com_MatchSpec *spec, char *err, size_t err_size);
/* True while a request waits for the frontend. */
bool NativeConsole_MatchPending(void);
/* Drops a waiting request. */
void NativeConsole_CancelMatch(void);
/* NativeConsole_TakeMatch (declared in PORT/NATIVE_HARNESS.H) is the frontend's side: once per frame with the screen
 * owner it answers 1, once per request, when the request can start from that owner, and fills *match. */

#ifdef __cplusplus
}
#endif
#endif
