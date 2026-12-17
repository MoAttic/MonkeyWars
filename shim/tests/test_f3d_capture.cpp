// SPDX-License-Identifier: GPL-3.0-or-later
// A frame-loop pass that runs a great many graphics tasks (a loading screen) must not make the unlock's matrix capture
// grow with them (pp-4p-match poll 28975: 8.4 million captured matrices, std::bad_alloc), and a pass with no task
// leaves nothing behind for the next.
#include "../fast3d/f3d_group.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
struct Mtx { float m[16]; uint8_t params; };
struct Task { uint32_t dl, commands, mtx_begin, mtx_end; };
using Group = N64c::F3dGroup<Mtx, Task>;

struct Projection {
    float mf[4][4]{};
};

static Projection YawProjection(float degrees)
{
    const float radians = degrees * 0.01745329252f;
    const float c = std::cos(radians), s = std::sin(radians);
    return {{{c, 0, -s, -s}, {0, 1, 0, 0}, {s, 0, c, c}, {0, 0, -16, 0}}};
}

// The game says when a camera was cut. Nothing else decides it: a fast turn is a step of the same camera and glides, a
// spawn next to the old position is a cut whatever the matrices look like.
static void ProjectionCuts()
{
    using N64c::CanBlendProjection;
    CHECK(CanBlendProjection(1, 1, false));
    CHECK(!CanBlendProjection(1, 1, true));  // the game cut this camera
    CHECK(!CanBlendProjection(1, 2, false)); // another camera is another view
    CHECK(!CanBlendProjection(0, 0, false)); // no camera named
}

// A turn of any size between two game frames is interpolated as a turn: it is no cut, and a spawn next to the old
// position (nearly the same matrix) is not a turn to glide through.
static void ProjectionLerpIsExplicit()
{
    const auto before = YawProjection(359);
    const auto whip = YawProjection(47);
    const auto half = N64c::LerpProjection(before, whip, 0.5f);
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            CHECK(std::fabs(half.mf[row][column] - (before.mf[row][column] + whip.mf[row][column]) * 0.5f) < 1e-6f);
    const auto start = N64c::LerpProjection(before, whip, 0.0f), end = N64c::LerpProjection(before, whip, 1.0f);
    CHECK(start.mf[0][0] == before.mf[0][0] && end.mf[0][0] == whip.mf[0][0]);
}

// A menu's head or preview turns a fixed angle each game frame. Drawn at 60 and at 120 pictures a second with the game
// at 30, every picture of a game frame shows its own angle (one step per picture), and the turn each second is the
// game's own, whatever the drawn rate.
static void MenuMatrixBlend()
{
    struct Rec { uint8_t params; };
    struct M { float mf[4][4]; };
    std::vector<Rec> a{{1}, {2}}, b{{1}, {2}}, c{{1}}, d{{1}, {3}};
    CHECK(N64c::SameMatrixKinds(a, b));
    CHECK(!N64c::SameMatrixKinds(a, c));
    CHECK(!N64c::SameMatrixKinds(a, d));
    CHECK(!N64c::SameMatrixKinds(std::vector<Rec>{}, std::vector<Rec>{}));
    const float step = 12.0f * 3.14159265f / 180.0f; // the turn of one game frame
    for (int drawn : {60, 120}) {
        const int per_frame = drawn / 30;
        float last = 0, travelled = 0;
        bool first = true;
        int distinct = 0;
        for (int frame = 0; frame < 10; frame++) {
            const auto yaw = [&](int n) {
                M m{};
                m.mf[0][0] = std::cos(step * n); m.mf[0][2] = -std::sin(step * n);
                m.mf[2][0] = std::sin(step * n); m.mf[2][2] = std::cos(step * n);
                m.mf[1][1] = 1; m.mf[3][3] = 1;
                return m;
            };
            struct Placed { M value; uint32_t object; };
            const Placed before{yaw(frame), 0x2400}, after{yaw(frame + 1), 0x2400}; // the same head list both frames
            for (int k = 1; k <= per_frame; k++) {
                const M shown = N64c::LerpObjectMatrix(before, after, (float)k / per_frame);
                const float angle = std::atan2(shown.mf[2][0], shown.mf[0][0]);
                if (first || std::fabs(angle - last) > 1e-5f) distinct++;
                if (!first) travelled += std::fabs(angle - last);
                first = false;
                last = angle;
            }
        }
        CHECK(distinct == per_frame * 10); // a new picture for every drawn frame
        CHECK(std::fabs(travelled - step * 10) < step * 1.0f); // ten game frames turn the same at 60 and at 120
    }
}

// Two matrices at the same place of two game frames are one object when they draw the same list. A small turn of
// another object (the next weapon drawn at the same place) is not a step of the first, and a large turn of one object
// is: the identity decides, never the size of the change.
static void ObjectIdentityDecidesBlend()
{
    struct M { float mf[4][4]; };
    struct Placed { M value; uint32_t object; };
    const auto yaw = [](float degrees) {
        const float r = degrees * 3.14159265f / 180.0f;
        M m{};
        m.mf[0][0] = std::cos(r); m.mf[0][2] = -std::sin(r);
        m.mf[2][0] = std::sin(r); m.mf[2][2] = std::cos(r);
        m.mf[1][1] = 1; m.mf[3][3] = 1;
        return m;
    };
    const Placed rifle{yaw(0), 0x3000}, rifle_turned{yaw(60), 0x3000}, pistol{yaw(1), 0x3800};
    const M swing = N64c::LerpObjectMatrix(rifle, rifle_turned, 0.5f);
    CHECK(std::fabs(swing.mf[0][0] - (1.0f + std::cos(60 * 3.14159265f / 180.0f)) * 0.5f) < 1e-6f);
    const M other = N64c::LerpObjectMatrix(rifle, pistol, 0.5f);
    CHECK(std::memcmp(&other, &pistol.value, sizeof other) == 0);
    uint32_t object = 0;
    N64c::NoteObjectList(object, 0x3000); // the part's own list
    N64c::NoteObjectList(object, 0x5000); // a later list the same matrix still applies to
    CHECK(object == 0x3000);
}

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

// jPJM4_yd2AVF: a match opens on a cinematic while the cartridge sequence is up (the menu says so until the player
// skips it), and every replay was hidden then, so the opening never interpolated. A replay that blends a 3D camera
// shows through a sequence, a menu or movie replay still does not, and no sequence shows any.
static void SequenceReplay()
{
    struct Picture { uint64_t serial; uint32_t surface; bool blend_projection; };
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

// What n64c_f3d_run does for one task: capture into the group's target, then add the task.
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
    ProjectionCuts();
    ProjectionLerpIsExplicit();
    TripleBufferReplay();
    SequenceReplay();
    Group pending;
    for (uint32_t i = 0; i < 100000; i++)
        RunTask(pending, 0x1000 + i, 1131);
    CHECK(pending.task_count == 100000);
    CHECK(pending.tasks.size() == 1);
    CHECK(pending.tasks[0].dl == 0x1000);
    CHECK(pending.mtx.size() == 1131); // the first task's own, not 113 million
    CHECK(!pending.Single());

    // One task: kept whole, and it is the single task a draw can repeat.
    pending = {};
    RunTask(pending, 0x2000, 7);
    CHECK(pending.Single() && pending.tasks.size() == 1 && pending.mtx.size() == 7);
    CHECK(!pending.CapturesNext());

    // A pass with no task (a group end that finds nothing): the next group starts empty and captures again.
    pending = {};
    CHECK(pending.task_count == 0 && pending.tasks.empty() && pending.mtx.empty());
    CHECK(pending.CapturesNext() && pending.CaptureTarget() == &pending.mtx);
    for (int pass = 0; pass < 1000; pass++) {
        pending = {};
        RunTask(pending, 0x3000, 4);
    }
    CHECK(pending.mtx.size() == 4);

    MenuMatrixBlend();
    ObjectIdentityDecidesBlend();

    std::printf("f3d capture: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
