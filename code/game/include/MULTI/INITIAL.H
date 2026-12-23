#include "PORT/PTR_OPS.H"
#line 1
#ifndef MULTI_INITIAL_H
#define MULTI_INITIAL_H
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"

struct TypedMenuVariableView {
    char pad[0x14];
    void *variable;
#line 31
};
extern s32 Initial_RequestTransitionWithPakDisabled(void *unused0, MenuBuildState *dialog);
extern s32 Initial_OpenDialogAfterTimerReset(void *unused0, MenuBuildState *dialog);
extern void Initial_ProbeMenuControllerPak(MenuBuildState *menu);
extern s32 Initial_OpenDialogWithControllerPak(void *unused0, MenuBuildState *dialog);
extern void Initial_EnableMenuControllerPak(void *menu);

extern s32 Initial_ReturnSuccess(void);
extern void Initial_SelectInitialController(void *unused0, CPlayerPool *menu);
extern s32 Initial_RequestSessionTransition(void);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
