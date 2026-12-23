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
struct Shared_Profile;
struct StateInfo;
struct TeamInfo;
struct MenuCMenuProfileUpdatePlayerAnimationChoice;
struct MenuCMenuProfileUpdatePlayerAnimationChoice {
    char pad[0x1C];
    void *player;
#line 48
    void *input;
};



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


struct GameSpeedMenuValue;
struct GameSpeedMenuValue {
    unsigned char padding_0[32];
    void *input;
};

struct PlayerDialogMenuContext;
struct PlayerDialogMenuContext {
    char pad0[0x1C];
    void *selectionPlayer;
#line 89
};



extern float g_profileGameSpeedWrapLimit;

struct ProfileModeMenuContext;
typedef struct ProfileModeMenuContext ProfileModeMenuContext;

struct PlayerDialogMenuContext;
typedef struct PlayerDialogMenuContext PlayerDialogMenuContext;


struct Shared_PakMenu;


struct ProfileOptions;
struct ProfileOptions {
    u8 pad0[0x7B];
    s8 profileMode;
};

struct ProfileOptions;
struct ProfileModeMenuContext;
struct ProfileModeMenuContext {
    u8 pad0[0x1C];
    void *selectionPlayer;
#line 128
};






struct MenuCMenuProfileUpdatePlayerAnimationChoice;
typedef struct MenuCMenuProfileUpdatePlayerAnimationChoice MenuCMenuProfileUpdatePlayerAnimationChoice;





struct ProfileOptions;
typedef struct ProfileOptions ProfileOptions;

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
