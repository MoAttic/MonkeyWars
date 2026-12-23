#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_PLAYERSETTINGS_H
#define MENU_PLAYERSETTINGS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct Body;
struct Character;
struct Controls;
struct Held;
struct Model;
struct Mount;
struct Profile;
struct Record;
struct Rider;
struct Shared_Body;
struct Shared_Model;
struct StateInfo;
struct TeamInfo;


struct PlayerProfileMenuContext;
typedef struct PlayerProfileMenuContext PlayerProfileMenuContext;


struct PlayerProfileMenuContext;
struct PlayerProfileMenuContext {
    char pad0[0x1C];
    void *owner;
#line 62
    void *widget;
#line 63
};


struct PlayerDialogMenuContext;
struct PlayerDialogMenuContext {
    char pad0[0x1C];
    void *selectionPlayer;
#line 89
};



extern float g_profileGameSpeedWrapLimit;

struct PlayerDialogMenuContext;
typedef struct PlayerDialogMenuContext PlayerDialogMenuContext;


#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
