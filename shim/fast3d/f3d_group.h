// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace N64c {
// The VI can latch an older picture while a newer task is drawing elsewhere.
template <class Picture, size_t Capacity>
class F3dReplayRing {
  public:
    Picture* Find(uint32_t surface)
    {
        for (auto& picture : pictures)
            if (picture.serial && picture.surface == surface)
                return &picture;
        return nullptr;
    }

    Picture& Replace(uint32_t surface)
    {
        auto* existing = Find(surface);
        if (existing) return *existing;
        return *std::min_element(pictures.begin(), pictures.end(),
                                 [](const auto& a, const auto& b) { return a.serial < b.serial; });
    }

    void Invalidate(uint32_t surface)
    {
        if (auto* picture = Find(surface)) picture->serial = 0;
    }

    void Clear()
    {
        for (auto& picture : pictures) picture.serial = 0;
    }

  private:
    std::array<Picture, Capacity> pictures{};
};

// The replay to show for a latched surface. While a title prompt or a cartridge sequence is up, its menu and movie
// widgets stay on the picture the game drew, so only a replay that blends a 3D camera (an arena's opening cinematic)
// may glide.
template <class Ring>
auto* ReplayToShow(Ring& ring, uint32_t surface, bool sequence)
{
    auto* picture = surface ? ring.Find(surface) : nullptr;
    return picture && (!sequence || picture->blend_projection) ? picture : nullptr;
}

// The guest names the camera independently of its alternating matrix storage. The picture of one game frame glides
// toward the next when both draw the same camera and the game did not cut it between them. A cut (a spawn, a camera mode
// set: n64c_f3d_camera_cut) is a new place and not a step, so that frame is shown as drawn. Dynamic match lists
// (projectiles, particles, HUD updates) still share the same camera and blend by interpolating only the current task's
// projection matrix.
inline bool CanBlendProjection(uintptr_t previous_camera, uintptr_t current_camera, bool cut)
{
    return previous_camera && previous_camera == current_camera && !cut;
}

// The projection between its value at the previous game frame and the current one: exact at t = 0 and 1.
template <class Matrix>
Matrix LerpProjection(const Matrix& a, const Matrix& b, float t)
{
    Matrix m;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            m.mf[i][j] = a.mf[i][j] * (1.0f - t) + b.mf[i][j] * t;
    return m;
}

// The object a loaded matrix places is the display list it draws: the first list the RSP calls after the load (the
// gSPMatrix, gSPDisplayList pair of a model part). object is that list's physical address, 0 until the walk calls one.
// A matrix whose geometry the list draws inline calls none, and keeps 0.
inline void NoteObjectList(uint32_t& object, uint32_t list)
{
    if (!object) object = list;
}

// One object's matrix between its previous and current value, for a matrix paired with another by its place in the list
// (a held weapon, a menu's 3D part). The pair is one object when both matrices draw the same list, and then it glides.
// Two objects at the same place (another weapon, another preview) keep the current value. A pair that draws no called
// list has only its place: the matrix kinds in order (SameMatrixKinds) are what pair it.
template <class Rec>
auto LerpObjectMatrix(const Rec& a, const Rec& b, float t) -> decltype(b.value)
{
    if (a.object != b.object)
        return b.value;
    return LerpProjection(a.value, b.value, t);
}

// The matrix at one position of one task is the same object's in the other when both tasks load the same number of
// matrices with the same kinds in the same order. A menu's 3D parts are blended only then.
template <class List>
bool SameMatrixKinds(const List& a, const List& b)
{
    if (a.empty() || a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].params != b[i].params) return false;
    return true;
}

// The held weapon is drawn with matrices the game rebuilds every tick (bone pose, bob, sway, recoil) under the camera
// projection that a blended picture moves between ticks. Left at their own tick value the weapon swims against the
// blended world and snaps back on the next tick. The weapon's matrices of two ticks pair one to one when both ticks
// loaded the same kinds in the same order; those pairs blend with the projection.
template <class List>
List WeaponMatrices(const List& all)
{
    List weapon;
    for (const auto& m : all)
        if (m.weapon) weapon.push_back(m);
    return weapon;
}

template <class List>
bool CanBlendWeapon(const List& previous, const List& current)
{
    return SameMatrixKinds(previous, current);
}

// The graphics tasks one pass of the frame loop ran, kept by the frame-rate unlock so the same lists can be drawn again
// between two game frames. Only a group of exactly one task is ever drawn again (the shape comparison and the extra
// draws take the single task of each group), so a group keeps its first task and that task's matrices and counts the
// rest. A pass of the loop may run any number of tasks (a loading screen runs thousands without returning to the
// loop), so nothing the group holds may grow with their number: 8.4 million matrices of one pass exhausted a 32-bit
// address space.
template <class Mtx, class Task>
struct F3dGroup {
    std::vector<Task> tasks;   // the first task, when there is one
    std::vector<Mtx> mtx;      // the first task's matrices
    uint32_t task_count = 0;   // every task, kept or not
    uint32_t surface = 0;      // the colour image the frame's last task drew to
    // Where the next task's matrices are captured, and whether it needs a copy of game memory: its own only when it
    // is the group's first. A later task makes the group undrawable, so its matrices and memory are never read.
    bool CapturesNext() const { return task_count == 0; }
    std::vector<Mtx>* CaptureTarget() { return CapturesNext() ? &mtx : nullptr; }
    void AddTask(const Task& task)
    {
        if (task_count++ == 0)
            tasks.push_back(task);
    }
    bool Single() const { return task_count == 1; }
};
}
