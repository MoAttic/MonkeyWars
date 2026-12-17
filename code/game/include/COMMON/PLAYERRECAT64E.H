#ifndef COMMON_PLAYERRECAT64E_H
#define COMMON_PLAYERRECAT64E_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"


struct PlayerItemInventoryView;
struct PlayerItemInventoryView {
    char pad[0x644];
    u8 flags[9];
    u8 count64D;
    u8 count64E;
};

struct HolderMultiIsPlayerItemAvailable;
struct PlayerItemInventoryView;

struct Flagged;
struct Flagged {
    u8 pad0[0x58];
    u32 flags;
};
struct Flagged;
struct MultiplayerAvailabilityItem;


struct ItemDef;
struct ItemDef {
    char pad[0x20];
    s16 type;
    s16 index;
};

struct ItemDef;
struct MultiplayerItemAvailabilityView;


struct ControllerPakDialogContext;
typedef struct ControllerPakDialogContext ControllerPakDialogContext;

struct GamePlayerListView;

struct PlayerFrontendCountOpenPlayerSlots;

struct ControllerPortView;
typedef struct ControllerPortView ControllerPortView;

struct ControllerPakDialogContext;

struct MultiplayerAvailabilityItem;
typedef struct MultiplayerAvailabilityItem MultiplayerAvailabilityItem;


struct Shared_PakMenu;




extern f32 g_playerItemAlphaScale[2];
extern f32 g_playerItemDisabledAlphaScale;

extern char g_debugVariableValueFormat[];
extern char g_debugVariableNamedFormat[];
extern char g_debugVariableUnnamedFormat[];
extern char g_debugVariableValueBuffer[];
extern char g_debugVariableLabelBuffer[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_PLAYERRECAT64E_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_PLAYERRECAT64E_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
