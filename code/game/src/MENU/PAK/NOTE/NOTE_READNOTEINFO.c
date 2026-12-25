extern void Cache_ReleaseResource(void *, void *);
#include <string.h>
#include "MENU/PAK/pak_note_search.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "include_asm.h"
#include "stddef.h"
#include "COMMON/ENTRYRECAT0V3.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "input/in_pfs.h"

/* Writes a note to the Controller Pak on channel ch: refuses with -2 unless the pak is ready,
   takes the controller lock and, when the pak has no pending error, converts the extension and
   game name to pak font codes, allocates the note rounded up to whole 256-byte blocks through
   IN_PfsAllocateFile, writes the data through IN_PfsReadWriteFile,
   deletes the note again if the write fails, refreshes the pak state through Note_UpdateStatus and
   returns 0 or -1. */





extern void *g_controllerPakNoteLists;

extern u8 g_controllerPakFrontendState;

extern unsigned char g_controllerPakFilenameAlphabet[68];

extern void Control_ReadControllerStates(void);

extern void Control_ReleasePakLock(void);



/* Ports of the console, notes of a card, the codes of a name and the bytes of the card's 123 user pages. */
enum { PAK_CHANNELS = 4, PAK_NOTES = 16, PAK_NAME_CODES = 16, PAK_EXT_CODES = 3, PAK_NOTE_BYTES_MAX = 123 * 256 };

/* Tells whether a port is in range and its card is ready. */
static inline int pak_ready(s32 channel) {
    return channel >= 0 && channel < PAK_CHANNELS && g_controllerPakChannelStates[channel] == 3;
}

/* The cached note, or nullptr for a note out of range or with no cached directory. */
static inline NoteState *cached_note(s32 channel, s32 entry) {
    PakDirectory *directories = (PakDirectory *)g_controllerPakNoteLists;

    if (directories == 0 || entry < 0 || entry >= PAK_NOTES) {
        return 0;
    }
    return &directories[channel].notes[entry];
}

/* Decodes the count pak font codes at src into dst as text (codes from 0x42 up become '~', leading zero codes blanks),
   trims trailing blanks and terminates dst, which holds count + 1 bytes. */
static inline void Pak_DecodeNoteName(const u8 *src, u8 *dst, s32 count) {
    s32 i;
    s32 started = 0;

    for (i = 0; i < count; i++) {
        if (src[i] < 66) {
            if (src[i] == 0 && !started) {
                dst[i] = ' ';
            } else {
                dst[i] = g_controllerPakFilenameAlphabet[src[i]];
                started = 1;
            }
        } else {
            dst[i] = '~';
        }
    }
    dst[count] = 0;
    for (i = count - 1; i >= 0; i--) {
        if (dst[i] != ' ' && dst[i] != 0) {
            break;
        }
        dst[i] = 0;
    }
}

/* Saves data as a Controller Pak note on channel ch and verifies it: refuses with -2 unless the pak
   is ready, then up to four times writes the note through Note_CreateAndWriteNote with the g_pakCompanyCodeFixed
   company code, reads it back into a temporary buffer through an inlined note read, and stops when
   the bytes compare equal or deletes the note through Note_DeleteNote and retries, returning the
   write result. */



extern void **Cache_AllocateResource(s32, s32, s32, char *);

extern void Cache_DrainAndCompactResources(s32);


extern s32 Cache_GetResourceActivityState(void);

extern void Cache_SetResourceActivityState(unsigned int);

extern s32 Defs_CompareMemory(void *a, void *b, s32 size);

extern s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no, u8 *ext_name,
                         u8 *company, u8 *code);

extern s32 Note_DeleteNote(s32 ch, s32 index);

static inline s32 Note_ReadFileIntoBuffer(s32 ch, s32 file_no, void *dst, s32 size) {
    s32 result = 0;
    s32 blocks;
    void **handle;
    void *buf;

    blocks = (s32)(((u32)size + 0xFFu) & ~0xFFu);
    if (!pak_ready(ch)) {
        return -2;
    }
    if (Cache_GetResourceActivityState() == 0) {
        Cache_SetResourceActivityState(1);
    }
    handle = Cache_AllocateResource(0, blocks, 35, g_pakReadScratchNoteName);
    if (handle == NULL) {
        return -1;
    }
    buf = *handle;
    (void)Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    result = g_controllerPakChannelStatuses[ch];
    g_controllerPakFrontendState = 2;
    if (result == 0) {
        result = IN_PfsReadWriteFile(ch, file_no, 0, 0, blocks, (u8 *)buf);
        if (result != 0) {
            result = -1;
        }
        if (result == 0) {
            memcpy(dst, buf, (size_t)size);
        }
    }
    Control_ReleasePakLock();
    Cache_DrainAndCompactResources(0);
    Cache_ReleaseResource(0, (void *)handle);
    return result;
}

extern s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no, u8 *ext_name, u8 *company, u8 *code);

/* Reports note index of the Controller Pak on channel ch from the cached directory: refuses with -2
   unless the pak is ready, clears the exists flag for an empty slot, and otherwise returns its size
   in 256-byte blocks, its company and game codes as terminated byte strings (3 and 5 bytes), and its game
   name and extension decoded from pak font codes with trailing blanks trimmed (17 and 4 bytes). */
s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, u8 *name, u8 *ext, s32 *size, u8 *company,
                  u8 *code) {
    const NoteState *note = pak_ready(ch) ? cached_note(ch, index) : 0;

    if (note == 0) {
        return -2;
    }
    if (note->file_size == 0) {
        *exists = 0;
    } else {
        *exists = 1;
        *size = (s32)(note->file_size >> 8u);
        memcpy(company, &note->company_code, 2);
        memcpy(code, &note->game_code, 4);
        Pak_DecodeNoteName((const u8 *)note->game_name, name, PAK_NAME_CODES);
        Pak_DecodeNoteName((const u8 *)note->ext_name, ext, PAK_EXT_CODES);
        code[4] = 0;
        company[2] = 0;
    }
    return 0;
}

s32 Note_DeleteNote(s32 ch, s32 index) {
    extern s32 Note_UpdateStatus(s32 ch);
    const NoteState *note;
    s32 result = 0;

    if (!pak_ready(ch)) {
        return -2;
    }
    note = cached_note(ch, index);
    if (note == 0) {
        return -1;
    }
    (void)Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    result = g_controllerPakChannelStatuses[ch];
    g_controllerPakFrontendState = 2;
    if (result == 0) {
        result = IN_PfsDeleteFile(ch, note->company_code, note->game_code, (const u8 *)note->game_name,
                                  (const u8 *)note->ext_name);
        if (result != 0) {
            result = -1;
        }
        Note_UpdateStatus(ch);
    }
    Control_ReleasePakLock();
    return result;
}

s32 Note_SaveNote(s32 ch, s32 size, void *data, u8 *name, u8 *ext, u8 *code) {
    s32 result = 0;
    s32 file_no;
    void **handle;
    void *buf;
    s32 blocks;
    s32 tries;

    if (!pak_ready(ch)) {
        return -2;
    }
    if (size <= 0 || size > PAK_NOTE_BYTES_MAX) {
        return -1;
    }
    blocks = (s32)(((u32)size + 0xFFu) & ~0xFFu);
    handle = Cache_AllocateResource(0, blocks, 35, g_pakWriteScratchNoteName);
    if (handle == NULL) {
        return -1;
    }
    buf = *handle;
    for (tries = 0; tries < 4; tries++) {
        result = Note_CreateAndWriteNote(ch, size, data, name, &file_no, ext, RW_LOCALIZED_TEXT(((unsigned char *)(g_pakCompanyCodeFixed)), g_pakCompanyCodes, g_pakCompanyCodes, g_languageIndex), code);
        if (result != 0) {
            break;
        }
        if (Note_ReadFileIntoBuffer(ch, file_no, buf, blocks) == 0 && Defs_CompareMemory(buf, data, size) == 0) {
            break;
        }
        /* The note did not read back: the save has failed unless a later try succeeds. */
        result = -1;
        if (Note_DeleteNote(ch, file_no) != 0) {
            break;
        }
    }
    Cache_DrainAndCompactResources(0);
    Cache_ReleaseResource(0, (void *)handle);
    return result;
}

/* Searches the 16 notes of the Controller Pak on channel for one whose decoded game name equals name:
   stores its index in *noteIndex (when given) and returns 1, or returns 0 when none matches. */
s32 Note_FindNoteByName(void *name, s32 channel, s32 *noteIndex) {
    u8 decodedName[PAK_NAME_CODES + 1];
    s32 note;

    for (note = 0; note < PAK_NOTES; note++) {
        const NoteState *cached = pak_ready(channel) ? cached_note(channel, note) : 0;

        if (cached == 0) {
            return 0;
        }
        Pak_DecodeNoteName((const u8 *)cached->game_name, decodedName, PAK_NAME_CODES);
        if (strcmp((const char *)decodedName, (const char *)name) == 0) {
            if (noteIndex != NULL) {
                *noteIndex = note;
            }
            return 1;
        }
    }
    return 0;
}
