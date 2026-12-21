#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "RENDER/STARTSESSIONTHREADS.H"

void StartBootstrapThread(void);
#include "COMMON/GAME_SESSION.H"
void StartSessionThreads(void) {
    extern void UI_SequenceBegin(void); extern void UI_SequenceEnd(void);
    UI_SequenceBegin();
#line 8
    StartBootstrapThread();
}
