#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_HOLDERRECAT1CV2_H
#define MENU_HOLDERRECAT1CV2_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"
/* A player's option record: the record an owner holds at 0x5D8, or the defaults g_playerPartnerNameFallback. */
struct PlayerOptions;
struct PlayerOptions {
    char text[121]; /* +0x00: shown as the name when there is no owner */
    u8 option79;
    u8 option7A;
    s8 option7B;
    u8 option7C;
    u8 option7D;
    u8 option7E;
    char pad7F[0x82 - 0x7F];
    u8 flag82;
};
extern unsigned char g_playerPartnerNameFallback[];
#define g_playerPartnerNameFallback STORAGE_VIEW(g_playerPartnerNameFallback, struct PlayerOptions)
struct PlayerSettingsTextHolder;
struct PlayerSettingsOwnerView;
struct PlayerSettingsTextHolder {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 24
    struct PlayerSettingsOwnerView *owner;
#endif
#line 25
};
struct SceneMaskLabelItem;
struct SceneMaskLabelItem {
    char pad0[8];
    u32 flags;
    char padC[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr table;
#else
#line 31
    void *table;
#endif
#line 32
};

struct SceneMaskLabelItem;
typedef struct SceneMaskLabelItem SceneMaskLabelItem;

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Items_FormatPackedGameOption(struct LayeredText *field);
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_packedGameOptionZeroText[];
#else
#line 55
extern u8 *g_packedGameOptionZeroText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_packedGameOptionSixteenText[];
#else
#line 56
extern u8 *g_packedGameOptionSixteenText[];
#endif
extern char g_fmtDec2Pad[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_HOLDERRECAT1CV2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_HOLDERRECAT1CV2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
