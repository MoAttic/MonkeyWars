#include <string.h>
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "stddef.h"
#include "TYPES.H"
#include "MENU/PAK/NOTE_GETNOTEPAGECOUNT.H"
#include "input/in_pfs.h"
extern void Cache_ReleaseResource(void *cache, void *resource);

/* Loads a page-aligned resource into the selected device slot and reports the result. */






extern s8 g_controllerPakFrontendState;


extern void **Cache_AllocateResource(s32, s32, s32, void *);


extern void Cache_DrainAndCompactResources(s32);

extern void Cache_SetResourceActivityState(unsigned int);

extern s32 Cache_GetResourceActivityState(void);

extern void Control_ReadControllerStates(void);

extern void Control_ReleasePakLock(void);



/* For a player slot whose state g_controllerPakChannelStates is 3, writes its score (the first word of its 0x204-byte
   record in g_controllerPakNoteLists divided by 256, or 0 when the flag g_controllerPakChannelStatuses is set) and returns the flag;
   other states return -2. */




/* Refreshes a controller slot and resolves its pending device state. */
void Control_ReadControllerStates(void);

 /* extern */
 /* extern */
void Control_ReleasePakLock(void);

 /* extern */
s32 Note_UpdateStatus(s32);

/* Reports the address of the field at offset 0xE of entry j in record i of the table g_controllerPakNoteLists
   points to, returning zero, or returns -2 when record i's state in g_controllerPakChannelStates is not 3. */







/* Reports the address of the field at offset 0xA of entry j in record i of the table g_controllerPakNoteLists
   points to, returning zero, or returns -2 when record i's state in g_controllerPakChannelStates is not 3. */







/* Reports through the third argument the size in 256-byte units, per Note_BytesToPakPages, of entry j of
   record i in the table g_controllerPakNoteLists points to, returning zero, or returns -2 when record i's state in
   g_controllerPakChannelStates is not 3. */







extern u32 Note_BytesToPakPages(u32);

extern void *g_controllerPakNoteLists;

/* Ports of the console, notes of a card and the bytes of its 123 user pages. */
enum { PAK_CHANNELS = 4, PAK_NOTES = 16, PAK_NOTE_BYTES_MAX = 123 * 256 };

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

s32 Note_ReadNoteData(s32 slot, s32 noteIndex, void *destination, s32 length)
{
  s32 size;
  void **buf;
  void *addr;
  s32 result;
  if (!pak_ready(slot))
  {
    return -2;
  }
  if (noteIndex < 0 || noteIndex >= PAK_NOTES || length <= 0 || length > PAK_NOTE_BYTES_MAX)
  {
    return -1;
  }
  size = (s32)(((u32)length + 0xFFu) & ~0xFFu);
  if (Cache_GetResourceActivityState() == 0)
  {
    Cache_SetResourceActivityState(1);
  }
  buf = Cache_AllocateResource(0, size, 35, g_pakReadScratchNoteName);
  if (buf == NULL)
  {
    return -1;
  }
  addr = *buf;
  (void)Control_AcquireControllerLock(1);
  Control_ReadControllerStates();
  result = g_controllerPakChannelStatuses[slot];
  g_controllerPakFrontendState = 2;
  if (result == 0)
  {
    result = IN_PfsReadWriteFile(slot, noteIndex, 0, 0, size, ((u8 *)(addr)));
    if (result != 0)
    {
      result = -1;
    }
    if (result == 0)
    {
      memcpy(destination, addr, (size_t)length);
    }
  }
  Control_ReleasePakLock();
  Cache_DrainAndCompactResources(0);
  Cache_ReleaseResource(0, (void *)buf);
  return result;
}

/* Counts empty Controller Pak note slots on channel ch when the pak is ready and returns its error status, or -2 when not ready. */
s32 Note_CountFreeNotes(s32 ch, s32 *count) {
    s32 i;

    if (!pak_ready(ch)) {
        return -2;
    }
    *count = 0;
    if (g_controllerPakChannelStatuses[ch] == 0) {
        for (i = 0; i < PAK_NOTES; i++) {
            const NoteState *note = cached_note(ch, i);
            if (note == 0) {
                return -2;
            }
            if (note->file_size == 0) {
                (*count)++;
            }
        }
    }
    return g_controllerPakChannelStatuses[ch];
}

int Note_GetFreePages(int slot, int *score) {
    if (!pak_ready(slot)) {
        return -2;
    }
    if (g_controllerPakChannelStatuses[slot] == 0) {
        if (g_controllerPakNoteLists == 0) {
            return -2;
        }
        *score = ((PakDirectory *)(g_controllerPakNoteLists))[slot].free / 256;
    } else {
        *score = 0;
    }
    return g_controllerPakChannelStatuses[slot];
}

s32 Note_RepairIdIfNeeded(s32 channel) {
    s32 result;
    if (!pak_ready(channel)) {
        return -2;
    }
    (void)Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    result = g_controllerPakChannelStatuses[channel];
    g_controllerPakFrontendState = 2;
    if (result == -4) {
        result = IN_PfsCheckId(channel);
        if (result != 0) {
            result = -1;
        }
        Note_UpdateStatus(channel);
    }
    Control_ReleasePakLock();
    return result;
}

s32 Note_RepairId(s32 channel) {
    s32 result;
    if (!pak_ready(channel)) {
        return -2;
    }
    (void)Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    g_controllerPakFrontendState = 2;
    result = IN_PfsCheckId(channel);
    if (result != 0) {
        result = -1;
    }
    Note_UpdateStatus(channel);
    Control_ReleasePakLock();
    return result;
}

s32 Note_GetNoteGameName(s32 index, s32 entry, char **out) {
    NoteState *note = pak_ready(index) ? cached_note(index, entry) : 0;

    if (note == 0) {
        return -2;
    }
    *out = note->game_name;
    return 0;
}

s32 Note_GetNoteExtension(s32 index, s32 entry, char **out) {
    NoteState *note = pak_ready(index) ? cached_note(index, entry) : 0;

    if (note == 0) {
        return -2;
    }
    *out = note->ext_name;
    return 0;
}

s32 Note_GetNotePageCount(s32 index, s32 entry, s32 *out) {
    const NoteState *note = pak_ready(index) ? cached_note(index, entry) : 0;

    if (note == 0) {
        return -2;
    }
    *out = (s32)Note_BytesToPakPages(note->file_size);
    return 0;
}
