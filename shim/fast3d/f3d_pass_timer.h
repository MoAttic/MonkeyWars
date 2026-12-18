// SPDX-License-Identifier: GPL-3.0-or-later
// Times the passes of a render task: the whole task, the world seal and the depth region clear. A pass is timed on the
// GPU with two timestamp queries when the context has them (OpenGL 3.3 or GL_EXT_disjoint_timer_query on OpenGL ES), and
// always on the CPU wall clock, so a context without timer queries still reports the time the calls took to issue.
// Results are read a task or more later, when the GPU has reached the end stamp, so timing never stalls the pipeline.
// The GL side resolves its own entry points and needs no GL header.
#pragma once
#include <SDL3/SDL_video.h>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <utility>

namespace N64c {
// Area is the box filter that brings a world target drawn above the native scale down to the picture (F3dWorldTarget::End).
// Present is the picture composed into the window, from the copy of the game surface to the last overlay, before the
// buffer swap. Cover is the menu cover: the copy of the rock and the zoomed draw over the surface (draw_menu_cover).
// Replay is the retained frame the renderer draws after the task: the sub-frame draw of an interpolated picture and the
// materialized game picture (execute_render_frame). A materialized frame inside a task is in the Task time too.
enum class F3dPass { Task = 0, Seal = 1, DepthClear = 2, Area = 3, Present = 4, Cover = 5, Replay = 6 };
inline constexpr int kF3dPassKinds = 7;

// What the passes cost since the totals were last taken: per kind, the passes counted, their GPU time (zero without
// timer queries or after a disjoint timer) and their CPU wall time.
struct F3dPassTotals {
    uint64_t gpu_ns[kF3dPassKinds] = {};
    uint64_t cpu_ns[kF3dPassKinds] = {};
    uint32_t count[kF3dPassKinds] = {};
    bool gpu = false; // the GPU timer answered for at least one pass
};

// A source of GPU timestamps. Stamp records the time the GPU reaches that point and names it with a nonzero id.
class F3dTimerBackend {
  public:
    virtual ~F3dTimerBackend() = default;
    virtual bool Gpu() = 0;
    virtual uint32_t Stamp() = 0;
    virtual bool Ready(uint32_t id) = 0;
    virtual uint64_t Nanoseconds(uint32_t id) = 0;
    // The GPU timer was disturbed (a clock change or a context loss) since it was last asked: its results are void.
    virtual bool Disjoint() = 0;
    virtual void Release(uint32_t id) = 0;
};

class F3dPassTimer {
  public:
    struct Mark {
        F3dPass kind = F3dPass::Task;
        uint32_t start = 0;
        std::chrono::steady_clock::time_point cpu{};
    };

    explicit F3dPassTimer(F3dTimerBackend* source = nullptr) : backend(source) {}

    // Whether a pass takes GPU stamps. Off, every pass is timed on the CPU clock alone and the frame asks the GPU for
    // no query: a measured run (the harness, a trace) turns the stamps on, a played game leaves them off.
    void SetGpuTiming(bool on) { gpu_timing = on; }
    bool GpuTiming() const { return gpu_timing; }

    Mark Begin(F3dPass kind)
    {
        Mark mark;
        mark.kind = kind;
        mark.start = gpu_timing && backend && backend->Gpu() ? backend->Stamp() : 0;
        mark.cpu = std::chrono::steady_clock::now();
        return mark;
    }

    void End(const Mark& mark)
    {
        const auto cpu = std::chrono::steady_clock::now() - mark.cpu;
        Pending done;
        done.kind = mark.kind;
        done.start = mark.start;
        done.end = mark.start ? backend->Stamp() : 0;
        done.cpu_ns = (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(cpu).count();
        pending.push_back(done);
        Collect();
    }

    // Moves the passes whose end stamp the GPU has reached into the totals, in order.
    void Collect()
    {
        bool read_gpu = false;
        while (!pending.empty()) {
            const Pending& front = pending.front();
            if (front.start && !backend->Ready(front.end)) break;
            const int kind = (int)front.kind;
            totals.count[kind] += 1;
            totals.cpu_ns[kind] += front.cpu_ns;
            __atomic_add_fetch(&lifetime_count[kind], 1, __ATOMIC_RELAXED);
            __atomic_add_fetch(&lifetime_cpu_ns[kind], front.cpu_ns, __ATOMIC_RELAXED);
            if (front.start) {
                const uint64_t from = backend->Nanoseconds(front.start), to = backend->Nanoseconds(front.end);
                read_gpu = true;
                results.push_back({kind, to > from ? to - from : 0});
                backend->Release(front.start);
                backend->Release(front.end);
            }
            pending.pop_front();
        }
        if (!read_gpu) return;
        const bool disturbed = backend->Disjoint();
        for (const auto& result : results) {
            if (disturbed) continue;
            totals.gpu_ns[result.first] += result.second;
            totals.gpu = true;
            __atomic_add_fetch(&lifetime_gpu_ns[result.first], result.second, __ATOMIC_RELAXED);
            __atomic_store_n(&lifetime_gpu, true, __ATOMIC_RELAXED);
        }
        results.clear();
    }

    F3dPassTotals Take()
    {
        Collect();
        return std::exchange(totals, {});
    }

    // What every pass has cost since the timer began, which Take does not reset. Safe to read from another thread: it
    // never reads a GPU result itself, so it lags the passes the graphics thread has not collected yet.
    F3dPassTotals Lifetime() const
    {
        F3dPassTotals out;
        for (int kind = 0; kind < kF3dPassKinds; ++kind) {
            out.count[kind] = (uint32_t)__atomic_load_n(&lifetime_count[kind], __ATOMIC_RELAXED);
            out.cpu_ns[kind] = __atomic_load_n(&lifetime_cpu_ns[kind], __ATOMIC_RELAXED);
            out.gpu_ns[kind] = __atomic_load_n(&lifetime_gpu_ns[kind], __ATOMIC_RELAXED);
        }
        out.gpu = __atomic_load_n(&lifetime_gpu, __ATOMIC_RELAXED);
        return out;
    }

    size_t Waiting() const { return pending.size(); }

  private:
    struct Pending {
        F3dPass kind;
        uint32_t start, end;
        uint64_t cpu_ns;
    };
    F3dTimerBackend* backend;
    bool gpu_timing = true;
    std::deque<Pending> pending;
    std::deque<std::pair<int, uint64_t>> results;
    F3dPassTotals totals;
    uint64_t lifetime_count[kF3dPassKinds] = {}, lifetime_cpu_ns[kF3dPassKinds] = {}, lifetime_gpu_ns[kF3dPassKinds] = {};
    bool lifetime_gpu = false;
};

// Times the scope it is declared in. A null timer times nothing.
class F3dPassScope {
  public:
    F3dPassScope(F3dPassTimer* timer, F3dPass kind) : timer(timer)
    {
        if (timer) mark = timer->Begin(kind);
    }
    ~F3dPassScope()
    {
        if (timer) timer->End(mark);
    }
    F3dPassScope(const F3dPassScope&) = delete;
    F3dPassScope& operator=(const F3dPassScope&) = delete;

  private:
    F3dPassTimer* timer;
    F3dPassTimer::Mark mark;
};

// Times a stretch of one function that ends before the function does: End closes it, and leaving the scope closes it
// if End has not.
class F3dPassSpan {
  public:
    F3dPassSpan(F3dPassTimer* timer, F3dPass kind) : timer(timer)
    {
        if (timer) mark = timer->Begin(kind);
    }
    ~F3dPassSpan() { End(); }
    void End()
    {
        if (timer) timer->End(mark);
        timer = nullptr;
    }
    F3dPassSpan(const F3dPassSpan&) = delete;
    F3dPassSpan& operator=(const F3dPassSpan&) = delete;

  private:
    F3dPassTimer* timer;
    F3dPassTimer::Mark mark;
};

#ifdef _WIN32
#define N64C_TIMER_GL_CALL __stdcall
#else
#define N64C_TIMER_GL_CALL
#endif

// The GL timestamp queries, resolved on first use in the context current then. Absent entry points leave Gpu() false.
class F3dGlTimerBackend final : public F3dTimerBackend {
  public:
    bool Gpu() override
    {
        if (!probed) Probe();
        return available;
    }
    uint32_t Stamp() override
    {
        unsigned id = 0;
        gen_queries(1, &id);
        query_counter(id, kTimestamp);
        return id;
    }
    bool Ready(uint32_t id) override
    {
        unsigned ready = 0;
        get_query_uiv(id, kResultAvailable, &ready);
        return ready != 0;
    }
    uint64_t Nanoseconds(uint32_t id) override
    {
        unsigned long long value = 0;
        get_query_ui64v(id, kResult, &value);
        return value;
    }
    bool Disjoint() override
    {
        if (!es) return false;
        int disjoint = 0;
        get_integerv(kGpuDisjoint, &disjoint);
        return disjoint != 0;
    }
    void Release(uint32_t id) override
    {
        const unsigned name = id;
        delete_queries(1, &name);
    }

  private:
    static constexpr unsigned kTimestamp = 0x8E28, kResultAvailable = 0x8867, kResult = 0x8866, kGpuDisjoint = 0x8FBB;
    static constexpr unsigned kVersion = 0x1F02, kExtensions = 0x1F03;
    using GenFn = void(N64C_TIMER_GL_CALL*)(int, unsigned*);
    using DeleteFn = void(N64C_TIMER_GL_CALL*)(int, const unsigned*);
    using CounterFn = void(N64C_TIMER_GL_CALL*)(unsigned, unsigned);
    using UivFn = void(N64C_TIMER_GL_CALL*)(unsigned, unsigned, unsigned*);
    using Ui64vFn = void(N64C_TIMER_GL_CALL*)(unsigned, unsigned, unsigned long long*);
    using IntegervFn = void(N64C_TIMER_GL_CALL*)(unsigned, int*);
    using StringFn = const unsigned char*(N64C_TIMER_GL_CALL*)(unsigned);

    template <class Fn> static Fn Resolve(const char* name)
    {
        return reinterpret_cast<Fn>(SDL_GL_GetProcAddress(name));
    }

    void Probe()
    {
        probed = true;
        const auto get_string = Resolve<StringFn>("glGetString");
        get_integerv = Resolve<IntegervFn>("glGetIntegerv");
        if (!get_string || !get_integerv) return;
        const char* version = reinterpret_cast<const char*>(get_string(kVersion));
        if (!version) return;
        es = std::strstr(version, "OpenGL ES") != nullptr;
        if (es) {
            const char* extensions = reinterpret_cast<const char*>(get_string(kExtensions));
            if (!extensions || !std::strstr(extensions, "GL_EXT_disjoint_timer_query")) return;
            gen_queries = Resolve<GenFn>("glGenQueriesEXT");
            delete_queries = Resolve<DeleteFn>("glDeleteQueriesEXT");
            query_counter = Resolve<CounterFn>("glQueryCounterEXT");
            get_query_uiv = Resolve<UivFn>("glGetQueryObjectuivEXT");
            get_query_ui64v = Resolve<Ui64vFn>("glGetQueryObjectui64vEXT");
        } else {
            int major = 0, minor = 0;
            if (std::sscanf(version, "%d.%d", &major, &minor) != 2 || major < 3 || (major == 3 && minor < 3)) return;
            gen_queries = Resolve<GenFn>("glGenQueries");
            delete_queries = Resolve<DeleteFn>("glDeleteQueries");
            query_counter = Resolve<CounterFn>("glQueryCounter");
            get_query_uiv = Resolve<UivFn>("glGetQueryObjectuiv");
            get_query_ui64v = Resolve<Ui64vFn>("glGetQueryObjectui64v");
        }
        available = gen_queries && delete_queries && query_counter && get_query_uiv && get_query_ui64v;
    }

    bool probed = false, available = false, es = false;
    GenFn gen_queries = nullptr;
    DeleteFn delete_queries = nullptr;
    CounterFn query_counter = nullptr;
    UivFn get_query_uiv = nullptr;
    Ui64vFn get_query_ui64v = nullptr;
    IntegervFn get_integerv = nullptr;
};
} // namespace N64c
