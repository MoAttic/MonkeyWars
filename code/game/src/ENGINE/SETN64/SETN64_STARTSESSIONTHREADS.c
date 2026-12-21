#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "RENDER/SETN64_STARTSESSIONTHREADS.H"

s32 SetN64_StartBootstrapThread(void);
#include "COMMON/GAME_SESSION.H"
void SetN64_StartSessionThreads(void) {
    extern void UI_SequenceBegin(void); extern void UI_SequenceEnd(void);
    UI_SequenceBegin();
#line 8
    SetN64_StartBootstrapThread();
}
