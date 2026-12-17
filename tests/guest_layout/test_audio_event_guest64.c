/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sound player events are queued in guest memory: alEvtqPostEvent copies an ALEvent of guest layout, and the player
   reads the sound state word and the volume, pitch, pan and mix that follow it. The 64 bit view of the event held a host
   pointer for the state, so the state sat at offset 8 and the value behind it at 16, past the bytes the queue copies.
   The test states the 32 bit offsets and sizes of both event views. */
#include <stdio.h>
#include <stddef.h>

#include "TYPES.H"
#include "COMMON/PARAMSRECAT8V3.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

static int failed;
#define CHECK(what, got, want) \
    do { if ((long)(got) != (long)(want)) { printf("%s: %ld, guest layout %ld\n", what, (long)(got), (long)(want)); failed = 1; } } while (0)

int main(void)
{
    ALSndpEvent event;
    ALSndpEventhandleEvent handle;
    (void)event;
    (void)handle;
    CHECK("common.state of ALSndpEvent", offsetof(ALSndpEvent, common.state), 4);
    CHECK("sizeof ALSndpEvent common", sizeof(event.common), 8);
    CHECK("sizeof ALSndpEvent", sizeof(ALSndpEvent), sizeof(ALEvent));
    CHECK("handleEvent common.state", offsetof(ALSndpEventhandleEvent, common.state), 4);
    CHECK("handleEvent vol.vol", offsetof(ALSndpEventhandleEvent, vol.vol), 8);
    CHECK("handleEvent pitch.pitch", offsetof(ALSndpEventhandleEvent, pitch.pitch), 8);
    CHECK("handleEvent pan.pan", offsetof(ALSndpEventhandleEvent, pan.pan), 8);
    CHECK("handleEvent fx.mix", offsetof(ALSndpEventhandleEvent, fx.mix), 8);
    CHECK("sizeof handleEvent vol", sizeof(handle.vol), 12);
    CHECK("sizeof handleEvent pitch", sizeof(handle.pitch), 12);
    CHECK("sizeof handleEvent", sizeof(ALSndpEventhandleEvent), sizeof(ALEvent));
    return failed;
}
