// SPDX-License-Identifier: GPL-3.0-or-later
// Fast3D switches render targets inside Interpreter::Run, below the shim, so this backend sits between the interpreter and
// LUS's OpenGL backend and forwards every call. It adds what Fast3D lacks: multisampled companions of the game's colour
// images, resolved when the image is read, and the world pass drawn into its own target at the render scale and
// composited back (BeginWorld, EndWorld).
#pragma once
#include "fast/backends/gfx_rendering_api.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <deque>
#include <vector>
#include <functional>
#include <map>
#include <set>
#include <algorithm>
#include <array>
#include <unordered_map>
#include <utility>
#include "../gfx/n64c_world_scale.h"
#include "f3d_2d_enhance.h"
#include "f3d_dynamic_lights.h"
#include "f3d_range_hash.h"
#include "f3d_world_pass.h"
#include "f3d_menu_font.h"
#include "f3d_pass_timer.h"

namespace N64c {
// Called after each draw call the GL finishes (n64c_f3d_set_progress_hook).
inline void (*g_progress_hook)() = nullptr;
// The harness's draw log (n64c_f3d_draw_log): one line a draw of the frames from `skip` for `frames` frames, so a task's
// overdraw can be measured offline. Off (no file) it costs the one atomic read a draw already pays for its counts.
struct F3dDrawLog {
    std::atomic<FILE*> file{nullptr};
    unsigned skip = 0, frames = 0, seen = 0;
};
inline F3dDrawLog g_draw_log;
struct F3dWorldResult {
    int id;
    uint32_t width, height;
};
// What the interpreter asked of the GL through this backend since the counts were last taken: draw calls, changes of
// the bound target, and world seals. Tris counts the triangles of those draws. Font counts the draws made while the
// menu font span was open, and small the draws of two triangles or fewer, which are single rectangles.
struct F3dDrawCounts {
    uint32_t draws = 0, binds = 0, seals = 0, tris = 0, font = 0, small = 0;
    // What changed since the draw before, so each draw is counted under every reason that set it apart: a texture, a
    // shader, a scissor, a viewport, the depth or alpha state, or nothing the backend saw (a uniform or a full buffer).
    uint32_t by_texture = 0, by_shader = 0, by_scissor = 0, by_viewport = 0, by_state = 0, by_none = 0;
    // The textures put on the GPU (uploads, and their texels) and the distinct textures the draws selected. A draw that
    // changes the texture to one the frame used before shows as a texture change with no upload.
    uint32_t uploads = 0, upload_texels = 0, distinct = 0;
    // The pixels of the scissors the draws were made under. It bounds the fill a screen asks of the GPU.
    uint64_t scissor_pixels = 0;
    // The whole target passes of the task: copies between targets, colour clears, depth region clears, readbacks to the
    // CPU, multisample resolves, and target (re)allocations. The largest tracked colour target is in pixels.
    uint32_t copies = 0, clears = 0, depth_clears = 0, readbacks = 0, resolves = 0, reallocations = 0;
    uint64_t largest_target = 0;
    // The pixels the world seals covered, each clipped to its surface.
    uint64_t seal_pixels = 0;
    // The seals a range kept from an earlier frame stood in for: render passes the task did not make.
    uint32_t seal_hits = 0;
    // The world ranges sealed in place, and how many of them differ from the range in the same place of the task before,
    // by part: the state calls by kind (shader, texture, sampler, depth, viewport, scissor, alpha, filter, prim depth,
    // noise), then the vertices, then the light and 2D state.
    uint32_t ranges_seen = 0;
    uint32_t ranges_part_changed[12] = {};
    uint64_t gl_draw_ns = 0; // time inside the GL draw calls: what the driver spends before the call returns
};
class F3dTargetSync final : public Fast::GfxRenderingAPI {
  public:
    explicit F3dTargetSync(Fast::GfxRenderingAPI& inner, std::function<int()> create_color_target = {},
                           std::function<bool()> color_target_complete = {})
        : in(inner), create_color_target(std::move(create_color_target)),
          color_target_complete(std::move(color_target_complete)) {}
    // The interpreter always sees the existing colour image ID. Draw multisampled into
    // a matching companion, then resolve into the original for VI copies, textures and readback.
    // n64_width x n64_height is the N64 image the surface is drawn for (0 when unknown): the seal closes gap runs up to
    // one N64 pixel at the surface's scale (F3dSealReachFor).
    void TrackColorSurface(int id, uint32_t width, uint32_t height, uint32_t n64_width = 0, uint32_t n64_height = 0)
    {
        auto& surface = color_surfaces.try_emplace(id, ColorSurface{width, height}).first->second;
        if (n64_width && n64_height) {
            surface.n64_width = n64_width;
            surface.n64_height = n64_height;
        }
    }
    void SetColorSamples(uint32_t samples) { color_samples = samples; }
    // The pass seals each world range: drawn into the world target at the scale when redirect holds on a single sampled
    // surface, else in place on the surface the range drew into (single sampled or multisampled before resolve).
    void ConfigureWorldPass(F3dWorldPass* pass, int id, int scale, bool redirect)
    {
        world_pass = pass;
        if (world_pass) world_pass->SetPassTimer(pass_timer);
        world_id = redirect && color_samples <= 1 ? id : -1;
        world_scale = scale;
    }
    void BeginWorld()
    {
        in_world = world_pass != nullptr;
        for (F3dRangeHash& part : state_parts) part.Reset();
        vertex_hash.Reset();
        light_hash.Reset();
        seal_id = -1;
        seal_fb = -1;
        seal_samples = 0;
        seal_clip = {};
        seal_drawn = seal_mixed = seal_has_clip = false;
    }
    F3dWorldResult EndWorld()
    {
        if (in_world && !world_bound) SealInPlace();
        in_world = false;
        if (!world_bound) return {-1, 0, 0};
        world_pass->SetSealReach(ReachOf(world_id, world_height));
        world_pass->End(native_width, native_height, world_clip, world_scale > 100);
        world_bound = false;
        SetViewport(viewport.x, viewport.y, viewport.width, viewport.height);
        SetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
        if (!world_drawn || world_clip.width <= 0 || world_clip.height <= 0) return {-1, 0, 0};
        return {world_id, (uint32_t)world_width, (uint32_t)world_height};
    }
    bool WorldBound() const { return world_bound; }
    // Puts the sealed colour of a range that repeats from one task to the next back in place of sealing it again.
    void SetSealCache(bool enabled)
    {
        if (!enabled) DropSealedRanges();
        seal_cache_on = enabled;
    }
    // Ends a task: a kept seal is released once its range stays away longer than the longest gap it was seen to keep,
    // so the kept colour never outgrows what a frame draws. A range that cycles through pictures comes back after as
    // many tasks as the cycle has, and its seal waits for it.
    void EndTask()
    {
        ++task_serial;
        range_slot = 0;
        for (size_t i = 0; i < saved_keys.size();) {
            const auto at = sealed_ranges.find(saved_keys[i]);
            if (at != sealed_ranges.end() && at->second.last_seen + at->second.span >= task_serial) {
                ++i;
                continue;
            }
            if (at != sealed_ranges.end()) {
                if (at->second.saved && world_pass) world_pass->DropSealed(at->second.saved);
                at->second.saved = 0;
                if (!at->second.sightings) sealed_ranges.erase(at);
            }
            saved_keys[i] = saved_keys.back();
            saved_keys.pop_back();
        }
    }
    // Times the seals and depth region clears into timer, or none for a null timer.
    void SetPassTimer(F3dPassTimer* timer)
    {
        pass_timer = timer;
        if (world_pass) world_pass->SetPassTimer(timer);
    }
    F3dDrawCounts TakeCounts()
    {
        counts.distinct = (uint32_t)selected.size();
        selected.clear();
        for (const auto& entry : color_surfaces)
            counts.largest_target = std::max(counts.largest_target, (uint64_t)entry.second.width * entry.second.height);
        total.draws += counts.draws;
        total.binds += counts.binds;
        total.seals += counts.seals;
        total.gl_draw_ns += counts.gl_draw_ns;
        return std::exchange(counts, {});
    }
    // Every count since the backend opened: the counts already taken plus the ones still open.
    F3dDrawCounts Totals() const
    {
        F3dDrawCounts out{};
        out.draws = total.draws + counts.draws;
        out.binds = total.binds + counts.binds;
        out.seals = total.seals + counts.seals;
        out.gl_draw_ns = total.gl_draw_ns + counts.gl_draw_ns;
        return out;
    }

    const char* GetName() override { return in.GetName(); }
    int GetMaxTextureSize() override { return in.GetMaxTextureSize(); }
    Fast::GfxClipParameters GetClipParameters() override { return in.GetClipParameters(); }
    void UnloadShader(Fast::ShaderProgram* p) override { in.UnloadShader(p); }
    void LoadShader(Fast::ShaderProgram* p) override
    {
        changed |= kShaderChange;
        MixPart(kPartShader, reinterpret_cast<uintptr_t>(p));
        log_shader = p;
        in.LoadShader(p);
    }
    void ClearShaderCache() override { in.ClearShaderCache(); }
    Fast::ShaderProgram* CreateAndLoadNewShader(uint64_t a, uint64_t b) override
    {
        Fast::ShaderProgram* p = in.CreateAndLoadNewShader(a, b);
        if (g_draw_log.file.load(std::memory_order_relaxed) && p) log_shader_ids[p] = {a, b};
        return p;
    }
    Fast::ShaderProgram* LookupShader(uint64_t a, uint64_t b) override
    {
        Fast::ShaderProgram* p = in.LookupShader(a, b);
        if (g_draw_log.file.load(std::memory_order_relaxed) && p) log_shader_ids[p] = {a, b};
        return p;
    }
    void ShaderGetInfo(Fast::ShaderProgram* p, uint8_t* n, bool u[2]) override { in.ShaderGetInfo(p, n, u); }
    uint32_t NewTexture() override
    {
        DropSealedRanges();
        return in.NewTexture();
    }
    void SelectTexture(int tile, uint32_t id) override
    {
        changed |= kTextureChange;
        selected.insert(id);
        MixPart(kPartTexture, tile);
        MixPart(kPartTexture, id);
        in.SelectTexture(tile, id);
    }
    void UploadTexture(const uint8_t* b, uint32_t w, uint32_t h) override
    {
        changed |= kTextureChange;
        ++counts.uploads;
        counts.upload_texels += w * h;
        // A texture put on the GPU may hold new texels under a name a range used before: no kept seal is trusted past it.
        DropSealedRanges();
        in.UploadTexture(b, w, h);
    }
    void SetSamplerParameters(int s, bool l, uint32_t a, uint32_t b) override
    {
        changed |= kTextureChange;
        MixPart(kPartSampler, s);
        MixPart(kPartSampler, l);
        MixPart(kPartSampler, a);
        MixPart(kPartSampler, b);
        in.SetSamplerParameters(s, l, a, b);
    }
    void SetDepthTestAndMask(bool t, bool m) override
    {
        changed |= kStateChange;
        MixPart(kPartDepth, t);
        MixPart(kPartDepth, m);
        log_depth_test = t;
        log_depth_mask = m;
        in.SetDepthTestAndMask(t, m);
    }
    void SetZmodeDecal(bool d) override
    {
        changed |= kStateChange;
        MixPart(kPartDepth, d);
        in.SetZmodeDecal(d);
    }
    void SetViewport(int x, int y, int w, int h) override
    {
        changed |= kViewportChange;
        MixPart(kPartViewport, x);
        MixPart(kPartViewport, y);
        MixPart(kPartViewport, w);
        MixPart(kPartViewport, h);
        viewport = {x, y, w, h};
        const auto area = MapWorldRect(viewport);
        in.SetViewport(area.x, area.y, area.width, area.height);
    }
    void SetScissor(int x, int y, int w, int h) override
    {
        changed |= kScissorChange;
        MixPart(kPartScissor, x);
        MixPart(kPartScissor, y);
        MixPart(kPartScissor, w);
        MixPart(kPartScissor, h);
        scissor = {x, y, w, h};
        const auto area = MapWorldRect(scissor);
        in.SetScissor(area.x, area.y, area.width, area.height);
    }
    void SetUseAlpha(bool a) override
    {
        changed |= kStateChange;
        MixPart(kPartAlpha, a);
        log_alpha = a;
        in.SetUseAlpha(a);
    }
    // One line of the draw log: frame, target, the pixels the draw reaches (its triangles' box inside its scissor, in
    // the target's pixels), blend, depth test and mask, the shader's two ids and the triangle count.
    void LogDraw(float b[], size_t n, size_t t)
    {
        FILE* file = g_draw_log.file.load(std::memory_order_relaxed);
        if (!file || g_draw_log.seen < g_draw_log.skip || g_draw_log.seen >= g_draw_log.skip + g_draw_log.frames) return;
        const auto ids = log_shader_ids.find(log_shader);
        const F3dWorldRect reach = scissor.width > 0 && scissor.height > 0
                                       ? F3dDrawnRect(b, n, t, viewport, scissor, 0)
                                       : F3dWorldRect{0, 0, 0, 0};
        std::fprintf(file, "d %u %d %d %d %d %d %d %d %d %d %d %d %d %d %d %llx %llx %zu\n", g_draw_log.seen - g_draw_log.skip,
                     active_color, reach.x, reach.y, reach.width, reach.height, scissor.x, scissor.y, scissor.width,
                     scissor.height, log_alpha ? 1 : 0, log_depth_test ? 1 : 0, log_depth_mask ? 1 : 0, viewport.width,
                     viewport.height, ids == log_shader_ids.end() ? 0ull : (unsigned long long)ids->second[0],
                     ids == log_shader_ids.end() ? 0ull : (unsigned long long)ids->second[1], t);
    }
    void DrawTriangles(float b[], size_t n, size_t t) override
    {
        LogDraw(b, n, t);
        MixDraw(b, n, t);
        // The composite covers what the world pass drew: the union of the scissors of its draws. It leaves the picture
        // behind the pass intact outside that area, whichever draw comes first.
        if (world_bound && scissor.width > 0 && scissor.height > 0) {
            world_clip = world_drawn ? UnionRect(world_clip, scissor) : scissor;
            world_drawn = true;
            ++world_draw_serial;
        }
        // A range drawn in place is sealed on its one surface, over the union of the pixels its draws reach: the box of
        // each draw's triangles, grown by the widest gap the seal closes, inside the draw's scissor. A draw whose
        // triangles cannot be bounded reaches its whole scissor, as before.
        if (in_world && !world_bound && scissor.width > 0 && scissor.height > 0) {
            const F3dWorldRect drawn = F3dDrawnRect(b, n, t, viewport, scissor, kMaxSealReach + 1);
            if (drawn.width > 0 && drawn.height > 0) {
                seal_clip = seal_has_clip ? UnionRect(seal_clip, drawn) : drawn;
                seal_has_clip = true;
            }
            if (!seal_drawn) {
                seal_id = drawing_id;
                seal_fb = drawing_fb;
                seal_samples = drawing_samples;
            }
            seal_drawn = true;
            seal_mixed = seal_mixed || drawing_fb == -1 || drawing_fb != seal_fb;
        }
        if (active_color != -1) active_dirty = true;
        ++counts.draws;
        counts.tris += (uint32_t)t;
        if (scissor.width > 0 && scissor.height > 0)
            counts.scissor_pixels += (uint64_t)scissor.width * (uint64_t)scissor.height;
        if (g_menu_font) ++counts.font;
        if (t <= 2) ++counts.small;
        counts.by_texture += (changed & kTextureChange) != 0;
        counts.by_shader += (changed & kShaderChange) != 0;
        counts.by_scissor += (changed & kScissorChange) != 0;
        counts.by_viewport += (changed & kViewportChange) != 0;
        counts.by_state += (changed & kStateChange) != 0;
        counts.by_none += changed == 0;
        changed = 0;
        const auto gl_start = std::chrono::steady_clock::now();
        in.DrawTriangles(b, n, t);
        counts.gl_draw_ns += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(
                                 std::chrono::steady_clock::now() - gl_start).count();
        if (g_progress_hook) g_progress_hook();
    }
    void Init() override { in.Init(); }
    void OnResize() override { in.OnResize(); }
    void StartFrame() override
    {
        if (g_draw_log.file.load(std::memory_order_relaxed)) ++g_draw_log.seen;
        in.StartFrame();
    }
    void EndFrame() override { in.EndFrame(); }
    void FinishRender() override { in.FinishRender(); }
    int CreateFramebuffer() override { return in.CreateFramebuffer(); }
    void UpdateFramebufferParameters(int id, uint32_t w, uint32_t h, uint32_t msaa, bool invert, bool target, bool depth,
                                     bool extract) override
    {
        in.UpdateFramebufferParameters(id, w, h, msaa, invert, target, depth, extract);
        // A reallocation is a target given a size or sample count it did not hold. The present restates the window's
        // own size on every picture, and that call reallocates nothing: counted, it read as one reallocation per task.
        const auto shape = std::array<uint32_t, 3>{w, h, msaa};
        if (const auto [held, added] = parameter_shapes.try_emplace(id, shape); added || held->second != shape) {
            held->second = shape;
            ++counts.reallocations;
        }
        if (auto surface = color_surfaces.find(id); surface != color_surfaces.end()) {
            surface->second.width = w;
            surface->second.height = h;
        }
        // A render target the GL (re)allocates holds undefined texels until something draws them: whatever the memory
        // last held on NVIDIA, zeros on Mesa. The in place seal reads a view's depth across its whole clip, a replay
        // draws onto a sub-surface it never cleared, and the present shows the colour, so the same frame came out
        // differently per driver and per allocation (random dark seams and flicker on NVIDIA only). A new image starts
        // as the cleared image Fast3D draws on: colour black, depth far.
        if (id != 0 && target && msaa <= 1 && Allocated(id, w, h)) {
            in.StartDrawToFramebuffer(id, 0.0f);
            in.ClearFramebuffer(true, depth);
            in.StartDrawToFramebuffer(bound_id, 0.0f);
            if (world_bound) world_pass->Bind();
        }
    }
    void StartDrawToFramebuffer(int id, float noise) override
    {
        // The target's name is not mixed in: the game draws into two colour images in turn, and a range that repeats
        // draws the same picture into either.
        MixPart(kPartNoise, noise);
        if (active_color != -1 && active_color != id) {
            if (active_dirty) {
                in.ResolveMSAAColorBuffer(active_color, active_draw);
                active_dirty = false;
            }
            active_color = -1;
        }
        auto entry = color_surfaces.find(id);
        if (entry == color_surfaces.end() || color_samples <= 1) {
            drawing_id = entry != color_surfaces.end() ? id : -1;
            drawing_fb = drawing_id;
            drawing_samples = entry != color_surfaces.end() ? 1u : 0u;
            if (entry != color_surfaces.end()) entry->second.samples = 0;
            BindInner(id, noise);
            if (in_world && id == world_id && entry != color_surfaces.end()) {
                if (!world_bound) {
                    native_width = entry->second.width;
                    native_height = entry->second.height;
                    uint32_t w, h;
                    n64c_world_scale_size(world_scale, native_width, native_height, &w, &h);
                    world_width = w;
                    world_height = h;
                    world_bound = world_pass->Begin(w, h, world_scale > 100);
                    if (world_bound) {
                        world_pass->Bind();
                        in.ClearFramebuffer(true, true);
                    }
                    world_clip = {};
                    world_drawn = false;
                    world_draw_serial = 0;
                    world_sealed_serial = UINT64_MAX;
                }
                if (world_bound) {
                    world_pass->Bind();
                    SetViewport(viewport.x, viewport.y, viewport.width, viewport.height);
                    SetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
                }
            }
            return;
        }
        auto& surface = entry->second;
        if (surface.draw == -1)
            surface.draw = create_color_target ? create_color_target() : in.CreateFramebuffer();
        const bool reallocate = surface.samples != color_samples || surface.draw_width != surface.width ||
                                surface.draw_height != surface.height;
        if (reallocate) {
            in.UpdateFramebufferParameters(surface.draw, surface.width, surface.height, color_samples, true, true, true, true);
            surface.samples = color_samples;
            surface.draw_width = surface.width;
            surface.draw_height = surface.height;
            surface.complete = !color_target_complete || color_target_complete();
        }
        if (!surface.complete) {
            active_color = -1;
            drawing_id = id;
            drawing_fb = id;
            drawing_samples = 1u;
            BindInner(id, noise);
            return;
        }
        active_color = id;
        active_draw = surface.draw;
        drawing_id = id;
        drawing_fb = active_draw;
        drawing_samples = surface.samples;
        BindInner(active_draw, noise);
        if (reallocate) {
            in.ClearFramebuffer(true, true);
            active_dirty = true;
        }
    }
    void CopyFramebuffer(int d, int s, int a, int b, int c, int e, int f, int g, int h, int i, bool filtered = false) override
    {
        ResolveActiveColor(s);
        ++counts.copies;
        in.CopyFramebuffer(d, s, a, b, c, e, f, g, h, i, filtered);
    }
    // The window (target 0) is no task's canvas: a task draws into its colour images, and every presentation paints
    // the window whole and never reads its depth. The interpreter still opens each run by binding the window and
    // clearing its colour and depth. That clear shows nowhere, and it costs a software rasteriser two window sized
    // fills a picture (66 MiB of writes at 3840x2160) and keeps the window's depth image in memory, so it stops here.
    void ClearFramebuffer(bool c, bool d) override
    {
        if (bound_id == 0) return;
        // A range drawn in place is sealed from its depth. The cartridge clears the depth of a full view before it draws the
        // weapon, so the world must be sealed before that clear takes its depth away (the gaps of the walls show red
        // under a red fog otherwise). What is drawn after the clear is a range of its own, sealed at the end of the world.
        if (d) SealBeforeDepthClear({0, 0, 1 << 30, 1 << 30});
        if (active_color != -1 && c) active_dirty = true;
        ++counts.clears;
        in.ClearFramebuffer(c, d);
    }
    // Seals the range drawn in place so far, before a clear takes its depth away, and starts the next range. A
    // split screen view and a weapon clear the depth of a region of the surface (ClearDepthRegion), not the whole
    // surface, and a region clear takes the depth of the world just as a whole clear does: without this the seal reads
    // a depth that holds the weapon alone and every gap of the walls stays fog red.
    // A view drawn in the world target (a render scale other than 100) holds its depth in that target, and End seals
    // it from what is left once the clear has run: the world target seals itself before the clear (SealBeforeClear)
    // and End then seals what is drawn after it.
    // cleared is the part of the surface the clear takes the depth of. A range whose pixels, with the reach of the seal
    // around them, lie wholly outside it keeps its depth through the clear and is sealed later, so it waits.
    static bool MeetsReach(F3dWorldRect range, F3dWorldRect cleared)
    {
        const F3dWorldRect grown{range.x - kMaxSealReach, range.y - kMaxSealReach, range.width + 2 * kMaxSealReach,
                                 range.height + 2 * kMaxSealReach};
        const F3dWorldRect both = IntersectRect(grown, cleared);
        return both.width > 0 && both.height > 0;
    }
    void SealBeforeDepthClear(F3dWorldRect cleared)
    {
        if (in_world && world_bound) {
            if (!world_drawn || world_clip.width <= 0 || world_clip.height <= 0) return;
            // Nothing drawn since the last seal before a clear, or nothing drawn where this one clears: the world
            // holds nothing this clear would take that is not sealed or sealed later.
            if (world_draw_serial == world_sealed_serial || !MeetsReach(world_clip, cleared)) return;
            world_sealed_serial = world_draw_serial;
            world_pass->SetSealReach(ReachOf(world_id, world_height));
            world_pass->SealBeforeClear(native_width, native_height, world_clip);
            world_pass->Bind();
            SetViewport(viewport.x, viewport.y, viewport.width, viewport.height);
            SetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
            return;
        }
        if (!in_world || world_bound || !seal_drawn) return;
        if (seal_has_clip && !MeetsReach(seal_clip, cleared)) return;
        SealInPlace();
        for (F3dRangeHash& part : state_parts) part.Reset();
        vertex_hash.Reset();
        light_hash.Reset();
        seal_id = -1;
        seal_fb = -1;
        seal_samples = 0;
        seal_clip = {};
        seal_drawn = seal_mixed = seal_has_clip = false;
    }
    void ClearDepthRegion(int x, int y, int w, int h) override
    {
        SealBeforeDepthClear({x, y, w, h});
        ++counts.depth_clears;
        const auto area = MapWorldRect({x, y, w, h});
        F3dPassScope timed(pass_timer, F3dPass::DepthClear);
        in.ClearDepthRegion(area.x, area.y, area.width, area.height);
    }
    void ReadFramebufferToCPU(int id, uint32_t w, uint32_t h, uint16_t* b) override
    {
        ResolveActiveColor(id);
        ++counts.readbacks;
        in.ReadFramebufferToCPU(id, w, h, b);
    }
    void ResolveMSAAColorBuffer(int t, int s) override
    {
        ++counts.resolves;
        in.ResolveMSAAColorBuffer(t, s);
    }
    std::unordered_map<std::pair<float, float>, uint16_t, Fast::hash_pair_ff>
    GetPixelDepth(int id, const std::set<std::pair<float, float>>& c) override { return in.GetPixelDepth(id, c); }
    void* GetFramebufferTextureId(int id) override
    {
        ResolveActiveColor(id);
        return in.GetFramebufferTextureId(id);
    }
    void* GetFramebufferDepthTextureId(int id) override { return in.GetFramebufferDepthTextureId(id); }
    void SelectTextureFb(int id) override
    {
        changed |= kTextureChange;
        ResolveActiveColor(id);
        in.SelectTextureFb(id);
    }
    void DeleteTexture(uint32_t id) override { in.DeleteTexture(id); }
    void SetTextureFilter(Fast::FilteringMode m) override
    {
        MixPart(kPartFilter, m);
        in.SetTextureFilter(m);
    }
    Fast::FilteringMode GetTextureFilter() override { return in.GetTextureFilter(); }
    void SetSrgbMode() override { in.SetSrgbMode(); }
    ImTextureID GetTextureById(int id) override { return in.GetTextureById(id); }
    void SetCurrentPrimDepth(float d) override
    {
        MixPart(kPartPrimDepth, d);
        in.SetCurrentPrimDepth(d);
    }

  private:
    F3dWorldRect MapWorldRect(F3dWorldRect r) const
    {
        if (!world_bound) return r;
        const auto scale = [](int edge, int from, int to) {
            const int64_t product = (int64_t)edge * to;
            return (int)((product + (product < 0 ? -from / 2 : from / 2)) / from);
        };
        const int x0 = scale(r.x, native_width, world_width), y0 = scale(r.y, native_height, world_height);
        const int x1 = scale(r.x + r.width, native_width, world_width);
        const int y1 = scale(r.y + r.height, native_height, world_height);
        return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
    }

    // The surface the range drew into is still bound: Fast3D switches targets only through StartDrawToFramebuffer. The
    // seal reads that surface's colour and depth textures in place (before MSAA resolve when multisampled).
    void SealInPlace()
    {
        if (!seal_drawn || !seal_has_clip || seal_mixed || bound_id != seal_fb || bound_id <= 0) return;
        const auto surface = color_surfaces.find(seal_id);
        if (surface == color_surfaces.end()) return;
        const bool msaa = seal_fb == surface->second.draw && seal_samples > 1;
        const int width = (int)(msaa ? surface->second.draw_width : surface->second.width);
        const int height = (int)(msaa ? surface->second.draw_height : surface->second.height);
        const F3dWorldSurface textures{(uint32_t)(uintptr_t)in.GetFramebufferTextureId(seal_fb),
                                       (uint32_t)(uintptr_t)in.GetFramebufferDepthTextureId(seal_fb),
                                       width, height, msaa ? (int)seal_samples : 1};
        const F3dWorldRect sealed = IntersectRect(seal_clip, {0, 0, width, height});
        // A range that draws exactly what it drew in the frame before, over the same pixels, seals to the same colour,
        // since the seal reads nothing but what the range drew. The colour kept from an earlier seal goes back in its
        // place. A range is kept once it has repeated kSealedRepeats tasks, so a picture that moves pays only for the hash.
        const bool cacheable = seal_cache_on && textures.samples == 1 && sealed.width > 0 && sealed.height > 0;
        SealedRange* kept = nullptr;
        uint64_t kept_key = 0;
        // Which part of a range changed from the task before, by its place in the task: the log names what keeps a
        // picture that should stand still from repeating.
        PartHashes parts{};
        for (unsigned i = 0; i < kStateParts; ++i) parts[i] = state_parts[i].Value();
        parts[kStateParts] = vertex_hash.Value();
        parts[kStateParts + 1] = light_hash.Value();
        {
            if (range_slot >= previous_parts.size()) previous_parts.resize(range_slot + 1, PartHashes{});
            const PartHashes& before = previous_parts[range_slot];
            ++counts.ranges_seen;
            for (unsigned i = 0; i < kStateParts + 2; ++i) counts.ranges_part_changed[i] += parts[i] != before[i];
            previous_parts[range_slot] = parts;
            ++range_slot;
        }
        if (cacheable) {
            F3dRangeHash key;
            key.Reset();
            for (const uint64_t part : parts) key.Mix(part);
            key.Mix(sealed);
            key.Mix(width);
            key.Mix(height);
            kept_key = key.Value();
            kept = &sealed_ranges[kept_key];
            Remember(kept_key, (uint64_t)width * (uint64_t)height);
            // A kept seal is released by EndTask once its range is overdue, so one still held is the colour this
            // range seals to.
            if (kept->saved) {
                F3dPassScope timed(pass_timer, F3dPass::Seal);
                world_pass->RestoreSealed(kept->saved, sealed);
                ++counts.seal_hits;
                if (kept->last_seen != task_serial) kept->span = std::max(kept->span, task_serial - kept->last_seen);
                kept->last_seen = task_serial;
                SetViewport(viewport.x, viewport.y, viewport.width, viewport.height);
                SetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
                return;
            }
        }
        world_pass->SetSealReach(ReachOf(seal_id, height));
        {
            F3dPassScope timed(pass_timer, F3dPass::Seal);
            world_pass->SealInPlace(textures, seal_clip);
        }
        ++counts.seals;
        counts.seal_pixels += (uint64_t)sealed.width * (uint64_t)sealed.height;
        if (kept) {
            // The tasks that drew this range, whatever the gaps between them: a range whose whole key comes back is a
            // picture that repeats, at a gap that may differ from one comeback to the next. A range drawn twice in one
            // task counts once.
            if (kept->last_seen == kNeverSeen) {
                kept->run = 1;
            } else if (kept->last_seen != task_serial) {
                ++kept->run;
                kept->span = std::max(kept->span, task_serial - kept->last_seen);
            }
            kept->last_seen = task_serial;
            if (kept->run >= kSealedRepeats) {
                kept->saved = world_pass->SaveSealed(textures, sealed);
                if (kept->saved) saved_keys.push_back(kept_key);
            }
        }
        SetViewport(viewport.x, viewport.y, viewport.width, viewport.height);
        SetScissor(scissor.x, scissor.y, scissor.width, scissor.height);
    }

    // What a world range has asked of the GL since BeginWorld, folded into state_parts: every state call a draw depends
    // on, by the kind of state it sets. The vertices and the light and 2D state of its draws have their own hashes.
    template <class T> void MixPart(unsigned part, const T& v)
    {
        if (in_world) state_parts[part].Mix(v);
    }
    void MixDraw(const float* b, size_t n, size_t t)
    {
        if (!in_world) return;
        vertex_hash.Mix(t);
        vertex_hash.MixBytes(b, n * sizeof(float));
        light_hash.Mix(g_menu_font);
        light_hash.Mix(g_weapon_pass);
        light_hash.Mix(g_dyn_light_count);
        light_hash.Mix(g_dyn_world_light_count);
        light_hash.Mix(g_dyn_caster_count);
        const size_t lights = (size_t)std::max(g_dyn_light_count, 0) * 4 * sizeof(float);
        light_hash.MixBytes(g_dyn_pos_rad, lights);
        light_hash.MixBytes(g_dyn_col_int, lights);
        light_hash.MixBytes(g_dyn_params, lights);
        light_hash.MixBytes(g_dyn_casters, (size_t)std::max(g_dyn_caster_count, 0) * 4 * sizeof(float));
        light_hash.MixBytes(g_active_lights.camera_pos, sizeof g_active_lights.camera_pos);
        light_hash.Mix(g_2d_state);
    }

    // Releases every kept seal: texture contents may have changed under the names a range used.
    void DropSealedRanges()
    {
        for (auto& entry : sealed_ranges)
            if (entry.second.saved && world_pass) world_pass->DropSealed(entry.second.saved);
        sealed_ranges.clear();
        saved_keys.clear();
        sightings.clear();
    }

    // Notes a sighting of a range key. A range that has not repeated yet is remembered by its key alone, so a picture
    // that comes back after several tasks is told from one that never does. The keys remembered weigh no more than one
    // colour image of the surface they were drawn on, so what is held scales with the screen and not with a count.
    // Past that the oldest sighting goes, and a key with no sighting left and no kept seal is forgotten.
    void Remember(uint64_t key, uint64_t surface_pixels)
    {
        constexpr uint64_t kImageBytesPerPixel = 4;
        constexpr uint64_t kBytesPerSighting = sizeof(SealedRange) + 3 * sizeof(uint64_t);
        remember_budget = std::max(remember_budget, surface_pixels * kImageBytesPerPixel / kBytesPerSighting);
        sealed_ranges[key].sightings++;
        sightings.push_back(key);
        while (sightings.size() > remember_budget) {
            const auto at = sealed_ranges.find(sightings.front());
            sightings.pop_front();
            if (at == sealed_ranges.end()) continue;
            if (at->second.sightings) --at->second.sightings;
            if (!at->second.sightings && !at->second.saved) sealed_ranges.erase(at);
        }
    }

    // Every target the inner backend draws to is bound here, so a clear of a new image can bind it back.
    void BindInner(int id, float noise)
    {
        if (id != bound_id) ++counts.binds;
        bound_id = id;
        in.StartDrawToFramebuffer(id, noise);
    }
    // Whether the inner backend gave id a new single sampled image of w x h just now: the first allocation, or a size
    // other than the one it held.
    bool Allocated(int id, uint32_t w, uint32_t h)
    {
        const auto [held, added] = allocations.try_emplace(id, std::pair<uint32_t, uint32_t>{w, h});
        if (added) return true;
        if (held->second == std::pair<uint32_t, uint32_t>{w, h}) return false;
        held->second = {w, h};
        return true;
    }

    // The seal reach for a picture height pixels tall of colour surface id.
    F3dSealReach ReachOf(int id, int height) const
    {
        const auto surface = color_surfaces.find(id);
        if (surface == color_surfaces.end()) return {};
        return F3dSealReachFor(height, (int)surface->second.n64_width, (int)surface->second.n64_height);
    }

    void ResolveActiveColor(int id)
    {
        if (active_color != -1 && id == active_color && active_dirty) {
            in.ResolveMSAAColorBuffer(active_color, active_draw);
            active_dirty = false;
        }
    }

    struct ColorSurface {
        uint32_t width, height;
        int draw = -1;
        uint32_t samples = 0, draw_width = 0, draw_height = 0;
        uint32_t n64_width = 0, n64_height = 0;
        bool complete = false;
    };
    std::map<int, ColorSurface> color_surfaces;
    uint32_t color_samples = 0;
    int active_color = -1, active_draw = -1;
    int bound_id = 0; // the target the inner backend draws to (BindInner)
    bool active_dirty = false;
    F3dDrawCounts counts;
    enum : unsigned {
        kTextureChange = 1, kShaderChange = 2, kScissorChange = 4, kViewportChange = 8, kStateChange = 16
    };
    F3dPassTimer* pass_timer = nullptr;
    std::set<uint32_t> selected; // the texture ids selected since the counts were taken
    unsigned changed = 0; // the kinds of change the interpreter made since the last draw
    F3dDrawCounts total;
    Fast::GfxRenderingAPI& in;
    std::function<int()> create_color_target;
    std::function<bool()> color_target_complete;
    F3dWorldPass* world_pass = nullptr;
    int world_id = -1, world_scale = 100;
    int native_width = 0, native_height = 0, world_width = 0, world_height = 0;
    bool in_world = false, world_bound = false, world_drawn = false;
    F3dWorldRect viewport{}, scissor{}, world_clip{};
    // The draws made into the world target since it was bound, and the count the last seal before a clear covered: a
    // clear with no draw since that seal has nothing new to seal.
    uint64_t world_draw_serial = 0, world_sealed_serial = UINT64_MAX;
    // What the draw log writes about a draw: the blend, depth state and shader in force, and each shader's two ids.
    bool log_alpha = false, log_depth_test = false, log_depth_mask = false;
    const Fast::ShaderProgram* log_shader = nullptr;
    std::unordered_map<const void*, std::array<uint64_t, 2>> log_shader_ids;
    int drawing_id = -1, drawing_fb = -1, seal_id = -1, seal_fb = -1;
    uint32_t drawing_samples = 0, seal_samples = 0;
    bool seal_drawn = false, seal_mixed = false, seal_has_clip = false;
    // A range's seal is kept after its whole key has been drawn this many times. The seal is the one thing the kept
    // colour replaces, and a range that settles needs a few frames to reach its steady colour.
    static constexpr unsigned kSealedRepeats = 3;
    static constexpr uint64_t kNeverSeen = ~0ull;
    struct SealedRange {
        uint32_t saved = 0;      // the world pass's handle for the kept colour, or zero
        uint64_t last_seen = kNeverSeen; // the task that last drew this range
        unsigned run = 0;        // the tasks that drew it
        uint64_t span = 0;       // the longest gap in tasks between two sightings of it
        uint64_t sightings = 0;  // its entries in the history of sightings
    };
    std::vector<uint64_t> saved_keys; // the keys that hold a kept seal
    std::deque<uint64_t> sightings;   // every key sighted, oldest first, while the budget holds them
    uint64_t remember_budget = 0;     // the sightings the history holds
    bool seal_cache_on = true;
    uint64_t task_serial = 0;
    // What a range asked of the GL in parts: the state calls by kind, the vertices of its draws, and the light and 2D
    // state they are drawn under. The key of a range joins them all.
    enum : unsigned {
        kPartShader = 0, kPartTexture, kPartSampler, kPartDepth, kPartViewport, kPartScissor, kPartAlpha, kPartFilter,
        kPartPrimDepth, kPartNoise, kStateParts
    };
    static_assert(kStateParts + 2 == sizeof F3dDrawCounts::ranges_part_changed / sizeof(uint32_t),
                  "a counter for each part of a range");
    using PartHashes = std::array<uint64_t, kStateParts + 2>;
    std::array<F3dRangeHash, kStateParts> state_parts;
    F3dRangeHash vertex_hash, light_hash;
    // The parts of each range of the task before, by the order the task drew them, so a range that does not repeat is
    // told by the part that changed.
    std::vector<PartHashes> previous_parts;
    size_t range_slot = 0;
    std::unordered_map<uint64_t, SealedRange> sealed_ranges;
    F3dWorldRect seal_clip{};
    std::map<int, std::array<uint32_t, 3>> parameter_shapes;  // the width, height and samples each image was last given
    std::map<int, std::pair<uint32_t, uint32_t>> allocations; //the single sampled size of each image cleared so far
};
} // namespace N64c
