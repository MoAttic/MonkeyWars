// SPDX-License-Identifier: GPL-3.0-or-later
// Verify F3dReplayRing, ReplayToShow sequence gating, and F3dGroup bounded retention across
// multi-task passes (loading screens must never grow per-group storage unboundedly).
#include "../fast3d/f3d_group.h"
#include <cstdio>
#include <cstdint>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Mtx { float m[16]; uint8_t params; };
struct Task { uint32_t dl, commands, mtx_begin, mtx_end; };
using Group = N64c::F3dGroup<Mtx, Task>;

static void TripleBufferReplay()
{
    struct Picture { uint64_t serial; uint32_t surface; };
    N64c::F3dReplayRing<Picture, 3> pictures;
    pictures.Replace(0x500000) = {1, 0x500000};
    pictures.Replace(0x554600) = {2, 0x554600};
    pictures.Replace(0x5a8c00) = {3, 0x5a8c00};
    auto* latched = pictures.Find(0x500000);
    CHECK(latched && latched->serial == 1);
    pictures.Invalidate(0x500000);
    CHECK(!pictures.Find(0x500000));
    pictures.Replace(0x500000) = {4, 0x500000};
    latched = pictures.Find(0x554600);
    CHECK(latched && latched->serial == 2);
    pictures.Replace(0x700000) = {5, 0x700000};
    CHECK(!pictures.Find(0x554600));
    pictures.Clear();
    CHECK(!pictures.Find(0x500000));
}

// While a cartridge sequence is up, only retained frames with an active interpolated 3D camera
// glide; menu/movie frames stay on the picture the game drew.
static void SequenceReplay()
{
    struct Picture { uint64_t serial; uint32_t surface; bool has_camera_track; };
    N64c::F3dReplayRing<Picture, 3> pictures;
    pictures.Replace(0x500000) = {1, 0x500000, true};
    pictures.Replace(0x554600) = {2, 0x554600, false};
    CHECK(N64c::ReplayToShow(pictures, 0x500000, true) == pictures.Find(0x500000));
    CHECK(N64c::ReplayToShow(pictures, 0x500000, true)->serial == 1);
    CHECK(!N64c::ReplayToShow(pictures, 0x554600, true));
    CHECK(N64c::ReplayToShow(pictures, 0x554600, false)->serial == 2);
    CHECK(N64c::ReplayToShow(pictures, 0x500000, false)->serial == 1);
    CHECK(!N64c::ReplayToShow(pictures, 0, false));
    CHECK(!N64c::ReplayToShow(pictures, 0x5a8c00, false));
    pictures.Invalidate(0x500000);
    CHECK(!N64c::ReplayToShow(pictures, 0x500000, true));
}

static void RunTask(Group& g, uint32_t dl, int matrices)
{
    Task task = { dl, 100, (uint32_t)g.mtx.size(), 0 };
    if (auto* target = g.CaptureTarget())
        for (int i = 0; i < matrices; i++)
            target->push_back({ {}, 0 });
    task.mtx_end = (uint32_t)g.mtx.size();
    g.AddTask(task);
}

int main()
{
    TripleBufferReplay();
    SequenceReplay();
    Group pending;
    for (uint32_t i = 0; i < 100000; i++)
        RunTask(pending, 0x1000 + i, 1131);
    CHECK(pending.task_count == 100000);
    CHECK(pending.tasks.size() == 1);
    CHECK(pending.tasks[0].dl == 0x1000);
    CHECK(pending.mtx.size() == 1131);
    CHECK(!pending.Single());

    pending = {};
    RunTask(pending, 0x2000, 7);
    CHECK(pending.Single() && pending.tasks.size() == 1 && pending.mtx.size() == 7);
    CHECK(!pending.CapturesNext());

    pending = {};
    CHECK(pending.task_count == 0 && pending.tasks.empty() && pending.mtx.empty());
    CHECK(pending.CapturesNext() && pending.CaptureTarget() == &pending.mtx);
    for (int pass = 0; pass < 1000; pass++) {
        pending = {};
        RunTask(pending, 0x3000, 4);
    }
    CHECK(pending.mtx.size() == 4);

    std::printf("f3d capture: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
