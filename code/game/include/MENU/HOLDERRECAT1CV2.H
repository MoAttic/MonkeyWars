#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_HOLDERRECAT1CV2_H
#define MENU_HOLDERRECAT1CV2_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"
struct PlayerSettingsTextHolder;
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

s32 Items_FormatPackedGameOption(struct LayeredText *field);

extern void *g_packedGameOptionZeroText[];
extern void *g_packedGameOptionSixteenText[];
extern char g_fmtDec2Pad[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
