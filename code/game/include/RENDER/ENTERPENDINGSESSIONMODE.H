#ifndef RENDER_ENTERPENDINGSESSIONMODE_H
#define RENDER_ENTERPENDINGSESSIONMODE_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT26DD8.H"
extern void Session_EnterPendingSessionMode(struct GameSession *gameSession);

/* The key every session mode entry keeps when it stops all audio. The cartridge keeps none (-1), so a menu image whoosh
 * started just before a mode change is cut two frames into mode 20. Enhanced keeps the whoosh so it plays to its end
 * over the Title fade, the match start and the pause exits. */
#include "ui/menu_cues.h"
#define SOUND_MODE_ENTRY_KEPT_KEY ((intptr_t)menu_cue(MENU_ACT_WHOOSH))
#endif
