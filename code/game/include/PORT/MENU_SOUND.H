#ifndef PORT_MENU_SOUND_H
#define PORT_MENU_SOUND_H
/**
 * @module The one sound the game side of a menu starts: the whoosh of a change that covers the picture. The screens sound
 * everything else themselves, by their types.
 */
#include <stdint.h>

#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/menu_transition.h"

/**
 * Sounds the whoosh of a sweep, heard by every player alike.
 * @param voice Receives the handle of the voice, 0 when none sounds. nullptr for a caller that needs none.
 * @return MOTECH_OK, also in a run with no audio, or the refusal of the cue.
 */
static inline int G_MenuWhoosh(uint32_t *voice) {
    const S_EventSource flat = {
        .gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false, .ui = true};
    if (voice != nullptr) {
        *voice = 0;
    }
    const int status = S_EventPlay(MENU_SOUND_WHOOSH, &flat, voice);
    return status == MOTECH_ERR_CONTRACT ? MOTECH_OK : status; /* the answer when no audio device is open */
}

#endif
