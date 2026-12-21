#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RECORDRECAT1C.H"
#include "OVLGAME/RENDER_BUFFER_RESOURCES.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "OVLGAME/NOTE_ENCODENOTETEXT.H"
#include "RESMGR/X_PLUS.H"

/* Chooses a free extension letter for a new note on the Controller Pak on channel ch: refuses with
   -2 unless the pak is ready, queries each of the 16 notes through Note_ReadNoteInfo (failing with -1
   on error) and marks the letter of every existing note, then writes the first unused letter from
   'A' as the extension, returning 0, or -1 when all 16 letters are taken. */



extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, char *gameName, u8 *ext, s32 *size,
                         char *companyCode, char *gameCode);

s32 Note_FindFreeNoteExtension(s32 ch, u8 *ext) {
    char companyCode[8];
    char gameCode[8];
    char gameName[16];
    s32 exists;
    s32 size;
    s32 used;
    s32 i;

    used = 0;
    if (g_controllerPakChannelStates[ch] != 3) {
        return -2;
    }
    for (i = 0; i < 16; i++) {
        if (Note_ReadNoteInfo(ch, i, &exists, gameName, ext, &size, companyCode, gameCode) != 0) {
            return -1;
        }
        if (exists != 0) {
            used |= 1 << (ext[0] - 'A');
        }
    }
    ext[0] = 'A';
    ext[1] = 0;
    ext[2] = 0;
    ext[3] = 0;
    for (i = 0; i < 16 && (used & (1 << i) & 0xFFFF); i++) {
        ext[0]++;
    }
    if (i >= 16) {
        return -1;
    }
    return 0;
}

/* Returns whether entry i of g_controllerPakChannelStatuses is -4 when entry i of the state table g_controllerPakChannelStates is 3,
   otherwise zero. */



s32 Note_NeedsIdRepair(s32 index) {
    if (g_controllerPakChannelStates[index] != 3) {
        return 0;
    }
    return g_controllerPakChannelStatuses[index] == -4;
}

/* Marks the given controller port's 0x70-byte pak record in g_controllerPakChannelRecords present when the port's g_controllerReadStatusBytes status byte is clear and native_motor_init initialises the pak block at offset 8 of the record through g_controllerSiMessageQueue without error, clearing the mark otherwise, and returns the mark.
   Adapted from Scene_GetModelRecordByIndexPointer with the record reached by port index, the status byte guard and the initialisation result stored as a byte flag changed. */



extern char g_controllerSiMessageQueue[];
extern PakRecord g_controllerPakChannelRecords[];
extern s32 native_motor_init(void *queue, void *pak, s32 channel);

s32 Note_ProbeAccessoryPresence(s32 channel) {
    PakRecord *record = &g_controllerPakChannelRecords[channel];
    s32 result;

    if (g_controllerReadStatusBytes[channel * 4] == 0) {
        record->present = native_motor_init(g_controllerSiMessageQueue, record->pak, channel) == 0;
        result = record->present;
    } else {
        record->present = 0;
        result = 0;
    }
    return result;
}

extern u8 g_controllerPakFilenameAlphabet[];

/* Converts a controller-pak filename through its character table, blanking leading nulls, then trims trailing spaces. */
void Note_DecodeNoteText(u8 *encodedText, u8 *noteText, s32 characterCount) {
    s32 i;
    s32 started;

    for (i = 0; i < characterCount; i++) {
        noteText[i] = 0;
    }

    started = 0;
    for (i = started; i < characterCount; i++, encodedText++) {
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

extern int XPlus_UppercaseCharacter(int);
extern unsigned char g_controllerPakFilenameAlphabet[68];

/* Maps input bytes through a lookup table and stores results. */
void Note_EncodeNoteText(u8 *text, s8 *encodedText, s32 characterCount) {
    s32 i;
    s8 *encodedCursor;
    s32 j;
    u8 *textCursor;
    int alphabetSize;

    i = 0;
    if (characterCount > 0) {
        alphabetSize = 66;
        encodedCursor = encodedText;
        textCursor = text;
        do {
            *textCursor = XPlus_UppercaseCharacter(*textCursor);
            for (j = 0; j < 66; j += 1) {
                if (*textCursor == g_controllerPakFilenameAlphabet[j]) {
                    *encodedCursor = (s8)j;
                    break;
                }
            }
            if (j == alphabetSize) {
                *encodedCursor = 0;
            }
            encodedCursor += 1;
            i += 1;
            textCursor += 1;
        } while (i < characterCount);
    }
}

/* Returns one when a tilde appears among the first n + 1 bytes of a string, otherwise zero. */
s32 Note_ContainsInvalidNameByte(u8 *text, s32 count) {
    do {
        if (*text++ == '~') {
            return 1;
        }
    } while (--count != -1);
    return 0;
}

/* Rounds a byte count up to whole 256-byte units; PAKInterface_CheckRecordsNoteCapacity passes it the 0x648-byte size
   that PAKInterface_GetRecordsNoteSize_PakAllocaterenderbuffers returns. */
u32 Note_BytesToPakPages(u32 bytes) {
    return (bytes + 0xFF) >> 8;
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
            shifted = value >> 1;
            if (value & 1) {
                shifted ^= 0xEDB88320U;
            }
            value = shifted;
        }
        table[i] = value;
    }

    end = data + byteCount;
    initialCrc = ~initialCrc;
    while (data < end) {
        initialCrc = table[(initialCrc ^ *data++) & 0xFF] ^ ((initialCrc >> 8) & 0xFFFFFF);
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
   the extra one holding the z-buffer, below 4 MB), clears them, allocates the display lists, the RSP fifo
   and the audio heap, publishes their addresses in the render globals and marks the record ready. */
int Note_AllocateRenderBuffers(struct RenderBufferResources *record) {
    u32 megabyte = 0x100000;
    u32 bufferBytes;
    u32 memoryEnd;
    Handle *zBuffer;
    Handle *frameBuffers;
    Handle *buffers;
    u32 i;
    s32 j;
    s32 k;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->displayLists, void *)!= NULL) {
#else
#line 242
    if (record->displayLists != NULL) {
#endif
#line 243
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->displayLists, Handle *));
#else
#line 243
        Cache_ReleaseResource(NULL, record->displayLists);
#endif
#line 244
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->fifo, void *)!= NULL) {
#else
#line 245
    if (record->fifo != NULL) {
#endif
#line 246
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->fifo, Handle *));
#else
#line 246
        Cache_ReleaseResource(NULL, record->fifo);
#endif
#line 247
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->zBuffer, void *)!= NULL) {
#else
#line 248
    if (record->zBuffer != NULL) {
#endif
#line 249
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->zBuffer, Handle *));
#else
#line 249
        Cache_ReleaseResource(NULL, record->zBuffer);
#endif
#line 250
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(record->audioHeap, void *)!= NULL) {
#else
#line 251
    if (record->audioHeap != NULL) {
#endif
#line 252
#if __SIZEOF_POINTER__ > 4
        Cache_ReleaseResource(NULL, GUEST_GET(record->audioHeap, Handle *));
#else
#line 252
        Cache_ReleaseResource(NULL, record->audioHeap);
#endif
#line 253
    }
    for (j = 0; j < 3; j++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(record->frameBuffers[j], void *)!= NULL) {
#else
#line 255
        if (record->frameBuffers[j] != NULL) {
#endif
#line 256
#if __SIZEOF_POINTER__ > 4
            Cache_ReleaseResource(NULL, GUEST_GET(record->frameBuffers[j], Handle *));
#else
#line 256
            Cache_ReleaseResource(NULL, record->frameBuffers[j]);
#endif
#line 257
        }
    }
    record->ready = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->displayLists, 0);
#else
#line 260
    record->displayLists = NULL;
#endif
#line 261
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->fifo, 0);
#else
#line 261
    record->fifo = NULL;
#endif
#line 262
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->zBuffer, 0);
#else
#line 262
    record->zBuffer = NULL;
#endif
#line 263
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(record->audioHeap, 0);
#else
#line 263
    record->audioHeap = NULL;
#endif
#line 264
    for (k = 2; k >= 0; k--) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(record->frameBuffers[k], 0);
#else
#line 265
        record->frameBuffers[k] = NULL;
#endif
#line 266
    }

    if (Defs_GetMemorySize() >= 6 * megabyte) {
        bufferBytes = 345600;
        memoryEnd = Defs_GetMemorySize() | 0x80000000;
        g_renderFrameBufferCount = 3;
        zBuffer = Cache_AllocateResourceAt(NULL, GUEST_PTR(memoryEnd - megabyte, void *), 345600, s_bufferText);
        frameBuffers = Cache_AllocateResourceAt(NULL, GUEST_PTR(memoryEnd - 2 * megabyte, void *), g_renderFrameBufferCount * bufferBytes,
                                                s_displayBufferText);
#if __SIZEOF_POINTER__ > 4
        XPlus_FillMemory(GUEST_GET(frameBuffers->data, void *), 0, 1036800);
#else
#line 275
        XPlus_FillMemory(frameBuffers->data, 0, 1036800);
#endif
#line 276
#if __SIZEOF_POINTER__ > 4
        XPlus_FillMemory(GUEST_GET(zBuffer->data, void *), 0, 345600);
#else
#line 276
        XPlus_FillMemory(zBuffer->data, 0, 345600);
#endif
#line 277
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(record->zBuffer, zBuffer);
#else
#line 277
        record->zBuffer = zBuffer;
#endif
#line 278
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(record->frameBuffers[0], frameBuffers);
#else
#line 278
        record->frameBuffers[0] = frameBuffers;
#endif
#line 279
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_depthImageBuffer, GUEST_GET(GUEST_GET(record->zBuffer, struct CacheResourceBlockView *)->data, void *));
#else
#line 279
        g_depthImageBuffer = record->zBuffer->data;
#endif
#line 280
        for (i = 0; i < g_renderFrameBufferCount; i++) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_colorImageBuffers[i], GUEST_GET(frameBuffers->data, u8 *) + i * bufferBytes);
#else
#line 281
            g_colorImageBuffers[i] = (u8 *)frameBuffers->data + i * bufferBytes;
#endif
#line 282
        }
    } else {
        bufferBytes = 126144;
        memoryEnd = 0x80400000;
        buffers = Cache_AllocateResourceAt(NULL, GUEST_PTR(memoryEnd - (g_renderFrameBufferCount + 1) * bufferBytes, void *),
                                           (g_renderFrameBufferCount + 1) * bufferBytes, s_colorFramesAndZBufferText);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(record->frameBuffers[0], buffers);
#else
#line 288
        record->frameBuffers[0] = buffers;
#endif
#line 289
        for (i = 0; i < g_renderFrameBufferCount; i++) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_colorImageBuffers[i], GUEST_GET(buffers->data, u8 *) + bufferBytes * i);
#else
#line 290
            g_colorImageBuffers[i] = (u8 *)buffers->data + bufferBytes * i;
#endif
#line 291
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_depthImageBuffer, GUEST_GET(buffers->data, u8 *) + bufferBytes * i);
#else
#line 292
        g_depthImageBuffer = (u8 *)buffers->data + bufferBytes * i;
#endif
#line 293
    }
    for (i = 0; i < g_renderFrameBufferCount; i++) {
#if __SIZEOF_POINTER__ > 4
        XPlus_FillMemory(GUEST_GET(g_colorImageBuffers[i], void *), 0, bufferBytes);
#else
#line 295
        XPlus_FillMemory(g_colorImageBuffers[i], 0, bufferBytes);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    XPlus_FillMemory(GUEST_GET(g_depthImageBuffer, void *), 0, bufferBytes);
#else
#line 297
    XPlus_FillMemory(g_depthImageBuffer, 0, bufferBytes);
#endif

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->displayLists, Cache_AllocateResource(0, (g_displayListCapacityUsRev1 + g_secondaryDisplayListCapacity) * 2 * sizeof(Gfx), 35, s_displayListsText));
#else
#line 299
    record->displayLists = Cache_AllocateResource(0, (g_displayListCapacityUsRev1 + g_secondaryDisplayListCapacity) * 2 * sizeof(Gfx), 35, s_displayListsText);
#endif
#line 300
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->fifo, Cache_AllocateResource(0, 0x8000, 35, s_fifoText));
#else
#line 300
    record->fifo = Cache_AllocateResource(0, 0x8000, 35, s_fifoText);
#endif
#line 301
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(record->audioHeap, Cache_AllocateResource(0, 0x22000, 35, s_audioHeapText));
#else
#line 301
    record->audioHeap = Cache_AllocateResource(0, 0x22000, 35, s_audioHeapText);
#endif
#line 302
    g_graphicsMicrocodeTextSize = 0x8000;
    g_audioContextHeapBytes = 0x22000;
#if __SIZEOF_POINTER__ > 4
    {
        Gfx *first = GUEST_GET(GUEST_GET(record->displayLists, struct CacheResourceBlockView *)->data, Gfx *);
        Gfx *secondary = first + g_displayListCapacityUsRev1;
        Gfx *alternate = secondary + g_secondaryDisplayListCapacity;
        g_displayListBufferZero = n64c_guest_word(first);
        g_secondaryDisplayListBufferZero = n64c_guest_word(secondary);
        g_displayListBufferOne = n64c_guest_word(alternate);
        g_secondaryDisplayListBufferOne = n64c_guest_word(alternate + g_displayListCapacityUsRev1);
    }
#else
#line 304
    g_displayListBufferZero = record->displayLists->data;
    g_secondaryDisplayListBufferZero = g_displayListBufferZero + g_displayListCapacityUsRev1;
    g_displayListBufferOne = g_secondaryDisplayListBufferZero + g_secondaryDisplayListCapacity;
    g_secondaryDisplayListBufferOne = g_displayListBufferOne + g_displayListCapacityUsRev1;
#endif
#line 308
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_graphicsMicrocodeDataSize, GUEST_GET(GUEST_GET(record->fifo, struct CacheResourceBlockView *)->data, u64 *));
#else
#line 308
    g_graphicsMicrocodeDataSize = record->fifo->data;
#endif
#line 309
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_audioContextHeapBuffer, GUEST_GET(GUEST_GET(record->audioHeap, struct CacheResourceBlockView *)->data, u8 *));
#else
#line 309
    g_audioContextHeapBuffer = (u8 *)record->audioHeap->data;
#endif
#line 310
    for (i = 0; i < g_renderFrameBufferCount; i++) {
    }
    record->ready = 1;
    return 1;
}
