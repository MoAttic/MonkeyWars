#include "PORT/STORAGE_VIEW.H"
#include "PORT/PTR_OPS.H"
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
    void *owner;
#line 25
};
struct SceneMaskLabelItem;
struct SceneMaskLabelItem {
    char pad0[8];
    u32 flags;
    char padC[8];
    void *table;
#line 32
};

struct SceneMaskLabelItem;
typedef struct SceneMaskLabelItem SceneMaskLabelItem;

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Items_FormatPackedGameOption(struct LayeredText *field);
#endif

extern void *g_packedGameOptionZeroText[];
extern void *g_packedGameOptionSixteenText[];
extern char g_fmtDec2Pad[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
