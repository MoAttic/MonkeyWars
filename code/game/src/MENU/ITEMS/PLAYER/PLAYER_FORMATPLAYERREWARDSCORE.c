#include "PORT/STORAGE_VIEW.H"
#include "SYSTEM/DEFS.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/ACTORRECAT260.H"

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "SYSTEM/DEFS.H"
extern Shared_MenuData g_playerViewRenderContext;
extern s16 g_playerRewardScoreFields[];

s32 Player_FormatPlayerRewardScore(LayeredText *field, struct MenuRules *holder) {
    Shared_MenuData *players = &g_playerViewRenderContext;
    s32 player = Player_GetPlayerIndex(players, GUEST_PTR(holder->locked, void *));
    s32 value = g_playerRewardScoreFields[player * 75];
    char *text = (char *)field->text[players->game.language];
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_playerMenuValueFormat, value);
    return 0;
}
#endif

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
/* Formats the halfword g_playerRewardScoreFieldsDe holds for the player Player_GetPlayerIndexDe identifies from the owner at offset
   0x1C of the second argument, player records being 150 bytes apart, into a field's text with the
   format g_fmtDec4PadDe four bytes before the length Menu_CountLineChars reports. Returns zero. */

#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
extern char g_fmtDec4Pad[];
extern s32 Player_GetPlayerIndex(void *, void *);
extern s32 Menu_CountLineChars(LayeredText *);

s32 Player_FormatPlayerRewardScore(LayeredText *field, struct Holder *holder) {
#if __SIZEOF_POINTER__ > 4
    s32 player = Player_GetPlayerIndex(g_playerViewRenderContext, GUEST_GET(holder->owner, void *));
    s32 value = g_gameSettings.playerSettings[player].score;
    char *text = GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 38
    s32 player = Player_GetPlayerIndex(g_playerViewRenderContext, holder->owner);
    s32 value = g_gameSettings.playerSettings[player].score;
    char *text = (char *)*field->text;
#endif
#line 41

    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_fmtDec4Pad, value);
    return 0;
}
#endif
