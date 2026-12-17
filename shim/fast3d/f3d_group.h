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

// The frame to show for a latched surface. While a title prompt or a cartridge sequence is up, its menu and movie
// widgets stay on the picture the game drew, so only a retained frame with an active interpolated 3D camera
// (such as an arena's opening cinematic) may glide.
template <class Ring>
auto* ReplayToShow(Ring& ring, uint32_t surface, bool sequence)
{
    auto* picture = surface ? ring.Find(surface) : nullptr;
    return picture && (!sequence || picture->has_camera_track) ? picture : nullptr;
}

// Tracks the tasks submitted within one frame-loop pass. Only a single-task pass retains a render frame for
// sub-frame interpolation; multi-task passes (such as loading screens) keep nothing beyond the task count.
template <class Mtx, class Task>
struct F3dGroup {
    std::vector<Task> tasks;   // the first task, when there is one
    std::vector<Mtx> mtx;      // optional per-task records (unused by engine-level interpolation)
    uint32_t task_count = 0;   // every task, kept or not
    uint32_t surface = 0;      // the colour image the frame's last task drew to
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
