#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/ACTORRECAT260.H"
#include "SYSTEM/DEFS.H"

#if defined(VERSION_EU) || defined(VERSION_EU_X)

#else
#endif
/* Formats the halfword g_playerResultHalfwordFields holds for the player Player_GetPlayerIndexDe identifies from the owner at offset
   0x1C of the second argument, player records being 150 bytes apart, into a field's text with the
   format g_fmtDec4PadDe four bytes before the length Menu_CountLineChars reports. Returns zero. */

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern struct LocalizedInputState g_playerViewRenderContext;
#else
#undef g_playerViewRenderContext
extern unsigned char g_playerViewRenderContext[];
#define g_playerViewRenderContext STORAGE_VIEW(g_playerViewRenderContext, char[])
#endif

extern char g_fmtDec4Pad[];
extern s32 Player_GetPlayerIndex(void *, void *);
extern s32 Menu_CountLineChars(LayeredText *);

s32 Player_FormatPlayerResultHalfword(LayeredText *field, struct MenuRules *holder) {

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    struct LocalizedInputState *players = &g_playerViewRenderContext;
    s32 player = Player_GetPlayerIndex(players, GUEST_PTR(holder->locked, void *));
#else
    s32 player = Player_GetPlayerIndex(g_playerViewRenderContext, GUEST_PTR(holder->locked, void *));
#endif

    s32 value = g_gameSettings.playerSettings[player].unknown02;
    char *text =

#if defined(VERSION_EU) || defined(VERSION_EU_X)
        (char *)field->text[players->language];
#else
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(*GUEST_GET(field->text, N64cGuestPtr *), char *);
#else
#line 44
        (char *)*field->text;
#endif
#line 45
#endif

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_playerMenuValueFormat, value);
#else
    Defs_FormatIntegerValue(text + (Menu_CountLineChars(field) - 4), g_fmtDec4Pad, value);
#endif
    return 0;
}
