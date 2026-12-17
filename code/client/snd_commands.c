/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_commands.h"
/* AUDIO_2/802591C0.CPP:232-271, qualified by original assembly
 * func_80258800_de.s:339-402. Both children precede the reset word. */
S_CommandResult S_StopExcept(S_CommandState *state, int key, const S_CommandHooks *hooks) {
    if (!hooks || !hooks->lock || !hooks->unlock)
        return S_COMMAND_MISSING_LOCK;
    hooks->lock(hooks->user);
    S_CommandResult result = S_COMMAND_OK;
    if (!hooks->stop_voices_except)
        result = S_COMMAND_MISSING_VOICES;
    else {
        hooks->stop_voices_except(hooks->user, key);
        if (!hooks->stop_emitters_except)
            result = S_COMMAND_MISSING_EMITTERS;
        else {
            hooks->stop_emitters_except(hooks->user, key);
            state->state_2b9c = 0;
        }
    }
    hooks->unlock(hooks->user);
    if (result == S_COMMAND_OK) {
        if (!hooks->stop_auxiliary)
            return S_COMMAND_MISSING_AUXILIARY;
        hooks->stop_auxiliary(hooks->user);
    }
    return result;
}

/* Original us-rev1 func_80258800_de.s:393-395 calls this after releasing
 * the main command lock. func_8025D1BC_de.s:14-46 reacquires it. */
S_CommandResult S_StopAuxiliary(S_CommandState *state, const S_AuxiliaryHooks *hooks) {
    if (!hooks || !hooks->lock || !hooks->unlock)
        return S_COMMAND_MISSING_LOCK;
    hooks->lock(hooks->user);
    S_CommandResult result = S_COMMAND_OK;
    if (state->auxiliary_state != 0 && state->auxiliary_state != 2) {
        state->auxiliary_state = 2;
        if (!hooks->select || !hooks->stop)
            result = S_COMMAND_MISSING_AUXILIARY_DRIVER;
        else {
            hooks->select(hooks->user, state->auxiliary_sample);
            hooks->stop(hooks->user);
        }
    }
    hooks->unlock(hooks->user);
    return result;
}

S_VoiceResult S_StopMasked(S_CommandState *state, uint32_t mask, const S_VoiceHooks *hooks) {
    S_VoiceResult result = S_StopVoicesMasked(&state->voices, mask, hooks);
    if (result != S_VOICES_OK)
        return result;
    (void)S_StopEmittersMasked(&state->emitters, mask);
    return S_VOICES_OK;
}
