#include "include_asm.h"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/PAKINTERFACE_GETRECORDSNOTESIZE.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakDefaultNoteNameFixed;
#else
#line 9
extern char *g_pakDefaultNoteNameFixed;
#endif

extern char s_pakNoteSizeFormatEuropean[];

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern char s_pakNoteExtendedLabelFormatEuropean[], s_pakNoteLabelFormatEuropean[];
#else
extern char g_noteInfoIntFormat[];

#endif
extern s32 Note_ReadNoteInfo(s32, s32, s32 *, char *, u8 *, s32 *, char *, char *);
extern s32 Note_ContainsInvalidNameByte(char *, s32);
extern void XPlus_CopyString(char *, char *);
extern int XStdio_FormatBuffer(void *, const char *, ...);
extern s32 Note_GetFreePages(s32, s32 *);
extern u32 Note_BytesToPakPages(u32);
extern void PAKInterface_RefreshPlayerPanel(s32);
extern void PAKInterface_ScrollNoteList(s32, s32);

/* Builds a player's controller pak note list: each of the sixteen notes gets its name (a default when unnamed), its size and a numbered label with the extension when it has one, or empty entries once the pak cannot be read; then the free and used page counts are formatted into their menu items, and on any read failure the slot is marked failed instead of opening the note menu. */
#if defined(VERSION_DE)
enum { PAK_RESOURCE_2D7 = 750, PAK_RESOURCE_2D8 = 749, PAK_RESOURCE_2DB = 746, PAK_RESOURCE_2DC = 745, PAK_RESOURCE_2DD = 747 };
#elif defined(VERSION_EU)

extern u8 g_gameSettings[];

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakDefaultNoteNamesLocalized[], g_slotSelectionTextReferenceShared7[];
#else
#line 35
extern char *g_pakDefaultNoteNamesLocalized[], *g_slotSelectionTextReferenceShared7[];
#endif
enum { PAK_RESOURCE_2D7 = 727, PAK_RESOURCE_2D8 = 728, PAK_RESOURCE_2DB = 731, PAK_RESOURCE_2DC = 732, PAK_RESOURCE_2DD = 733 };
#elif defined(VERSION_EU_X)

extern u8 g_gameSettings[];

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakUnnamedNoteTextsEuX[], g_slotSelectionTextReferenceShared6[];
#else
#line 41
extern char *g_pakUnnamedNoteTextsEuX[], *g_slotSelectionTextReferenceShared6[];
#endif

enum { PAK_RESOURCE_2D7 = 753, PAK_RESOURCE_2D8 = 751, PAK_RESOURCE_2DB = 754, PAK_RESOURCE_2DC = 755, PAK_RESOURCE_2DD = 756 };
#else
enum { PAK_RESOURCE_2D7 = 727, PAK_RESOURCE_2D8 = 728, PAK_RESOURCE_2DB = 731, PAK_RESOURCE_2DC = 732, PAK_RESOURCE_2DD = 733 };
#endif

#if !defined(VERSION_EU) && !defined(VERSION_EU_X)
#if !defined(RAGE_NO_SDK_AUDIO) || defined(RAGE_BOOT_IMAGE_SOURCE)
static const char controller_pak_note_label_format[] = "%d.%s.%s";
#else
extern const char controller_pak_note_label_format[];
#endif
#endif

void PAKInterface_LoadNoteList(s32 player)
{
    char name[24];
    u8 ext[8];
    char extra1[8];
    char extra2[8];
    s32 status;
    s32 size;
    s32 failed;
    s32 i;
    Label *item;
    s32 note_status;

#if defined(VERSION_EU) || defined(VERSION_EU_X)
    GameLocalizationState *settings;

#else
#endif
    failed = 0;
    for (i = 0; i < 16 && failed == 0; i++) {
        note_status = Note_ReadNoteInfo(player, i, &status, name, ext, &size, extra1, extra2);

#if defined(VERSION_EU) || defined(VERSION_EU_X)
        settings = (GameLocalizationState *)g_gameSettings;

#else
#endif
        if (note_status == 0) {
            if (status == 1) {
                if (Note_ContainsInvalidNameByte(name, 16) == 1) {
#if defined(VERSION_EU)
                    XPlus_CopyString(name, ((g_pakDefaultNoteNamesLocalized)[settings->language]));
#elif defined(VERSION_EU_X)
                    XPlus_CopyString(name, ((g_pakUnnamedNoteTextsEuX)[settings->language]));
#else
#if __SIZEOF_POINTER__ > 4
                    XPlus_CopyString(name, (GUEST_GET(g_pakDefaultNoteNameFixed, char *)));
#else
#line 91
                    XPlus_CopyString(name, (g_pakDefaultNoteNameFixed));
#endif
#endif
                }
#if __SIZEOF_POINTER__ > 4
                XPlus_CopyString(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].name, name);
#else
#line 94
                XPlus_CopyString(g_pakProfileScreenState->players[player].noteTexts[i].name, name);
#endif
#if __SIZEOF_POINTER__ > 4
                XStdio_FormatBuffer(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].size,
#else
#line 95
                XStdio_FormatBuffer(g_pakProfileScreenState->players[player].noteTexts[i].size,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
s_pakNoteSizeFormatEuropean,
#else
g_noteInfoIntFormat,
#endif
 size);
                if (ext[0] != 0) {
#if __SIZEOF_POINTER__ > 4
                    XStdio_FormatBuffer(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].label,
#else
#line 103
                    XStdio_FormatBuffer(g_pakProfileScreenState->players[player].noteTexts[i].label,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
s_pakNoteExtendedLabelFormatEuropean,
#else
controller_pak_note_label_format,
#endif
 i + 1,
#if __SIZEOF_POINTER__ > 4
                                  GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].name, ext);
#else
#line 110
                                  g_pakProfileScreenState->players[player].noteTexts[i].name, ext);
#endif
                    continue;
                }
                goto numbered;
            }
        } else {
            failed = 1;
        }
#if defined(VERSION_EU)
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].name, ((g_slotSelectionTextReferenceShared7)[settings->language]));
#else
#line 119
        XPlus_CopyString(g_pakProfileScreenState->players[player].noteTexts[i].name, ((g_slotSelectionTextReferenceShared7)[settings->language]));
#endif
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].name, ((g_slotSelectionTextReferenceShared6)[settings->language]));
#else
#line 121
        XPlus_CopyString(g_pakProfileScreenState->players[player].noteTexts[i].name, ((g_slotSelectionTextReferenceShared6)[settings->language]));
#endif
#else
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].name, ((char *)GUEST_GET(g_slotSelectionTextReferenceShared1[0], void *)));
#else
#line 123
        XPlus_CopyString(g_pakProfileScreenState->players[player].noteTexts[i].name, ((char *)g_slotSelectionTextReferenceShared1[0]));
#endif
#endif
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].size,
#else
#line 125
        XStdio_FormatBuffer(g_pakProfileScreenState->players[player].noteTexts[i].size,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
s_pakNoteSizeFormatEuropean,
#else
g_noteInfoIntFormat,
#endif
 0);
    numbered:
#if __SIZEOF_POINTER__ > 4
        XStdio_FormatBuffer(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].label,
#else
#line 133
        XStdio_FormatBuffer(g_pakProfileScreenState->players[player].noteTexts[i].label,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
s_pakNoteLabelFormatEuropean,
#else
s_pakNoteSizeFormatEuropean,
#endif
 i + 1,
#if __SIZEOF_POINTER__ > 4
                      GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].noteTexts[i].name);
#else
#line 140
                      g_pakProfileScreenState->players[player].noteTexts[i].name);
#endif
    }
    if (failed == 0) {
        /* the hub EC30 returns the item view; Label is this unit's text-bearing view of it */
#if __SIZEOF_POINTER__ > 4
        item = (Label *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *), PAK_RESOURCE_2D8);
#else
#line 144
        item = (Label *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget, PAK_RESOURCE_2D8);
#endif
        if (Note_GetFreePages(player, &size) == 0) {
#if __SIZEOF_POINTER__ > 4
            XStdio_FormatBuffer(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].freeText,
#else
#line 146
            XStdio_FormatBuffer(g_pakProfileScreenState->players[player].freeText,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
s_pakNoteSizeFormatEuropean,
#else
g_noteInfoIntFormat,
#endif
 size);
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(item->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].freeText);
#else
#line 153
            item->text = g_pakProfileScreenState->players[player].freeText;
#endif
#line 154
#if __SIZEOF_POINTER__ > 4
            item = (Label *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *), PAK_RESOURCE_2D7);
#else
#line 154
            item = (Label *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget, PAK_RESOURCE_2D7);
#endif
            size = PAKInterface_GetRecordsNoteSize();
#if __SIZEOF_POINTER__ > 4
            XStdio_FormatBuffer(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].usedText,
#else
#line 156
            XStdio_FormatBuffer(g_pakProfileScreenState->players[player].usedText,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
s_pakNoteSizeFormatEuropean,
#else
g_noteInfoIntFormat,
#endif
 Note_BytesToPakPages(size));
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(item->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].usedText);
#else
#line 163
            item->text = g_pakProfileScreenState->players[player].usedText;
#endif
#line 164
        } else {
            failed = 1;
        }
    }
    if (failed == 1) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = failed;
#else
#line 169
        g_pakProfileScreenState->players[player].state = failed;
#endif
        PAKInterface_RefreshPlayerPanel(player);
        return;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].slot = -1;
#else
#line 173
    g_pakProfileScreenState->players[player].slot = -1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].scroll = 0;
#else
#line 174
    g_pakProfileScreenState->players[player].scroll = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].labels[0], Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *), PAK_RESOURCE_2DB));
#else
#line 175
    g_pakProfileScreenState->players[player].labels[0] = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget, PAK_RESOURCE_2DB);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].labels[1], Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *), PAK_RESOURCE_2DC));
#else
#line 176
    g_pakProfileScreenState->players[player].labels[1] = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget, PAK_RESOURCE_2DC);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].labels[2], Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *), PAK_RESOURCE_2DD));
#else
#line 177
    g_pakProfileScreenState->players[player].labels[2] = Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget, PAK_RESOURCE_2DD);
#endif
    PAKInterface_ScrollNoteList(player, 1);
}
