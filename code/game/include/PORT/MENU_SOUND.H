#ifndef PORT_MENU_SOUND_H
#define PORT_MENU_SOUND_H
/**
 * @module The one sound the game side of a menu starts: the whoosh of a change that covers the picture. ui/menu_cues.h names it,
 * and the screens sound everything else themselves.
 */
#include <stdint.h>

#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/menu_cues.h"

/**
 * Sounds a change that covers the picture, heard by every player alike.
 * @param go The change.
 * @param voice Receives the handle of the voice, 0 when none sounds. nullptr for a caller that needs none.
 * @return MOTECH_OK, also in a run with no audio, or the refusal of the cue.
 */
static inline int G_MenuGoSound(MenuGo go, uint32_t *voice) {
    const MenuAct act = menu_transition(go).act;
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
