/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The death stage shows each death animation twice, kills once in each take, and lets go at the
 * release alone. */
#include "fighter/death_takes.h"

#include "fighter/fighter_doll.h"
#include "test_check.h"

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
            Test_Check(!take.alone && seconds > take.clip->release - 0.02f &&
                           seconds < take.clip->release + 0.02f,
                       "it lets go at its release after the kill");
            ++released;
        }
        Test_Check(take.clip->release >= 0.0f && take.clip->release <= FIGHTER_RELEASE_MOST,
                   "a release a fall takes");
    }
    Test_Check(begun == 2 && killed == 2 && released == 1, "every take was whole");
    Test_Check(!DeathTakes_At(number, frame + 1000, rate, &take),
               "nothing runs after the last take");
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
    Test_Check(DeathTakes_Release(41, 0.4f) == 1.2f, "the burst is out before its body falls");
    Test_Check(DeathTakes_Release(3, 0.4f) == 0.4f, "a state that is no death gets the usual release");
    DeathTake take;
    Test_Check(!DeathTakes_At(0, 0, 30, &take) && !DeathTakes_At(DEATH_CLIPS + 1, 0, 30, &take),
               "no clip has another number");
    return 0;
}
