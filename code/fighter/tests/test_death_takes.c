/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The death stage shows each death animation twice, kills once in each take, and lets go at the
 * release alone. */
#include "fighter/death_takes.h"

#include "motech/status.h"
#include "test_check.h"

#include <math.h>

/**
 * Steps one showing frame by frame: each take begins, kills and, with a release, lets go once and
 * in that order.
 * @param number The clip.
 * @param rate Built frames in one second.
 */
static void runs_through(int number, uint32_t rate) {
    DeathTake take;
    uint32_t begun = 0, killed = 0, released = 0, kill = 0, frame = 0;
    bool alone = false;
    const DeathClip *last = nullptr;
    for (; DeathTakes_At(number, frame, rate, &take); ++frame) {
        Test_Check(take.clip != nullptr, "a take names its clip");
        if (take.begins) {
            Test_Check(begun % 2 == 1 ? take.clip == last && !take.alone
                                      : take.clip != last && take.alone,
                       "a clip alone, and then the same one with its release");
            Test_Check(begun == killed, "the take before killed once");
            last = take.clip;
            alone = take.alone;
            ++begun;
        }
        Test_Check(take.clip == last && take.alone == alone, "a take keeps its clip");
        if (take.kills) {
            kill = frame;
            ++killed;
        }
        if (take.releases) {
            const float seconds = (float)(frame - kill) / (float)rate;
            Test_Check(!take.alone && fabsf(seconds - (float)take.release_seconds) < 0.02f,
                       "it lets go at its release after the kill");
            ++released;
        }
    }
    Test_Check(begun == 2 && killed == 2 && released == 1, "every take was whole");
    Test_Check(!DeathTakes_At(number, frame + 1000, rate, &take),
               "nothing runs after the last take");
}

/** Every death state has its own mark, and another state gets the usual release of MoTech. */
static void marks_hold_every_clip(void) {
    static const struct {
        int state;
        double seconds;
    } deaths[DEATH_CLIPS] = {{22, 0.6}, {28, 0.2}, {25, 0.8}, {29, 0.6}, {30, 0.8},
                             {33, 0.0}, {31, 0.8}, {32, 0.0}, {41, 1.2}, {42, 0.8}};
    const MoTechDeathProfile *const marks = DeathTakes_Marks();
    Test_Check(motech_death_profile_check(marks) == MOTECH_OK && marks->mark_count == DEATH_CLIPS, "a mark for each clip");
    double seconds = 0.0;
    for (size_t i = 0; i < DEATH_CLIPS; ++i) {
        const uint32_t clip = DeathTakes_Clip(deaths[i].state);
        Test_Check(clip != DEATH_CLIP_UNMARKED, "a death plays a clip");
        Test_Check(motech_death_release_seconds(marks, clip, &seconds) == MOTECH_OK && seconds == deaths[i].seconds,
                   "a death lets go at its mark");
    }
    Test_Check(DeathTakes_Clip(3) == DEATH_CLIP_UNMARKED, "a state that is no death has no clip");
    Test_Check(motech_death_release_seconds(marks, DEATH_CLIP_UNMARKED, &seconds) == MOTECH_OK &&
                   seconds == MOTECH_DEATH_RELEASE_SECONDS,
               "and gets the usual release");
}

/**
 * Runs every clip at three frame rates.
 * @return EXIT_SUCCESS. A failed check stops the program.
 */
int main(void) {
    static const uint32_t rates[] = {30, 60, 120};
    for (int number = 1; number <= DEATH_CLIPS; ++number) {
        for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i)
            runs_through(number, rates[i]);
    }
    marks_hold_every_clip();
    DeathTake take;
    Test_Check(!DeathTakes_At(0, 0, 30, &take) && !DeathTakes_At(DEATH_CLIPS + 1, 0, 30, &take),
               "no clip has another number");
    return 0;
}
