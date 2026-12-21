/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the MIDI parser and synth: a built in song parses, plays, loops and stops, and bad files are refused.
 */
#include <string.h>

#include "audio/s_midi.h"
#include "check.h"

/* Format 0, division 96: tempo 500000, C4 on at tick 0, off at tick 96, end of track at tick 192. */
static const uint8_t SONG[] = {
    'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96,
    'M', 'T', 'r', 'k', 0, 0, 0, 19,
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20,
    0x00, 0x90, 60, 100,
    0x60, 0x80, 60, 0,
    0x60, 0xff, 0x2f, 0x00,
};

/**
 * Sums the absolute sample values of a block.
 *
 * @param acc The block.
 * @param count The sample count.
 * @return The sum.
 */
static int64_t energy(const int32_t *acc, size_t count)
{
    int64_t sum = 0;
    for (size_t i = 0; i < count; i++)
        sum += acc[i] < 0 ? -acc[i] : acc[i];
    return sum;
}

/**
 * Renders seconds of audio into a scratch block and drops it.
 *
 * @param player The player.
 * @param blocks The number of 0.1 second blocks.
 */
static void run_blocks(S_MidiPlayer *player, int blocks)
{
    static int32_t sink[2 * 4800];
    for (int i = 0; i < blocks; i++) {
        memset(sink, 0, sizeof sink);
        S_MidiRender(player, sink, 4800, 4096);
    }
}

/**
 * Runs the MIDI checks.
 *
 * @return 0 when every check passes.
 */
int main(void)
{
    S_MidiSong *song = nullptr;
    CHECK(S_MidiParse(SONG, sizeof SONG, &song) == MOTECH_OK);
    CHECK(S_MidiEventCount(song) == 3);
    CHECK(S_MidiLengthTicks(song) == 192);

    S_MidiSong *bad = nullptr;
    CHECK(S_MidiParse(SONG, 10, &bad) == MOTECH_ERR_FORMAT);
    uint8_t broken[sizeof SONG];
    memcpy(broken, SONG, sizeof SONG);
    broken[0] = 'X';
    CHECK(S_MidiParse(broken, sizeof broken, &bad) == MOTECH_ERR_FORMAT);
    CHECK(S_MidiParse(SONG, sizeof SONG - 4, &bad) == MOTECH_ERR_FORMAT);
    CHECK(S_MidiParse(nullptr, 4, &bad) == MOTECH_ERR_INVALID);
    CHECK(bad == nullptr);

    S_MidiPlayer *player = S_MidiPlayerCreate(48000);
    CHECK(player != nullptr);
    CHECK(S_MidiPlayerCreate(100) == nullptr);
    CHECK(!S_MidiPlayerActive(player));
    CHECK(S_MidiPlayerStart(player, song, false) == MOTECH_OK);
    CHECK(S_MidiPlayerActive(player));

    static int32_t first[2 * 4800];
    static int32_t second[2 * 4800];
    S_MidiRender(player, first, 4800, 4096);
    CHECK(energy(first, 2 * 4800) > 0);
    CHECK(first[200] == first[201]);

    S_MidiPlayer *twin = S_MidiPlayerCreate(48000);
    CHECK(S_MidiPlayerStart(twin, song, false) == MOTECH_OK);
    S_MidiRender(twin, second, 4800, 4096);
    CHECK(memcmp(first, second, sizeof first) == 0);

    static int32_t quiet[2 * 480];
    CHECK(S_MidiPlayerStart(twin, song, false) == MOTECH_OK);
    S_MidiRender(twin, quiet, 480, 0);
    CHECK(energy(quiet, 2 * 480) == 0);

    run_blocks(player, 40);
    CHECK(!S_MidiPlayerActive(player));

    CHECK(S_MidiPlayerStart(player, song, true) == MOTECH_OK);
    run_blocks(player, 40);
    CHECK(S_MidiPlayerActive(player));
    S_MidiPlayerStop(player);
    CHECK(!S_MidiPlayerActive(player));

    S_MidiPlayerDestroy(twin);
    S_MidiPlayerDestroy(player);
    S_MidiFree(song);
    return 0;
}
