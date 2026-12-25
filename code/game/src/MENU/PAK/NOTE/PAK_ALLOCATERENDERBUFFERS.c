#include <ctype.h>
#include <stdlib.h>
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RECORDRECAT1C.H"
#include "OVLGAME/RENDER_BUFFER_RESOURCES.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "OVLGAME/NOTE_ENCODENOTETEXT.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "input/in_pfs.h"

/* Ports of the console and notes of a card. */
enum { PAK_CHANNELS = 4, PAK_NOTES = 16 };

/* Tells whether a port is in range and its card is ready. */
static inline int pak_ready(s32 channel) {
    return channel >= 0 && channel < PAK_CHANNELS && g_controllerPakChannelStates[channel] == 3;
}

/* Chooses a free extension letter for a new note on the Controller Pak on channel ch: refuses with
   -2 unless the pak is ready, queries each of the 16 notes through Note_ReadNoteInfo (failing with -1
   on error) and marks the letter of every existing note, then writes the first unused letter from
   'A' as the extension, returning 0, or -1 when all 16 letters are taken. */

extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, char *gameName, u8 *ext, s32 *size,
                         char *companyCode, char *gameCode);

s32 Note_FindFreeNoteExtension(s32 ch, u8 *ext) {
    char companyCode[8];
    char gameCode[8];
    char gameName[17];
    s32 exists;
    s32 size;
    u32 used;
    s32 i;

    used = 0;
    if (!pak_ready(ch)) {
        return -2;
    }
    for (i = 0; i < PAK_NOTES; i++) {
        if (Note_ReadNoteInfo(ch, i, &exists, gameName, ext, &size, companyCode, gameCode) != 0) {
            return -1;
        }
        /* A note of another program may carry any extension: only the sixteen letters take one. */
        if (exists != 0 && ext[0] >= 'A' && ext[0] < 'A' + PAK_NOTES) {
            used |= 1u << (u32)(ext[0] - 'A');
        }
    }
    ext[0] = 'A';
    ext[1] = 0;
    ext[2] = 0;
    ext[3] = 0;
    for (i = 0; i < PAK_NOTES && (used & (1u << (u32)i)) != 0; i++) {
        ext[0]++;
    }
    if (i >= PAK_NOTES) {
        return -1;
    }
    return 0;
}

/* Returns whether entry i of g_controllerPakChannelStatuses is -4 when entry i of the state table g_controllerPakChannelStates is 3,
   otherwise zero. */
s32 Note_NeedsIdRepair(s32 index) {
    if (!pak_ready(index)) {
        return 0;
    }
    return g_controllerPakChannelStatuses[index] == -4;
}

/* Marks the given controller port's pak record in g_controllerPakChannelRecords present when the errno_ of the port's
   g_controllerQueryStatus record is clear and IN_PfsMotorProbe finds a rumble motor on the controller, clearing the mark
   otherwise, and returns the mark. */
extern PakRecord g_controllerPakChannelRecords[];

s32 Note_ProbeAccessoryPresence(s32 channel) {
    PakRecord *record;
    s32 result;

    if (channel < 0 || channel >= PAK_CHANNELS) {
        return 0;
    }
    record = &g_controllerPakChannelRecords[channel];
    if (g_controllerQueryStatus[channel].errno_ == 0) {
        record->present = IN_PfsMotorProbe(channel) == 0;
        result = record->present;
    } else {
        record->present = 0;
        result = 0;
    }
    return result;
}

extern unsigned char g_controllerPakFilenameAlphabet[68];

/* Converts a controller-pak filename through its character table, blanking leading nulls, then trims trailing spaces. */
void Note_DecodeNoteText(u8 *encodedText, u8 *noteText, s32 characterCount) {
    s32 i;
    s32 started;

    if (characterCount <= 0) {
        return;
    }
    for (i = 0; i < characterCount; i++) {
        noteText[i] = 0;
    }

    started = 0;
    for (i = 0; i < characterCount; i++, encodedText++) {
        if (*encodedText < 66) {
            if (*encodedText == 0 && !started) {
                noteText[i] = ' ';
            } else {
                noteText[i] = g_controllerPakFilenameAlphabet[*encodedText];
                started = 1;
            }
        } else {
            noteText[i] = '~';
        }
    }

    for (i = characterCount - 1; i >= 0; i--) {
        if (noteText[i] != ' ' && noteText[i] != 0) {
            break;
        }
        noteText[i] = 0;
    }
    noteText[characterCount - 1] = 0;
}

/* Maps input bytes through a lookup table and stores results. */
void Note_EncodeNoteText(u8 *text, s8 *encodedText, s32 characterCount) {
    s32 i;
    s32 j;

    for (i = 0; i < characterCount; i++) {
        text[i] = (u8)toupper(text[i]);
        for (j = 0; j < 66; j++) {
            if (text[i] == g_controllerPakFilenameAlphabet[j]) {
                encodedText[i] = (s8)j;
                break;
            }
        }
        if (j == 66) {
            encodedText[i] = 0;
        }
    }
}

/* Returns one when a tilde appears among the first n + 1 bytes of a string, otherwise zero. */
s32 Note_ContainsInvalidNameByte(u8 *text, s32 count) {
    s32 i;

    for (i = 0; i <= count; i++) {
        if (text[i] == '~') {
            return 1;
        }
    }
    return 0;
}

/* Rounds a byte count up to whole 256-byte units; PAKInterface_CheckRecordsNoteCapacity passes it the 0x648-byte size
   that PAKInterface_GetRecordsNoteSize_PakAllocaterenderbuffers returns. */
u32 Note_BytesToPakPages(u32 bytes) {
    return (bytes >> 8u) + ((bytes & 0xFFu) != 0 ? 1u : 0u);
}

/* Computes the CRC-32 with polynomial 0xEDB88320 of byteCount bytes at data, continuing from the running value initialCrc, from a 256-entry table built on the stack. Adapted from XPlus_UpdateCrc32. */
u32 Note_Crc32(u8 *data, u32 byteCount, u32 initialCrc) {
    u32 table[256];
    u32 i;
    u32 j;
    u32 value;
    u32 shifted;
    u8 *end;

    for (i = 0; i < 256; i++) {
        value = i;
        for (j = 0; j < 8; j++) {
            shifted = value >> 1u;
            if ((value & 1u) != 0) {
                shifted ^= 0xEDB88320U;
            }
            value = shifted;
        }
        table[i] = value;
    }

    end = data + byteCount;
    initialCrc = ~initialCrc;
    while (data < end) {
        initialCrc = table[(initialCrc ^ (u32)*data++) & 0xFFu] ^ ((initialCrc >> 8u) & 0xFFFFFFu);
    }
    return ~initialCrc;
}

/* Returns the word held in g_controllerPakProbeActive. */
s32 Note_HasScratchBuffer(void) {
    return g_controllerPakProbeActive;
}

#include "stddef.h"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/SHAREDPLAYER.H"
typedef struct CacheResourceBlockView Handle;
extern void Cache_ReleaseResource(void *heap, Handle *handle);
extern u32 Defs_GetMemorySize(void);
/** Host blocks that hold the colour frames and the depth image, released on the next rebuild. */
static void *s_colorFrameBlock;
static void *s_depthFrameBlock;
extern Handle *Cache_AllocateResourceAt(void *heap, void *address, u32 size, char *name);
extern char s_bufferText[9];  /* "Z-Buffer" */
extern char s_displayBufferText[15];    /* "Display Buffer" */
extern char s_colorFramesAndZBufferText[31];    /* "color frame buffers + z buffer" */
extern char s_displayListsText[14];    /* "display lists" */
extern char s_fifoText[5];     /* "fifo" */
extern char s_audioHeapText[11];    /* "audio heap" */
/* Rebuilds the render buffers held by the record: releases every handle it holds and clears it, then
   claims the frame buffers at the top of RDRAM (three 0x54600-byte buffers below the 1 MB z-buffer when
   the expansion pak gives 6 MB or more; otherwise the count in g_renderFrameBufferCount plus one 0x1ECC0-byte buffer,
   the extra one holding the z-buffer, below 4 MB), clears them, publishes their addresses in the render
   globals and marks the record ready. The audio runtime owns its own memory, so no audio heap is claimed here. */
int Note_AllocateRenderBuffers(struct RenderBufferResources *record) {
    u32 megabyte = 0x100000;
    u32 bufferBytes;
    u32 memoryEnd;
    u8 *colors;
    u32 i;
    s32 j;
    s32 k;

    if (((void *)(record->zBuffer))!= NULL) {
        Cache_ReleaseResource(NULL, ((Handle *)(record->zBuffer)));
    }
    if (((void *)(record->audioHeap))!= NULL) {
        Cache_ReleaseResource(NULL, ((Handle *)(record->audioHeap)));
    }
    for (j = 0; j < 3; j++) {
        if (((void *)(record->frameBuffers[j]))!= NULL) {
            Cache_ReleaseResource(NULL, ((Handle *)(record->frameBuffers[j])));
        }
    }
    record->ready = 0;
    ((record->displayLists) = (void *)(0));
    ((record->fifo) = (void *)(0));
    ((record->zBuffer) = (void *)(0));
    ((record->audioHeap) = (void *)(0));
    for (k = 2; k >= 0; k--) {
        ((record->frameBuffers[k]) = (void *)(0));
    }

    /* The colour frames and the depth image are zeroed host blocks. No cache handle owns them. */
    memoryEnd = Defs_GetMemorySize();
    if (memoryEnd >= 6 * megabyte) {
        g_renderFrameBufferCount = 3;
        bufferBytes = 345600;
    } else {
        g_renderFrameBufferCount = 2;
        bufferBytes = 126144;
    }
    free(s_colorFrameBlock);
    free(s_depthFrameBlock);
    s_colorFrameBlock = calloc(g_renderFrameBufferCount, bufferBytes);
    s_depthFrameBlock = calloc(1, bufferBytes);
    colors = s_colorFrameBlock;
    g_depthImageBuffer = s_depthFrameBlock;
    if (!colors || !g_depthImageBuffer) return 0;
    for (i = 0; i < g_renderFrameBufferCount; ++i) {
        g_colorImageBuffers[i] = colors + (size_t)i * bufferBytes;
    }

    record->ready = 1;
    return 1;
}
