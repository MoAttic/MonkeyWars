#ifndef PORT_MENU_SOUND_H
#define PORT_MENU_SOUND_H
/**
 * @module The one way the game side of a menu sounds an act of ui/menu_cues.h.
 */
#include <stdint.h>

#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/menu_cues.h"

/**
 * Sounds an act of a menu, heard by every player alike.
 * @param act The act.
 * @param voice Receives the handle of the voice, 0 when none sounds. nullptr for a caller that needs none.
 * @return MOTECH_OK, also in a run with no audio, or the refusal of the cue.
 */
static inline int G_MenuSound(MenuAct act, uint32_t *voice) {
    const S_EventSource flat = {
        .gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false, .ui = true};
    if (voice != nullptr) {
        *voice = 0;
    }
    if (act == MENU_ACT_NONE) {
        return MOTECH_OK;
    }
    const int status = S_EventPlay(menu_cue(act), &flat, voice);
    return status == MOTECH_ERR_CONTRACT ? MOTECH_OK : status; /* the answer when no audio device is open */
}

#endif
