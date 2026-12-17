#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/MENURECAT24.H"
#include "MENU/PAK_PROFILE_PROMPT_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAK_MENU.H"
#include "TYPES.H"
#include "MENU/PAK/SNAPSHOT_HANDLEMENUACTION.H"
#include "SYSTEM/DEFS.H"

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/SHARED_GAMESLOT.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakDefaultNoteNamesLocalized[];
#else
#line 14
extern char *g_pakDefaultNoteNamesLocalized[];
#endif
extern char *g_pakEmptyNoteNamesLocalized_eu[];
extern u8 *g_pakSpaceLabelScannedLocalized_eu[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSnapshotGameNames[];
#else
#line 17
extern char *g_pakSnapshotGameNames[];
#endif
extern char g_pakOverwriteNoteDialogResource_eu[];
#if __SIZEOF_POINTER__ > 4
#define ENTRY_TEXT(e) (GUEST_GET(GUEST_GET((e)->text, N64cGuestPtr *)[g_languageIndex], u8 *))
#else
#line 19
#define ENTRY_TEXT(e) ((e)->text[g_languageIndex])
#endif
#line 20
#define PAK_HEADER_376C g_pakSpaceLabelScannedLocalized_eu
#else
#if __SIZEOF_POINTER__ > 4
#define ENTRY_TEXT(e) (GUEST_GET(*GUEST_GET((e)->text, N64cGuestPtr *), u8 *))
#else
#line 22
#define ENTRY_TEXT(e) (*(e)->text)
#endif
#line 23
#define PAK_HEADER_376C (&g_pakSpaceLabelScannedText)
#endif
extern s32 g_pakUseScannedChannel;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakDefaultNoteNameFixed;
#else
#line 39
extern char *g_pakDefaultNoteNameFixed;
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakEmptyNoteNameFixed;
#else
#line 41
extern char *g_pakEmptyNoteNameFixed;
#endif

extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, u8 *name, u8 *ext, s32 *size,
                         char *companyCode, char *gameCode);

extern s32 Note_ContainsInvalidNameByte(u8 *name, s32 size);

extern void XPlus_CopyString(u8 *dst, char *src);

/* Native resident constant storage; absolute access symbols retain their addresses. */
#if defined(VERSION_US)

#elif defined(VERSION_US_REV1)

#elif defined(VERSION_DE)

#endif

extern s32 g_worldSnapshotNoteBytes;

extern Digits k_pakDigitsInitial;

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSpaceLabelText;
#else
#line 63
extern u8 *g_pakSpaceLabelText;
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakSpaceLabelScannedText;
#else
#line 65
extern u8 *g_pakSpaceLabelScannedText;
#endif

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_unlockedLevelResultLabel;
#else
#line 67
extern u8 *g_unlockedLevelResultLabel;
#endif

extern s32 Note_GetFreePages(s32 ch, s32 *freeSpace);

extern u32 Note_BytesToPakPages(u32 size);

static inline int space_required(int size) {size += 1552; return Note_BytesToPakPages(size);}

#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, char [])
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#define PAK_OVERWRITE_NOTE_DIALOG g_pakOverwriteNoteDialogResource_eu
#else
#define PAK_OVERWRITE_NOTE_DIALOG g_pakOverwriteNoteDialogResource
#endif

extern char g_pakOverwriteNoteDialogResource[];

extern s32 Snapshot_CheckStatusPrompt(Shared_PakMenu *menu, s32 ch, s32 mode);

extern s32 Snapshot_SaveControllerRecord(s32 unused, Shared_PakMenu *menu, s32 unusedEvent);

extern s32 Snapshot_SaveSnapshotAndClose(void *unusedEventSource, Shared_PakMenu *menu);

extern int Note_GetNoteGameName(s32 ch, s32 note, char **state);

extern void Note_DecodeNoteText(void *state, char *name, s32 size);


extern void Menu_OpenDialog(char *, char *, int, int, int);

extern void Note_ProbeStatus(s32 ch);

extern s32 Note_GetStatus(s32 ch);

static inline void pickChannel(Shared_PakMenu *menu, s32 *ch)
{
    if (g_pakUseScannedChannel != 0) {
        *ch = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        *ch = GUEST_GET(menu->owner, PakMenuSlot *)->controllerPort;
#else
#line 94
        *ch = menu->owner->controllerPort;
#endif
#line 95
    }
}

static inline s32 findNote(s32 ch, s32 *found)
{
    char name[16];
    char *state;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    char *game = GUEST_GET(g_pakSnapshotGameNames[g_languageIndex], char *);
#else
#line 103
    char *game = g_pakSnapshotGameNames[g_languageIndex];
#endif
#else
#if __SIZEOF_POINTER__ > 4
    char *game = GUEST_GET(g_pakSnapshotGameNameFixed, char *);
#else
#line 105
    char *game = g_pakSnapshotGameNameFixed;
#endif
#endif
    s32 i;

    g_controllerPakOverwriteNoteIndex = -1;
    for (i = 0; i < 16; i++) {
        if (Note_GetNoteGameName(ch, i, &state) != 0) continue;
        Note_DecodeNoteText(state, name, 16);
        if (XPlus_CompareStrings(name, game) == 0) {
            if (found != 0) {
                *found = i;
            }
            return 1;
        }
    }
    return 0;
}

s32 Snapshot_UpdateNoteLabel(PakNoteTextEntry *entry, PakNotesMenu *menu) {
    u8 name[16];
    u8 ext[8];
    char companyCode[8];
    char gameCode[8];
    s32 exists;
    s32 size;
    s32 ch;
    s32 result;
    s32 more;
    s32 i;
    u8 *dst;
    u8 c;
    s32 index;
    char **placeholder;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Shared_Game *game;
#endif

    c = ' ';
    index = entry->id - 3;
    if (g_pakMenuPromptAccepted != 0) {
        return 0;
    }
    if (g_pakUseScannedChannel != 0) {
        ch = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        ch = GUEST_GET(menu->owner, PakMenuSlot *)->controllerPort;
#else
#line 150
        ch = menu->owner->controllerPort;
#endif
#line 151
    }
    result = Note_ReadNoteInfo(ch, index, &exists, name, ext, &size, companyCode, gameCode);
    if (exists != 0 && result == 0) {
        if (Note_ContainsInvalidNameByte(name, 16) != 0) {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyString(name, GUEST_GET(g_pakDefaultNoteNamesLocalized[g_languageIndex], char *));
#else
#line 156
            XPlus_CopyString(name, g_pakDefaultNoteNamesLocalized[g_languageIndex]);
#endif
#else
#if __SIZEOF_POINTER__ > 4
            XPlus_CopyString(name, GUEST_GET(g_pakDefaultNoteNameFixed, char *));
#else
#line 158
            XPlus_CopyString(name, g_pakDefaultNoteNameFixed);
#endif
#endif
        }
    } else {
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        game = &g_gameSettings;
        XPlus_CopyString(name, g_pakEmptyNoteNamesLocalized_eu[game->language]);
        XPlus_CopyString(ext, g_pakEmptyNoteNamesLocalized_eu[game->language]);
#else
#if __SIZEOF_POINTER__ > 4
        XPlus_CopyString(name, GUEST_GET(g_pakEmptyNoteNameFixed, char *));
        XPlus_CopyString(ext, GUEST_GET(g_pakEmptyNoteNameFixed, char *));
#else
#line 166
        placeholder = &g_pakEmptyNoteNameFixed;
        XPlus_CopyString(name, *placeholder);
        XPlus_CopyString(ext, *placeholder);
#endif
#endif
        size = 0;
    }
    more = 1;
    dst = ENTRY_TEXT(entry);
    dst += 3;
    for (i = 0; i < 16; i++) {
        if (more) {
            c = name[i];
        }
        if (c == 0) {
            more = 0;
            c = ' ';
        }
        *dst++ = c;
    }
    more = 1;
    dst++;
    for (i = 0; i < 4; i++) {
        if (more) {
            c = ext[i];
        }
        if (c == 0) {
            more = 0;
            c = ' ';
        }
        *dst++ = c;
    }
    *dst += 2;
    Defs_FormatIntegerValue(dst, g_pakFormatInt3, size);
    return 0;
}

s32 Snapshot_UpdateSpaceLabel(PakNoteTextEntry *entry, PakStatusPakSaveMenu *menu) {
    Digits digits;
    s32 freeSpace;
    s32 ch;
    s32 need;
    s32 result;
    u8 *text;
    u8 **header;
    char *format;
    Digits *buffer;

    if (g_pakUseScannedChannel != 0) {
        ch = g_introSelectedItem;
    } else {
#if __SIZEOF_POINTER__ > 4
        ch = GUEST_GET(menu->slot, PakMenuSlot *)->controllerPort;
#else
#line 217
        ch = menu->slot->controllerPort;
#endif
#line 218
    }
    digits = k_pakDigitsInitial;
    buffer = &digits;
    if (g_pakSaveMenuActiveDe != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(entry->text, &g_pakSpaceLabelText);
#else
#line 222
        entry->text = &g_pakSpaceLabelText;
#endif
#line 223
        if (Note_GetFreePages(ch, &freeSpace) == 0) {
            if (g_pakProfileLoadMode_de) need=Note_BytesToPakPages(24); else need=space_required(g_worldSnapshotNoteBytes);
            text = ENTRY_TEXT(entry);
            Defs_FormatIntegerValue(digits.c, g_pakFormatInt3, freeSpace);
            text += 14;
            *text++ = digits.c[0];
            *text++ = digits.c[1];
            *text = digits.c[2];
            Defs_FormatIntegerValue(digits.c, g_pakFormatInt3, need);
            text += 15;
            *text++ = digits.c[0];
            *text = digits.c[1];
            text[1] = digits.c[2];
        }
    } else if (g_pakUseScannedChannel != 0) {
#if __SIZEOF_POINTER__ > 4
        header = (u8 **)PAK_HEADER_376C;
#else
#line 238
        header = PAK_HEADER_376C;
#endif
        goto fill;
    } else if (g_pakProfileLoadActive != 0) {
#if __SIZEOF_POINTER__ > 4
        header = (u8 **)&g_pakSpaceLabelText;
#else
#line 241
        header = &g_pakSpaceLabelText;
#endif
    fill:
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(entry->text, header);
#else
#line 243
        entry->text = header;
#endif
#line 244
        result = Note_GetFreePages(ch, &freeSpace);
        need = Note_BytesToPakPages(g_worldSnapshotNoteBytes + 1552);
        text = ENTRY_TEXT(entry);
        if (result == 0) {
            text += 14;
            format = g_pakFormatInt3;
            Defs_FormatIntegerValue(buffer->c, format, freeSpace);
            *text++ = digits.c[0];
            *text++ = digits.c[1];
            *text = digits.c[2];
            Defs_FormatIntegerValue(buffer->c, format, need);
            text += 15;
            *text++ = digits.c[0];
            *text = digits.c[1];
            text[1] = digits.c[2];
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(entry->text, &g_unlockedLevelResultLabel);
#else
#line 261
        entry->text = &g_unlockedLevelResultLabel;
#endif
#line 262
    }
    return 0;
}

s32 Snapshot_HandleMenuAction(s32 unused, Shared_PakMenu *menu, s32 unusedEvent)
{
    s32 ch = 0;
    s32 use;
    s32 next;
    s32 tries;
    s32 hasNote;
    s32 c;

    if (g_pakSaveMenuActiveDe != 0) {
        pickChannel(menu, &ch);
    }
    if (g_pakUseScannedChannel != 0) {
        use = g_introSelectedItem;
    } else {
        use = ch;
    }
    if (Snapshot_CheckStatusPrompt(menu, use, 0) != 0) {
        g_pakMenuPromptAccepted = 1;
        return 1;
    }
    if (g_pakProfileLoadMode_de != 0) {
        if (g_pakSaveMenuActiveDe != 0) {
            Snapshot_SaveControllerRecord(unused, menu, unusedEvent);
            return 1;
        }
    } else if (g_pakSaveMenuActiveDe != 0) {
        hasNote = findNote(use, &g_controllerPakOverwriteNoteIndex);
        if (hasNote != 0 && g_controllerPakOverwriteNoteIndex >= 0 && g_controllerPakOverwriteNoteIndex < 16) {
#if __SIZEOF_POINTER__ > 4
            Menu_OpenDialog(g_matchEndingTeamWheelClose, PAK_OVERWRITE_NOTE_DIALOG, GUEST_GET_WORD(menu->player), GUEST_GET_WORD(menu->owner), GUEST_WORD(int, g_pakAlternateReadyDialogResource));
#else
#line 295
            Menu_OpenDialog(g_matchEndingTeamWheelClose, PAK_OVERWRITE_NOTE_DIALOG, GUEST_WORD(int, menu->player), GUEST_WORD(int, menu->owner), GUEST_WORD(int, g_pakAlternateReadyDialogResource));
#endif
#line 296
            return 1;
        }
#if __SIZEOF_POINTER__ > 4
        Snapshot_SaveSnapshotAndClose(GUEST_PTR(unused, void *), menu);
#else
#line 298
        Snapshot_SaveSnapshotAndClose((void *)unused, menu);
#endif
#line 299
        return 1;
    }
    if (g_pakUseScannedChannel != 0) {
        next = 0;
        if (g_introSelectedItem != -1) {
            next = g_introSelectedItem + 1;
            if (next >= 4) {
                next = 0;
            }
        }
        for (tries = 0; tries < 4; tries++) {
            Note_ProbeStatus(next);
            if (Note_GetStatus(next) != -2) {
                break;
            }
            next++;
            if (next >= 4) {
                next = 0;
            }
        }
        if (tries == 4) {
            next = -1;
        }
        g_introSelectedItem = next;
        if (next == -1) {
            g_pakRecheckRequested = g_pakMenuPromptAccepted = 1;
            return 1;
        }
        if (g_pakUseScannedChannel != 0) {
            c = g_introSelectedItem;
        } else {
#if __SIZEOF_POINTER__ > 4
            c = GUEST_GET(menu->owner, PakMenuSlot *)->controllerPort;
#else
#line 330
            c = menu->owner->controllerPort;
#endif
#line 331
        }
        ch = c;
        if (Snapshot_CheckStatusPrompt(menu, c, 0) != 0) {
            g_pakMenuPromptAccepted = 1;
            return 1;
        }
        Snapshot_MarkSaveNotes(menu);
    }
    return 0;
}
