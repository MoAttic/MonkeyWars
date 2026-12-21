#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "RENDER/STARTSESSIONTHREADS.H"
#include "COMMON/GAME_SESSION.H"

/**
 * Opens the session sequence. The session runs from G_Tick, so no thread starts. The session stays disabled until
 * Game_Boot has brought up the frame ring.
 */
void StartSessionThreads(void) {
    extern void UI_SequenceBegin(void);
    UI_SequenceBegin();
    g_gameSession.enabled = 0;
}
