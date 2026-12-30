#include "COMMON/ENTRYRECAT0V3.H"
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

/* Ports of the console and notes of a card. */
enum { PAK_CHANNELS = IN_PLAYERS, PAK_NOTES = 16 };

extern void *g_controllerPakNoteLists;

extern u8 g_controllerPakFrontendState;

extern PakRecord g_controllerPakChannelRecords[];

extern s32 Note_UpdateStatus(s32);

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
