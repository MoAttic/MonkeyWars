// SPDX-License-Identifier: GPL-3.0-or-later
// The pass timer adds the GPU time of each pass kind from two stamps, waits for the end stamp without stalling, drops the
// results of a disjoint timer, and still counts the passes and their wall time with no GPU timer at all.
#include "../fast3d/f3d_pass_timer.h"
#include <cstdio>
#include <map>

using N64c::F3dPass;
using N64c::F3dPassScope;
using N64c::F3dPassTimer;

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); } } while (0)

namespace {
// A clock the test steps: each stamp is the time then, and an end stamp is ready once the test says the GPU got there.
class FakeBackend final : public N64c::F3dTimerBackend {
  public:
    bool gpu = true, disjoint = false;
    uint64_t now = 0;
    uint32_t next = 1;
    std::map<uint32_t, uint64_t> stamps;
    std::map<uint32_t, bool> ready;
    int released = 0;
    bool Gpu() override { return gpu; }
    uint32_t Stamp() override
    {
        stamps[next] = now;
        ready[next] = false;
        return next++;
    }
    bool Ready(uint32_t id) override { return ready[id]; }
    uint64_t Nanoseconds(uint32_t id) override { return stamps[id]; }
    bool Disjoint() override { return disjoint; }
    void Release(uint32_t id) override
    {
        ++released;
        stamps.erase(id);
        ready.erase(id);
    }
    void GpuReaches(uint32_t id) { ready[id] = true; }
};
} // namespace

static void gpu_time_is_the_gap_between_the_stamps()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    backend.now = 1000;
    auto seal = timer.Begin(F3dPass::Seal);
    backend.now = 4000;
    timer.End(seal);
    // The end stamp is not reached yet: nothing is counted and nothing waits.
    CHECK(timer.Waiting() == 1);
    backend.GpuReaches(2);
    auto totals = timer.Take();
    CHECK(timer.Waiting() == 0);
    CHECK(totals.gpu && totals.count[(int)F3dPass::Seal] == 1 && totals.gpu_ns[(int)F3dPass::Seal] == 3000);
    CHECK(totals.count[(int)F3dPass::Task] == 0 && backend.released == 2);
    CHECK(timer.Take().count[(int)F3dPass::Seal] == 0);
}

static void passes_are_counted_per_kind_in_order()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    backend.now = 0;
    auto task = timer.Begin(F3dPass::Task);
    backend.now = 100;
    auto clear = timer.Begin(F3dPass::DepthClear);
    backend.now = 150;
    timer.End(clear);
    backend.now = 400;
    timer.End(task);
    // The second pass is ready but the first is not: they are taken in order, so neither counts yet.
    backend.GpuReaches(4);
    CHECK(timer.Take().count[(int)F3dPass::DepthClear] == 0);
    backend.GpuReaches(3);
    const auto totals = timer.Take();
    CHECK(totals.count[(int)F3dPass::DepthClear] == 1 && totals.gpu_ns[(int)F3dPass::DepthClear] == 50);
    CHECK(totals.count[(int)F3dPass::Task] == 1 && totals.gpu_ns[(int)F3dPass::Task] == 400);
}

static void a_disjoint_timer_voids_its_gpu_time_but_keeps_the_count()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    auto seal = timer.Begin(F3dPass::Seal);
    backend.now = 500;
    timer.End(seal);
    backend.GpuReaches(2);
    backend.disjoint = true;
    const auto totals = timer.Take();
    CHECK(totals.count[(int)F3dPass::Seal] == 1 && totals.gpu_ns[(int)F3dPass::Seal] == 0 && !totals.gpu);
}

static void no_gpu_timer_still_counts_the_passes_and_their_wall_time()
{
    FakeBackend backend;
    backend.gpu = false;
    F3dPassTimer timer(&backend);
    {
        F3dPassScope timed(&timer, F3dPass::Seal);
    }
    {
        F3dPassScope timed(&timer, F3dPass::Seal);
    }
    const auto totals = timer.Take();
    CHECK(!totals.gpu && totals.count[(int)F3dPass::Seal] == 2 && totals.gpu_ns[(int)F3dPass::Seal] == 0);
    CHECK(backend.stamps.empty());
    // A timer with no backend and a null timer do nothing and do not fail.
    F3dPassTimer bare;
    {
        F3dPassScope timed(&bare, F3dPass::Task);
        F3dPassScope none(nullptr, F3dPass::Task);
    }
    CHECK(bare.Take().count[(int)F3dPass::Task] == 1);
}

// With the GPU stamps off (a played game) a pass with a working GPU timer takes no stamp at all and is still counted
// with its wall time; turned on again, the next pass stamps as before.
static void gpu_timing_off_takes_no_stamp_and_still_counts_the_pass()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    CHECK(timer.GpuTiming());
    timer.SetGpuTiming(false);
    {
        F3dPassScope timed(&timer, F3dPass::Seal);
    }
    auto totals = timer.Take();
    CHECK(!totals.gpu && totals.count[(int)F3dPass::Seal] == 1 && totals.gpu_ns[(int)F3dPass::Seal] == 0);
    CHECK(backend.stamps.empty() && backend.next == 1);
    timer.SetGpuTiming(true);
    backend.now = 10;
    auto seal = timer.Begin(F3dPass::Seal);
    backend.now = 30;
    timer.End(seal);
    backend.GpuReaches(2);
    totals = timer.Take();
    CHECK(totals.gpu && totals.count[(int)F3dPass::Seal] == 1 && totals.gpu_ns[(int)F3dPass::Seal] == 20);
}

// The area filter of a world drawn above the native scale is a pass of its own, beside the seal that precedes it.
static void the_area_filter_is_counted_apart_from_the_seal()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    backend.now = 100;
    auto seal = timer.Begin(F3dPass::Seal);
    backend.now = 600;
    timer.End(seal);
    auto area = timer.Begin(F3dPass::Area);
    backend.now = 1500;
    timer.End(area);
    backend.GpuReaches(2);
    backend.GpuReaches(4);
    const auto totals = timer.Take();
    CHECK(totals.count[(int)F3dPass::Seal] == 1 && totals.gpu_ns[(int)F3dPass::Seal] == 500);
    CHECK(totals.count[(int)F3dPass::Area] == 1 && totals.gpu_ns[(int)F3dPass::Area] == 900);
    CHECK(totals.count[(int)F3dPass::DepthClear] == 0);
}

// The harness reads what every pass has cost since the run began, which the log line's Take does not reset. The present
// span ends once, where the code ends it, and again at the end of its scope does nothing.
static void lifetime_totals_survive_take_and_present_is_a_pass_of_its_own()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    backend.now = 0;
    {
        N64c::F3dPassSpan present(&timer, F3dPass::Present);
        backend.now = 700;
        present.End();
        backend.now = 9000; // the buffer swap: after End, so not in the pass
    }
    backend.GpuReaches(2);
    const auto taken = timer.Take();
    CHECK(taken.count[(int)F3dPass::Present] == 1 && taken.gpu_ns[(int)F3dPass::Present] == 700);
    const auto life = timer.Lifetime();
    CHECK(life.count[(int)F3dPass::Present] == 1 && life.gpu_ns[(int)F3dPass::Present] == 700 && life.gpu);
    CHECK(timer.Take().count[(int)F3dPass::Present] == 0 && timer.Lifetime().count[(int)F3dPass::Present] == 1);
    backend.now = 9500;
    auto task = timer.Begin(F3dPass::Task);
    backend.now = 9800;
    timer.End(task);
    backend.GpuReaches(4);
    timer.Collect();
    const auto after = timer.Lifetime();
    CHECK(after.count[(int)F3dPass::Task] == 1 && after.gpu_ns[(int)F3dPass::Task] == 300);
    CHECK(after.count[(int)F3dPass::Present] == 1 && after.gpu_ns[(int)F3dPass::Present] == 700);
}

// The menu cover is a pass of its own, counted apart from the task that holds it.
static void the_menu_cover_is_counted_apart_from_the_task()
{
    FakeBackend backend;
    F3dPassTimer timer(&backend);
    backend.now = 0;
    auto task = timer.Begin(F3dPass::Task);
    backend.now = 100;
    {
        N64c::F3dPassScope cover(&timer, F3dPass::Cover);
        backend.now = 350;
    }
    backend.now = 1000;
    timer.End(task);
    backend.GpuReaches(3);
    backend.GpuReaches(4);
    const auto totals = timer.Take();
    CHECK(totals.count[(int)F3dPass::Cover] == 1 && totals.gpu_ns[(int)F3dPass::Cover] == 250);
    CHECK(totals.count[(int)F3dPass::Task] == 1 && totals.gpu_ns[(int)F3dPass::Task] == 1000);
}

int main()
{
    the_area_filter_is_counted_apart_from_the_seal();
    gpu_time_is_the_gap_between_the_stamps();
    passes_are_counted_per_kind_in_order();
    a_disjoint_timer_voids_its_gpu_time_but_keeps_the_count();
    no_gpu_timer_still_counts_the_passes_and_their_wall_time();
    gpu_timing_off_takes_no_stamp_and_still_counts_the_pass();
    lifetime_totals_survive_take_and_present_is_a_pass_of_its_own();
    the_menu_cover_is_counted_apart_from_the_task();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
