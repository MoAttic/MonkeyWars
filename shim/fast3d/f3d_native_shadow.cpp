// SPDX-License-Identifier: GPL-3.0-or-later
#include "f3d_native_raster.h"
#include "f3d_native_shadow.h"
#include "f3d_report_once.h"
#include "n64c_f3d.h"

#include <cstdio>
#include <mutex>
#include <new>

namespace {

using namespace N64c;

struct ObservedRectangle {
    uint32_t address;
    unsigned width;
    std::array<uint32_t, 4> words;
    std::vector<Preset21NativePixel> pixels;

    bool Matches(const Preset21Draw& request, uintptr_t ram) const
    {
        const auto [w0, w1, w2, w3] = words;
        const NativeRect rect{w1 >> 12 & 0xfff, w1 & 0xfff, w0 >> 12 & 0xfff, w0 & 0xfff};
        return address == request.color_image - ram && width == request.image_width && rect == request.rectangle &&
               (w1 >> 24 & 7) == request.tile && int16_t(w2 >> 16) == request.s && int16_t(w2) == request.t &&
               int16_t(w3 >> 16) == request.ds && int16_t(w3) == request.dt;
    }
};

RdpMemorySample DecodeMemory(uint32_t sample)
{
    const uint16_t rgba16 = (sample >> 16 & 0xf800) | (sample >> 13 & 0x7c0) | (sample >> 10 & 0x3e) | (sample >> 7 & 1);
    return {rgba16, uint8_t(sample >> 5 & 3)};
}

class TaskShadow final : public Preset21RasterSource {
  public:
    TaskShadow(const N64cGfxMem& memory, uint32_t dl, uint32_t task, const ShadowRequest& request)
        : memory(memory), dl(dl), task(task), asked(request) {}

    bool Read(const Preset21Draw& request, Preset21Packet& packet) override
    {
        if (!started) {
            started = true;
            const N64cRasterShadowSink sink{this, BeginRectangle, ReadPixel};
            // The RSP interpreter and the software RDP worker pool are process-wide.
            static std::mutex replay_mutex;
            const std::lock_guard lock(replay_mutex);
            ready = n64c_raster_shadow(&memory, dl, task, &asked.cartridge, &sink) != 0;
        }
        if (refused) return false; // the cause was said when the task first fell back
        if (!ready) return Fallback(refused, "the shadow run of the task did not complete");
        if (next == rectangles.size()) return Fallback(refused, "the draw is not one the shadow run made");
        const auto& draw = rectangles[next];
        if (!draw.Matches(request, reinterpret_cast<uintptr_t>(memory.base)))
            return Fallback(refused, "the draw differs from the shadow run's rectangle");
        ++next;
        return storage.Build(Preset21WriteBounds(request), false, draw.pixels, packet);
    }

  private:
    // The transition draw the replay cannot serve takes Fast3D's ordinary GL path: its dither and coverage then differ
    // from the cartridge's. Each cause says so once and is counted.
    static bool Fallback(bool& task_refused, const char* cause)
    {
        task_refused = true;
        static ReportOnce reported;
        const std::string message = std::string("transition replay refused: ") + cause;
        if (reported.First(message)) std::fprintf(stderr, "boot-gl: %s, the ordinary draw takes its place\n", message.c_str());
        return false;
    }

    static int BeginRectangle(void* user, uint32_t address, unsigned width, const uint32_t words[4])
    {
        auto& task = *static_cast<TaskShadow*>(user);
        try {
            task.rectangles.push_back({address, width, {words[0], words[1], words[2], words[3]}, {}});
        } catch (const std::bad_alloc&) {
            return 0;
        }
        return 1;
    }

    static uint16_t ReadPixel(void* user, unsigned x, unsigned y, uint32_t rgba, uint32_t prior, uint32_t current)
    {
        auto& task = *static_cast<TaskShadow*>(user);
        const RdpCombinerSample source{{uint8_t(rgba >> 24), uint8_t(rgba >> 16), uint8_t(rgba >> 8)}, uint8_t(rgba)};
        const auto previous = DecodeMemory(prior);
        const auto destination = DecodeMemory(current);
        try {
            task.rectangles.back().pixels.push_back({x, y, source, previous, destination});
        } catch (const std::bad_alloc&) {
            return 0;
        }
        return BlendPreset21(x, y, source, previous, destination);
    }

    const N64cGfxMem& memory;
    uint32_t dl, task;
    ShadowRequest asked;
    bool started = false, ready = false, refused = false;
    size_t next = 0;
    Preset21PacketStorage storage;
    std::vector<ObservedRectangle> rectangles;
};

} // namespace

extern "C" int n64c_f3d_run_task(N64cF3d* f3d, const N64cGfxMem* memory, uint32_t dl, uint32_t task, N64cDlStats* stats)
{
    // The one request a task's replay makes: the game's scaled transition draws (f3d_native_preset21.h).
    TaskShadow source{*memory, dl, task, kPreset21Request};
    return n64c_f3d_run_native(f3d, memory, dl, stats, source, kPreset21Request);
}
