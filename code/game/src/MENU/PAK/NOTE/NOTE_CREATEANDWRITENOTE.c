#include <ctype.h>
#include <string.h>
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/LONE/CONTROLLER_SI_MESSAGE_QUEUE.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/RECORDRECAT1C.H"
#include "MENU/PAK/NOTE_REFRESHNOTES.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "input/in_pfs.h"

/* Refreshes the cached directory of the Controller Pak on channel ch: when the directory buffer
   exists it reads the state of each of the 16 notes through IN_PfsFileState, retrying a failure once
   and clearing the cached note when it does not exist (5), then reads the free space through
   IN_PfsFreeBytes into the buffer on success and returns that result. */

/* Ports of the console, notes of a card and the bytes of its 123 user pages. */
enum { PAK_CHANNELS = 4, PAK_NOTES = 16, PAK_NOTE_BYTES_MAX = 123 * 256 };

extern void *g_controllerPakNoteLists;

extern u8 g_controllerPakFrontendState;

extern PakRecord g_controllerPakChannelRecords[];

extern s32 Note_UpdateStatus(s32);

extern u8 g_controllerPakFilenameAlphabet[];

static inline void Note_EncodeUppercaseFilename(u8 *dst, u8 *src, s32 n) {
    s32 i;
    s32 j;

    for (i = 0; i < n; i++) {
        src[i] = (u8)toupper(src[i]);
        for (j = 0; j < 66; j++) {
            if (src[i] == g_controllerPakFilenameAlphabet[j]) {
                dst[i] = (u8)j;
                break;
            }
        }
        if (j == 66) {
            dst[i] = 0;
        }
    }
}

extern s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no, u8 *ext_name,
                         u8 *company, u8 *code);

s32 Note_RefreshNotes(s32 ch) {
    PakDirectory *directories = (PakDirectory *)g_controllerPakNoteLists;
    s32 i;
    s32 result;
    s32 free;

    if (directories == 0 || ch < 0 || ch >= PAK_CHANNELS) {
        return -2;
    }
    for (i = 0; i < PAK_NOTES; i++) {
        result = IN_PfsFileState(ch, i, (IN_PfsState *)&directories[ch].notes[i]);
        if (result != 0 && result != 5) {
            result = IN_PfsFileState(ch, i, (IN_PfsState *)&directories[ch].notes[i]);
        }
        if (result == 5) {
            directories[ch].notes[i].file_size = 0;
            directories[ch].notes[i].game_code = 0;
            directories[ch].notes[i].company_code = 0;
            directories[ch].notes[i].ext_name[0] = 0;
            directories[ch].notes[i].game_name[0] = 0;
        }
    }
    result = IN_PfsFreeBytes(ch, &free);
    if (result == 0) {
        directories[ch].free = free;
    }
    return result;
}

s32 Note_UpdateStatus(s32 ch) {
    s32 tries;
    s32 result;
    if (ch < 0 || ch >= PAK_CHANNELS) {
        return 0;
    }
    if (g_controllerQueryStatus[ch].errno_ != 0) {
        g_controllerPakChannelStatuses[ch] = -2;
        return 0;
    }
    tries = 0;
    do {
        result = IN_PfsInit(ch);
        switch (result) {
        case 0: case 2:
            g_controllerPakChannelStatuses[ch] = -5;
            break;
        case 1:
            g_controllerPakChannelStatuses[ch] = -2;
            break;
        case 4: case 11:
            g_controllerPakChannelStatuses[ch] = -3;
            break;
        case 10:
            g_controllerPakChannelStatuses[ch] = -4;
            break;
        default:
            break;
        }
        if (g_controllerPakChannelStatuses[ch] == -5) goto ready;
        if (g_controllerPakChannelStatuses[ch] == -2) break;
        tries++;
    } while (tries < 4);
    goto finish;
ready:
    g_controllerPakChannelStates[ch] = 3;
    if (Note_RefreshNotes(ch) != 0) g_controllerPakChannelStatuses[ch] = -4;
    else g_controllerPakChannelStatuses[ch] = 0;
finish:
    return g_controllerPakChannelStatuses[ch] == 0 || g_controllerPakChannelStatuses[ch] == -4;
}

void Note_ProbeAllChannels(void) {
    s32 channel;
    s32 present;
    PakRecord *record;
    Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    g_controllerPakFrontendState = 2;
    for (channel = 0; channel < PAK_CHANNELS; channel++) {
        record = &g_controllerPakChannelRecords[channel];
        if (g_controllerQueryStatus[channel].errno_ != 0) {
            present = 0;
            record->present = 0;
        } else {
            record->present = IN_PfsMotorProbe(channel) == 0;
            present = record->present;
        }
        if (Note_UpdateStatus(channel) != 0) g_controllerPakChannelStates[channel] = 3;
        else if (present) g_controllerPakChannelStates[channel] = 2;
        else g_controllerPakChannelStates[channel] = 1;
    }
    Control_ReleasePakLock();
}

s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no, u8 *ext_name,
                  u8 *company, u8 *code) {
    s32 result;
    u8 name[16];
    u8 ext[4];
    u16 company_code;
    u32 game_code;
    u8 last_page[256] = {0};
    s32 whole;
    s32 rest;

    if (ch < 0 || ch >= PAK_CHANNELS || g_controllerPakChannelStates[ch] != 3) {
        return -2;
    }
    if (size <= 0 || size > PAK_NOTE_BYTES_MAX) {
        return -1;
    }
    (void)Control_AcquireControllerLock(1);
    Control_ReadControllerStates();
    result = g_controllerPakChannelStatuses[ch];
    g_controllerPakFrontendState = 2;
    if (result == 0) {
        Note_EncodeUppercaseFilename(ext, ext_name, 4);
        /* The note takes whole pages. The caller's data ends inside the last one, which is padded with zeros. */
        whole = (s32)((u32)size & ~0xFFu);
        rest = size - whole;
        memcpy(last_page, (const u8 *)data + whole, (size_t)rest);
        size = (s32)(((u32)size + 0xFFu) & ~0xFFu);
        memcpy(name, game_name, 16);
        Note_EncodeUppercaseFilename(name, game_name, 16);
        company_code = (u16)(((u32)company[0] << 8u) | (u32)company[1]);
        game_code = ((u32)code[0] << 24u) | ((u32)code[1] << 16u) | ((u32)code[2] << 8u) | (u32)code[3];
        result = IN_PfsAllocateFile(ch, company_code, game_code, name, ext, size, file_no);
        if (result != 0) {
            result = -1;
        }
        if (result == 0) {
            if (whole > 0) {
                result = IN_PfsReadWriteFile(ch, *file_no, 1, 0, whole, data);
            }
            if (result == 0 && rest > 0) {
                result = IN_PfsReadWriteFile(ch, *file_no, 1, whole, (s32)sizeof last_page, last_page);
            }
            if (result != 0) {
                IN_PfsDeleteFile(ch, company_code, game_code, name, ext);
                result = -1;
            }
        }
        Note_UpdateStatus(ch);
    }
    Control_ReleasePakLock();
    return result;
}
