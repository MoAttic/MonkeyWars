/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The still capture through open, trigger, failure, refusal, close and reopen at odd tick rates,
 * and the seeded badges over a poisoned profile. The save seam is a fake, so no test writes a
 * picture. */
#include "client/cl_capture.h"
#include "game/include/PORT/CAPTURE.H"
#include "poisoned.h"
#include "qcommon/com_badge_seed.h"

enum { MATCH_FRAMES = 145, ERROR_BYTES = 256 };

static Digest *sink;
static int frame, saves;

static bool fake_save(const char *path) {
    ++saves;
    Digest_Text(sink, path);
    Digest_Int(sink, frame);
    return strncmp(path, "fail/", 5) != 0;
}

static bool open_capture(const CL_CaptureSetup *setup, unsigned char poison) {
    char error[ERROR_BYTES];
    memset(error, poison, sizeof error);
    const bool opened = CL_CaptureOpen(setup, error, sizeof error);
    if (opened)
        Test_Check(Poison_Untouched(error, sizeof error, poison), "no reason without a refusal");
    else
        Digest_Text(sink, error);
    saves = 0;
    return opened;
}

static const CL_CaptureSetup whole_setup = {.flyover_ticks = "0,15,30,60",
                                            .match_ticks = "0,1,37,144",
                                            .directory = "s",
                                            .save = fake_save};

/* A flyover of two seconds at the cell's rate, then a match, one picture a frame. */
static void whole_run(const Cell *cell) {
    Test_Check(open_capture(&whole_setup, cell->poison) && CL_CaptureLockstep() &&
                   Capture_FixedStep() == 1,
               "open");
    for (frame = 0; frame <= 2 * cell->hz; ++frame) {
        Capture_FrameBuilt(1, (float)frame / (float)cell->hz, 0, 1);
        CL_CapturePicture();
    }
    Test_Check(saves == 4, "every flyover still");
    for (frame = 0; frame < MATCH_FRAMES; ++frame) {
        Capture_FrameBuilt(0, 0.0f, 1, 1);
        CL_CapturePicture();
    }
    Test_Check(saves == 8 && CL_CaptureClose(), "every still, a whole capture");
    Test_Check(!CL_CaptureLockstep() && Capture_FixedStep() == 0, "closed");
    Capture_FrameBuilt(1, 0.0f, 1, 1);
    CL_CapturePicture();
    Test_Check(saves == 8 && CL_CaptureClose(), "a closed capture takes nothing and closes again");
}

static void failed_runs(unsigned char poison) {
    frame = 0;
    Test_Check(open_capture(&whole_setup, poison), "open");
    Capture_FrameBuilt(1, 0.0f, 0, 0);
    CL_CapturePicture();
    Test_Check(saves == 0 && !CL_CaptureClose(), "a frame with nothing to draw fails the capture");

    Test_Check(open_capture(&whole_setup, poison), "reopen");
    Capture_FrameBuilt(1, 0.0f, 0, 1);
    Capture_FrameBuilt(1, 0.5f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && !CL_CaptureClose(), "a still no picture wrote fails the capture");

    CL_CaptureSetup setup = whole_setup;
    setup.directory = "fail";
    Test_Check(open_capture(&setup, poison), "open");
    Capture_FrameBuilt(1, 0.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && !CL_CaptureClose(),
               "a picture that cannot be written fails the capture");
}

static void refused_setups(unsigned char poison) {
    static char long_name[385];
    memset(long_name, 'x', sizeof long_name - 1);
    const CL_CaptureSetup bad[] = {
        {.flyover_ticks = "3,2", .match_ticks = "", .directory = "s", .save = fake_save},
        {.flyover_ticks = "", .match_ticks = "108001", .directory = "s", .save = fake_save},
        {.flyover_ticks = "1,", .match_ticks = "", .directory = "s", .save = fake_save},
        {.flyover_ticks = nullptr, .match_ticks = "", .directory = "s", .save = fake_save},
        {.flyover_ticks = "1",
         .match_ticks = "",
         .directory = "s",
         .save = fake_save,
         .threaded = true},
        {.flyover_ticks = "1", .match_ticks = "", .directory = "", .save = fake_save},
        {.flyover_ticks = "1", .match_ticks = "", .directory = long_name, .save = fake_save},
        {.flyover_ticks = "1", .match_ticks = "", .directory = "s", .save = nullptr},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!open_capture(&bad[i], poison) && !CL_CaptureLockstep(),
                   "a refused setup leaves no capture");
    Test_Check(!open_capture(nullptr, poison), "no setup");
}

/* Reads a bank the seed wrote. The bits of the last byte past the bank stay as they were. */
static uint64_t bank(const uint8_t *bytes, int bits) {
    uint64_t value = 0;
    for (int i = 0; i < bits; ++i)
        value |= (uint64_t)(((unsigned)bytes[i / 8] >> ((unsigned)i % 8u)) & 1u) << (unsigned)i;
    return value;
}

static bool seeded_byte(size_t at) {
    static const struct {
        size_t first, size;
    } fields[] = {{COM_PROFILE_PLAYS, COM_SEED_BADGES},
                  {COM_PROFILE_AWARDS, 7},
                  {COM_PROFILE_CHARACTERS, 3},
                  {COM_PROFILE_TRIALS, 5},
                  {COM_PROFILE_TOTALS, 12},
                  {COM_PROFILE_UNLOCKS, 2}};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
        if (at >= fields[i].first && at < fields[i].first + fields[i].size)
            return true;
    return false;
}

static void badges(Digest *digest, const Cell *cell) {
    const CL_CaptureSetup setup = {
        .flyover_ticks = "", .match_ticks = "", .badge_seed = (uint32_t)cell->hz};
    Test_Check(open_capture(&setup, cell->poison) && !CL_CaptureLockstep(), "a seed alone");
    uint8_t profile[COM_PROFILE_BYTES];
    memset(profile, cell->poison, sizeof profile);
    Capture_SeedProfile(-1, profile);
    Capture_SeedProfile(0, nullptr);
    Test_Check(Poison_Untouched(profile, sizeof profile, cell->poison), "no player, no badges");
    for (int slot = 0; slot < 4; ++slot) {
        memset(profile, cell->poison, sizeof profile);
        Capture_SeedProfile(slot, profile);
        for (size_t at = 0; at < sizeof profile; ++at)
            Test_Check(seeded_byte(at) || profile[at] == cell->poison, "the other fields stay");
        Digest_Bytes(digest, profile + COM_PROFILE_PLAYS, COM_SEED_BADGES);
        Digest_Int(digest,
                   (int64_t)bank(profile + COM_PROFILE_AWARDS, COM_SEED_BADGES + COM_SEED_MEDALS));
        Digest_Int(digest, (int64_t)bank(profile + COM_PROFILE_CHARACTERS, COM_SEED_CHARACTERS));
        Digest_Int(digest, (int64_t)bank(profile + COM_PROFILE_TRIALS, COM_SEED_BADGES));
        Digest_Int(digest, (int64_t)bank(profile + COM_PROFILE_UNLOCKS, COM_SEED_UNLOCKS));
        Digest_Bytes(digest, profile + COM_PROFILE_TOTALS, 4 * (size_t)COM_SEED_TOTALS);
    }
    Test_Check(CL_CaptureClose(), "nothing was owed");
}

static void scenario(Digest *digest, const Cell *cell) {
    sink = digest;
    whole_run(cell);
    failed_runs(cell->poison);
    refused_setups(cell->poison);
    whole_run(cell);
    badges(digest, cell);
}

static size_t rate_cells(Cell cells[CELLS_MAX]) {
    for (size_t rate = 0; rate < MATRIX_RATES; ++rate)
        cells[rate] = (Cell){.hz = Matrix_Rate(rate)};
    return MATRIX_RATES;
}

static const PoisonedMatrix matrices[] = {{"scenario", scenario, rate_cells, true}};
const PoisonedSuite poisoned_suite = {matrices, 1};
