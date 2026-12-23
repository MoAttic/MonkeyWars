#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ACTORRECAT260_H
#define COMMON_ACTORRECAT260_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "MENU/MENU_BUILD_STATE.H"

struct Leaf;
struct Leaf {
    char pad[0x8E];
    u8 flag;
};

struct MenuPromptKindView;
struct MenuRules;
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Player_FormatPlayerResultScore(struct LayeredText *field, struct MenuRules *holder);
#endif
#endif
