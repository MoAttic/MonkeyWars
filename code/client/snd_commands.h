/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SND_COMMANDS_H
#define SND_COMMANDS_H
#include "client/snd_emitters.h"
#include "client/snd_voices.h"
#include <stdint.h>
typedef struct {
    S_VoiceOwner voice_owner;
    S_Voices voices;
    S_Emitters emitters;
    int32_t auxiliary_state; /* Original auxiliary+8, initialized by8025D158. */
    int16_t auxiliary_sample;
    int32_t state_2b9c; /* Original context word; consumer meaning unqualified. */
} S_CommandState;
typedef enum {
    S_COMMAND_OK,
    S_COMMAND_MISSING_LOCK,
    S_COMMAND_MISSING_VOICES,
    S_COMMAND_MISSING_EMITTERS,
    S_COMMAND_MISSING_AUXILIARY,
    S_COMMAND_MISSING_AUXILIARY_DRIVER
} S_CommandResult;
typedef struct {
    void *user;
    void (*lock)(void *user);
    void (*unlock)(void *user);
    void (*stop_voices_except)(void *user, int key);
    void (*stop_emitters_except)(void *user, int key);
    void (*stop_auxiliary)(void *user);
} S_CommandHooks;
/* Original8025E214 forwards to80258C0C; -1 stops all, other keys survive.
 * Native audio exclusion replaces the original queue semaphore. */
/* Caller holds native audio exclusion; original802589A8 orders voices before
 * emitters and leaves the auxiliary channel and command state unchanged. */
S_VoiceResult S_StopMasked(S_CommandState *state, uint32_t mask, const S_VoiceHooks *hooks);
S_CommandResult S_StopExcept(S_CommandState *state, int key, const S_CommandHooks *hooks);
typedef struct {
    void *user;
    void (*lock)(void *user);
    void (*unlock)(void *user);
    void (*select)(void *user, int16_t sample);
    void (*stop)(void *user);
} S_AuxiliaryHooks;
S_CommandResult S_StopAuxiliary(S_CommandState *state, const S_AuxiliaryHooks *hooks);
#endif
