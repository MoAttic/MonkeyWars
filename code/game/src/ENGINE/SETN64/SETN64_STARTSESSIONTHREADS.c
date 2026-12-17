#include "COMMON/SESSIONHANDLERROW.H"
#include "TYPES.H"
#include "RENDER/SETN64_STARTSESSIONTHREADS.H"

s32 SetN64_StartBootstrapThread(void);
#include "COMMON/GAME_SESSION.H"
void SetN64_StartSessionThreads(void) {
#if RAGE_NATIVE_SETTINGS
    extern void n64c_menu_sequence_begin(void); extern void n64c_menu_sequence_end(void);
    n64c_menu_sequence_begin();
#endif
#line 8
    SetN64_StartBootstrapThread();
}
