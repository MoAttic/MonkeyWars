#include "LIBAUDIO/libaudio.h"

/** Store the supplied halfword at offset 0x16. */
void alSynSetPriority(ALSynth *unused, ALVoice *object, s16 value) {
    AudioVoicePriorityView *record = object;
    record->priority = value;
}

