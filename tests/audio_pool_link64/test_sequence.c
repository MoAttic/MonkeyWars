/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include "LIBAUDIO/libaudio.h"

static unsigned decoded;

s32 __alCSeqGetTrackEvent(struct ALCSeq_s *state, u32 index, struct DecodeResult *result) {
    (void)state;
    assert(index == 7);
    ++decoded;
    ((ALEvent *)result)->type = AL_TRACK_END;
    return 0;
}

void test_sequence(void) {
    ALCSeq state = {0};
    ALEvent event = {0};

    event.msg.midi.ticks = 123;
    alCSeqNextEvent(&state, &event);
    assert(event.type == AL_SEQ_END_EVT && event.msg.midi.ticks == 0);
    assert(decoded == 0);

    /* A maximum tick count is still a valid first candidate. */
    state.validTracks = 1u << 7;
    state.evtDeltaTicks[7] = 0xffffffffu;
    alCSeqNextEvent(&state, &event);
    assert(decoded == 1 && event.type == AL_TRACK_END);
    assert(state.lastDeltaTicks == 0xffffffffu);
}
