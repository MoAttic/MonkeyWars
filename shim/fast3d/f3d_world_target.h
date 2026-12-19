// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_msaa_gl.h"
#include "f3d_pass_timer.h"
#include "f3d_present_policy.h"
#include "f3d_report_once.h"
#include "f3d_shader_gl.h"
#include "f3d_world_pass.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

namespace N64c {
// Temporary colour and depth attachments. Fast3D retains the original surface ID.
//
// The cartridge clears each view with a fill rectangle in its fog colour (Camera_SetupViewportAndFog), inside the world
// pass, and its level meshes meet at T junctions whose vertices sit a fraction of a pixel off the long edge. The RDP
// draws those meshes with coverage anti-aliasing: a pixel any triangle partly covers is written, so a gap narrower than
// a pixel never shows the fill. OpenGL writes a pixel only when its centre is inside a triangle, so each such gap leaves a
// row of single pixels in the fog colour (red under a red fog). Multisampling softens them, and it is off on software
// GL, which shows each one at full strength. The seal pass gives those pixels back the surface around them before the
// composite: a pixel whose depth lies behind the surfaces on both sides of it along an axis is a gap seen through, and it
// takes the mean of those two neighbours. Every other pixel is copied unchanged.
//
// A view at another render scale is drawn here and sealed in End. A view at the native scale, or one the world target
// cannot draw, is drawn straight into the game's surface and sealed there (SealInPlace). The in place seal reads the
// surface's own colour and depth textures, shades only the clip into a sealed image the size of the clip and copies
// that image back: no pixel of the surface is copied out first, and a split screen view costs its own area, not the
// whole surface. The sealed image starts each seal cleared, so a tile based GPU never loads it from memory, and the
// views of a split screen together cost one surface however many there are.
struct F3dWorldGlState {
    GLuint draw_fbo = 0;
    GLuint program = 0;
    GLuint vao = 0;
    GLuint tex0 = 0;
    GLuint tex1 = 0;
    GLenum active_unit = GL_TEXTURE0;
    GLint viewport[4] = {0, 0, 0, 0};
    GLint scissor[4] = {0, 0, 0, 0};
    bool blend = false;
    bool depth = false;
    bool cull = false;
    bool scissor_enabled = false;
};

#ifndef GL_COMPUTE_SHADER
#define GL_COMPUTE_SHADER 0x91B9
#endif
#ifndef GL_WRITE_ONLY
#define GL_WRITE_ONLY 0x88B9
#endif
#ifndef GL_SHADER_IMAGE_ACCESS_BARRIER_BIT
#define GL_SHADER_IMAGE_ACCESS_BARRIER_BIT 0x00000020
#endif
#ifndef GL_TEXTURE_FETCH_BARRIER_BIT
#define GL_TEXTURE_FETCH_BARRIER_BIT 0x00000008
#endif
#ifndef GL_FRAMEBUFFER_BARRIER_BIT
#define GL_FRAMEBUFFER_BARRIER_BIT 0x00000400
#endif
#ifndef GL_TEXTURE_UPDATE_BARRIER_BIT
#define GL_TEXTURE_UPDATE_BARRIER_BIT 0x00000100
#endif

class F3dWorldTarget final : public F3dWorldPass {
  public:
    using GlStateReader = bool (*)(void*, F3dWorldGlState*);
    using ColorSwapper = bool (*)(void*, GLuint fbo, GLuint old_tex, GLuint new_tex, int samples);
    using InvalidateFramebufferFn = void(N64C_MSAA_GL_CALL*)(GLenum, GLsizei, const GLenum*);
    bool Warmup()
    {
        const bool ok = PrepareSealProgram() && PrepareAreaProgram();
        PrepareAreaCleanProgram(); // the clean tile paths fall back to the plain ones without them
        PrepareCopyCleanProgram();
        if (!ok || !msaa_gl.Init()) return ok;
        if (msaa_gl.SampleShadingSupported() && PrepareMsaaSamplePrograms()) return true;
        return PrepareMsaaPrograms();
    }
    bool Begin(uint32_t width, uint32_t height, bool area) override;
    void Bind() const override { glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer); }
    void End(int target_width, int target_height, F3dWorldRect clip, bool area) override;
    void SealInPlace(const F3dWorldSurface& surface, F3dWorldRect clip) override;
    void SealBeforeClear(int native_width, int native_height, F3dWorldRect clip) override;
    uint32_t SaveSealed(const F3dWorldSurface& surface, F3dWorldRect region) override;
    void RestoreSealed(uint32_t handle, F3dWorldRect region) override;
    void DropSealed(uint32_t handle) override;
    void SetSmooth(bool enabled) { smooth = enabled; }
    void SetPassTimer(F3dPassTimer* timer) override { pass_timer = timer; }
    // The seal skips a pixel whose neighbourhood cannot change it, by the depth range of each 16 x 16 tile of the depth
    // (SealTileFlags). The result of every pixel is the same with it off; the switch is for the test and the A/B run.
    void SetSealTileSkip(bool enabled) { tile_skip_enabled = enabled; }
    // Whether the seal of the dirty tiles runs as a compute shader that loads each tile's depth once into shared memory
    // (OpenGL 4.3 and later). The result of every pixel is the same either way. It is off unless asked for: a native 8K
    // run on an AMD Radeon measured the seal at 4.5 times the time of the fragment tile grid with it on (demo 15.8 ms to
    // 67.3 ms, one player 16.2 ms to 76.7 ms), and the first A/B showed no gain elsewhere.
    void SetSealCompute(bool enabled) { compute_enabled = enabled; }
    bool SealComputeEnabled() const { return compute_enabled.load(std::memory_order_relaxed); }
    // Whether a seal over three quarters of the surface or more swaps the sealed image for the surface's colour (the
    // seal then writes every pixel) in place of the dirty tile seal with its copy back. The result of every pixel is
    // the same either way; the switch is for the A/B run that picks the cheaper on a GPU.
    void SetSealSwap(bool enabled) { swap_enabled = enabled; }
    bool SealSwapEnabled() const { return swap_enabled.load(std::memory_order_relaxed); }
    void ForceMsaaUnsupported() { msaa_gl.ForceUnsupported(); }
    void ForceMsaaSampleShadingUnsupported() { msaa_gl.ForceSampleShadingUnsupported(); }
    void ForceInvalidateUnsupported()
    {
        invalidate_probed = true;
        invalidate_fb = nullptr;
    }
    bool UsesInvalidateFramebuffer()
    {
        if (!invalidate_probed) {
            invalidate_probed = true;
            const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
            if (F3dInvalidateVersionSupported(version)) {
                invalidate_fb =
                    reinterpret_cast<InvalidateFramebufferFn>(SDL_GL_GetProcAddress("glInvalidateFramebuffer"));
            }
        }
        return invalidate_fb != nullptr;
    }
    void ResetMsaaCaps()
    {
        msaa_gl.Reset();
        samples_cache = {};
        invalidate_probed = false;
        invalidate_fb = nullptr;
    }
    void SetGlStateReader(GlStateReader reader, void* user)
    {
        gl_state_reader = reader;
        gl_state_user = user;
    }
    void SetColorSwapper(ColorSwapper swapper, void* user)
    {
        color_swapper = swapper;
        color_swap_user = user;
    }
    void Destroy();

  private:
    // Fast3D caches the program, textures and samplers it bound, so everything the seal and the composite touch goes
    // back as it was, with target bound for drawing and reading.
    class KeepState {
      public:
        explicit KeepState(GLuint target, const F3dWorldGlState* tracked = nullptr);
        ~KeepState();

      private:
        GLuint target;
        GLint scissor_box[4], viewport[4], program, vao, unit, texture[2], sampler[2];
        bool scissor, blend, depth_test, cull, from_tracked;
    };
    // One colour (RGBA8) or depth (DEPTH24_STENCIL8) image of width x height, the size the caller keeps for it.
    struct Image {
        GLuint framebuffer = 0, texture = 0;
        int width = 0, height = 0;
        bool complete = false;
    };
    struct MsaaImage {
        GLuint framebuffer = 0, texture = 0;
        int width = 0, height = 0, samples = 0;
        bool complete = false;
    };
    struct MsaaSamplesCache {
        GLuint fbo = 0, color = 0;
        int width = 0, height = 0, requested = 0, actual = 0;
    };
    bool PrepareTarget(int width, int height);
    Image* PrepareSealed(int width, int height, bool reuse_larger = false);
    MsaaImage* PrepareSealedMsaa(int width, int height, int samples);
    void DiscardColorTarget(bool leaves_pixels_unwritten = false);
    bool PrepareAreaProgram();
    bool PrepareAreaCleanProgram();
    bool PrepareCopyCleanProgram();
    bool PrepareSealProgram();
    struct TileImage;
    bool PrepareTileProgram();
    bool PrepareTileImage(TileImage& image, int w, int h);
    void TileOrPass(const TileImage& source, const TileImage& target, int span, int stride, int base, int first_x,
                    int first_y, int last_x, int last_y);
    // Draws one flag per 16 x 16 tile of depth_texture that holds a pixel nearer than the clear, for the tiles the
    // seal of bounds reads (those it covers and one tile around), into tile_texture. False when it cannot.
    bool SealTileFlags(GLuint depth_texture, int width, int height, int x0, int y0, int x1, int y1);
    bool PrepareMsaaPrograms();
    bool PrepareMsaaSamplePrograms();
    bool PrepareCopyProgram();
    bool PrepareResolved(int width, int height, GLint format);
    // Seals color and depth (images of width x height) inside bounds into a sealed image the size of shade, which
    // takes the pixels of shade. Answers that image, or null when no image of that size can be had.
    // With discard_clean, a seal that takes the tile ranges leaves the pixels the ranges call clean (WorldTileClean)
    // unwritten and sets *tiled: the caller reads those from the unsealed colour instead.
    Image* Seal(GLuint color_texture, GLuint depth_texture, int width, int height, F3dWorldRect bounds,
                F3dWorldRect shade, bool discard_clean = false, bool* tiled = nullptr, bool reuse_larger = false);
    void SealInPlaceMsaa(const F3dWorldSurface& surface, F3dWorldRect clip, F3dWorldRect region);
    void SealResolvedMsaa(const F3dWorldSurface& surface, F3dWorldRect clip, F3dWorldRect region, GLuint native,
                          const F3dWorldGlState* tracked);
    // The sealed colour kept for a range that repeats from one frame to the next, by handle: an RGBA8 image the size
    // of the range's region, copied from and back to the surface by blit.
    std::unordered_map<uint32_t, Image> saved_sealed;
    uint32_t next_saved_sealed = 1;
    GLint native_framebuffer = 0;
    bool smooth = false;
    // The world target at the render scale: its framebuffer, colour and depth. The in place seal never allocates it.
    Image target;
    GLuint depth = 0;
    // The sealed colour: the seal writes it, and the composite or the copy back reads it. One image for each size a
    // seal asked for lately: the views of a split screen share one, and a layout with views of two sizes keeps both.
    static constexpr int kSealedImages = 4;
    // The smallest seal (in pixels) that takes the tile flags: below it the extra pass costs more than it saves.
    static constexpr int kTileSkipMinPixels = 400000;
    Image sealed[kSealedImages];
    unsigned sealed_used[kSealedImages] = {};
    unsigned sealed_clock = 0;
    // View-sized multisampled seal targets: split-screen views share one per distinct view size instead of
    // allocating a full-surface MSAA buffer.
    static constexpr int kSealedMsaaImages = 2;
    MsaaImage sealed_ms[kSealedMsaaImages];
    unsigned sealed_ms_used[kSealedMsaaImages] = {};
    unsigned sealed_ms_clock = 0;
    MsaaSamplesCache samples_cache;
    F3dMsaaGl msaa_gl;
    GLuint program = 0, vao = 0, seal_program = 0, seal_ms_program = 0, copy_ms_program = 0, copy_program = 0;
    GLuint seal_ms_sample_program = 0, copy_ms_sample_program = 0;
    GLint destination_size = -1, seal_color = -1, seal_depth = -1, seal_bounds = -1, seal_runs = -1, seal_origin = -1;
    GLint seal_tile_flags = -1, seal_tile_skip = -1, seal_clean_discard = -1;
    // The same seal drawn as a grid of 16 x 16 pixel tiles that a vertex shader drops where the tile ranges call the whole
    // tile clean (WorldSealGridVertex), for a seal that leaves its clean pixels unwritten. Zero when it did not build.
    // The compute seal: its program, entry points (loaded once) and uniforms. Zero when this GL cannot run it, and the
    // seal then draws the tile grid.
    using DispatchComputeFn = void(N64C_MSAA_GL_CALL*)(GLuint, GLuint, GLuint);
    using BindImageTextureFn = void(N64C_MSAA_GL_CALL*)(GLuint, GLuint, GLint, GLboolean, GLint, GLenum, GLenum);
    using MemoryBarrierFn = void(N64C_MSAA_GL_CALL*)(GLbitfield);
    bool UseSealCompute();
    std::atomic<bool> compute_enabled{false};
    std::atomic<bool> swap_enabled{true};
    bool compute_probed = false;
    GLuint seal_compute_program = 0;
    DispatchComputeFn dispatch_compute = nullptr;
    BindImageTextureFn bind_image_texture = nullptr;
    MemoryBarrierFn memory_barrier = nullptr;
    GLint cs_color = -1, cs_depth = -1, cs_tile_flags = -1, cs_tile_skip = -1, cs_bounds = -1, cs_runs = -1,
          cs_origin = -1, cs_tiles = -1;
    // The composite of one view of a split screen back over its own clip (CompositeClip): it filters inside the view's
    // pixels of the world target alone, since beside them the target holds the clear or another view.
    bool PrepareClipCompositeProgram();
    GLuint clip_program = 0;
    GLint clip_source = -1, clip_src_rect = -1, clip_dst_rect = -1, clip_smooth = -1;
    GLuint seal_grid_program = 0;
    GLint grid_color = -1, grid_depth = -1, grid_bounds = -1, grid_runs = -1, grid_origin = -1, grid_tile_flags = -1,
          grid_tile_skip = -1, grid_clean_discard = -1, grid_tiles = -1, grid_view = -1;
    // The area composite and the copy back that read a clean pixel from the unsealed colour (see Seal), and the bounds
    // of the last seal, which they test the tile ranges with.
    GLuint area_clean_program = 0, copy_clean_program = 0;
    GLint area_clean_sealed = -1, area_clean_raw = -1, area_clean_range = -1, area_clean_size = -1,
          area_clean_bounds = -1, area_clean_skip = -1;
    GLint copy_clean_color = -1, copy_clean_origin = -1, copy_clean_range = -1, copy_clean_bounds = -1,
          copy_clean_skip = -1;
    int last_seal_bounds[4] = {0, 0, -1, -1};
    bool tile_float_unsupported = false;
    F3dPassTimer* pass_timer = nullptr;
    std::atomic<bool> tile_skip_enabled{true}; // set from the harness thread, read where the seal is drawn
    struct TileImage {
        GLuint texture = 0, framebuffer = 0;
        int width = 0, height = 0;
    };
    GLuint tile_program = 0, tile_or_program = 0, tile_texture = 0; // tile_texture: the dilated flags the seal reads
    TileImage tile_blocks, tile_raw, tile_dilated;
    GLint tile_depth = -1, tile_surface = -1;
    GLint tile_or_flags = -1, tile_or_size = -1, tile_or_span = -1, tile_or_stride = -1, tile_or_base = -1;
    GLint seal_ms_color = -1, seal_ms_depth = -1, seal_ms_bounds = -1, seal_ms_runs = -1, seal_ms_sample = -1,
          seal_ms_origin = -1;
    GLint seal_ms_sample_color = -1, seal_ms_sample_depth = -1, seal_ms_sample_bounds = -1, seal_ms_sample_runs = -1,
          seal_ms_sample_origin = -1;
    GLint copy_ms_color = -1, copy_ms_sample = -1, copy_ms_origin = -1, copy_ms_sample_color = -1,
          copy_ms_sample_origin = -1, copy_color = -1, copy_origin = -1;
    // A multisampled surface the seal cannot read per sample, resolved inside the region (SealResolvedMsaa): its
    // colour in the surface's own format, which a resolving blit needs, and its depth.
    Image resolved;
    GLuint resolved_depth = 0;
    GLint resolved_format = 0;
    int reported_native_width = 0, reported_native_height = 0;
    int reported_width = 0, reported_height = 0;
    bool reported_smooth = false;
    GlStateReader gl_state_reader = nullptr;
    void* gl_state_user = nullptr;
    ColorSwapper color_swapper = nullptr;
    void* color_swap_user = nullptr;
    bool invalidate_probed = false;
    InvalidateFramebufferFn invalidate_fb = nullptr;
};

inline const char* WorldShaderVersion()
{
#ifdef USE_OPENGLES
    return "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    return "#version 330 core\n";
#endif
}

inline const char* WorldMsaaShaderVersion()
{
#ifdef USE_OPENGLES
    return "#version 310 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2DMS;\n";
#else
    return "#version 150 core\n";
#endif
}

inline const char* WorldMsaaSampleShaderVersion()
{
#ifdef USE_OPENGLES
    return "#version 320 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2DMS;\n";
#else
    return "#version 400 core\n";
#endif
}

// One triangle that covers the viewport.
inline const char* WorldCoverVertex()
{
    return R"(
        void main() {
            gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0,
                               gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
        }
    )";
}

// The seal's tiles of 16 x 16 pixels as two triangles each, six vertices a tile in row order over the grid tiles
// (first tile x and y, columns, rows). A tile whose every pixel the seal would leave unwritten (WorldTileClean's test
// made for the whole tile, and the tile wholly inside bounds) collapses to a point, so the rasterizer draws no pixel
// of it. The other tiles run the seal's fragment shader, which makes the exact per pixel test. The shared uniforms
// (tile_range, bounds, origin) are the seal fragment shader's own, declared with the same type and precision. The
// tiles are the dilated flag texture's, which SealTileFlags fills for exactly the tiles of the seal's bounds.
inline const char* WorldSealGridVertex()
{
    return R"(
        uniform highp sampler2D tile_range;
        uniform ivec4 bounds;
        uniform ivec2 origin;
        uniform ivec4 tiles;
        uniform ivec2 view;
        const float kGap = 1.0 / 65536.0;
        void main() {
            int tile = gl_VertexID / 6;
            int corner = gl_VertexID - tile * 6;
            ivec2 t = ivec2(tiles.x + tile % tiles.z, tiles.y + tile / tiles.z);
            vec2 range = texelFetch(tile_range, t, 0).rg;
            ivec2 low = t * 16;
            ivec2 high = low + 15;
            bool inside_bounds = all(greaterThanEqual(low, bounds.xy)) && all(lessThanEqual(high, bounds.zw));
            bool clean;
            if (range.y < 1.0) clean = range.y - range.x < kGap && inside_bounds;
            else if (range.x < 1.0) clean = false;
            else clean = low.x - bounds.x >= 17 && bounds.z - high.x >= 17 && low.y - bounds.y >= 17 &&
                         bounds.w - high.y >= 17;
            if (clean) {
                gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
                return;
            }
            int cx = (corner == 1 || corner == 3 || corner == 4) ? 1 : 0;
            int cy = (corner == 2 || corner == 4 || corner == 5) ? 1 : 0;
            ivec2 pixel = low + ivec2(cx, cy) * 16 - origin;
            gl_Position = vec4(vec2(pixel) * 2.0 / vec2(view) - 1.0, 0.0, 1.0);
        }
    )";
}

// r on a surface of from_width x from_height mapped to one of to_width x to_height, each edge rounded to the nearest
// pixel as F3dTargetSync maps the world pass's viewports and scissors.
inline F3dWorldRect ScaleWorldRect(F3dWorldRect r, int from_width, int from_height, int to_width, int to_height)
{
    const auto scale = [](int edge, int from, int to) {
        const int64_t product = (int64_t)edge * to;
        return (int)((product + (product < 0 ? -from / 2 : from / 2)) / from);
    };
    const int x0 = scale(r.x, from_width, to_width), y0 = scale(r.y, from_height, to_height);
    const int x1 = scale(r.x + r.width, from_width, to_width);
    const int y1 = scale(r.y + r.height, from_height, to_height);
    return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

inline F3dWorldTarget::KeepState::KeepState(GLuint target, const F3dWorldGlState* tracked)
    : target(target), from_tracked(tracked != nullptr)
{
    if (tracked) {
        for (int i = 0; i < 4; ++i) {
            scissor_box[i] = tracked->scissor[i];
            viewport[i] = tracked->viewport[i];
        }
        scissor = tracked->scissor_enabled;
        blend = tracked->blend;
        depth_test = tracked->depth;
        cull = tracked->cull;
        program = (GLint)tracked->program;
        vao = (GLint)tracked->vao;
        unit = (GLint)tracked->active_unit;
        texture[0] = (GLint)tracked->tex0;
        texture[1] = (GLint)tracked->tex1;
        sampler[0] = sampler[1] = 0;
        if (scissor) glDisable(GL_SCISSOR_TEST);
        if (blend) glDisable(GL_BLEND);
        if (depth_test) glDisable(GL_DEPTH_TEST);
        if (cull) glDisable(GL_CULL_FACE);
        return;
    }
    glGetIntegerv(GL_SCISSOR_BOX, scissor_box);
    scissor = glIsEnabled(GL_SCISSOR_TEST);
    blend = glIsEnabled(GL_BLEND);
    depth_test = glIsEnabled(GL_DEPTH_TEST);
    cull = glIsEnabled(GL_CULL_FACE);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glGetIntegerv(GL_VIEWPORT, viewport);
    for (GLuint i = 0; i < 2; ++i) {
        glActiveTexture(GL_TEXTURE0 + i);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture[i]);
        glGetIntegerv(GL_SAMPLER_BINDING, &sampler[i]);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
}

inline F3dWorldTarget::KeepState::~KeepState()
{
    glUseProgram(program);
    glBindVertexArray(vao);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    if (blend) glEnable(GL_BLEND);
    if (depth_test) glEnable(GL_DEPTH_TEST);
    if (cull) glEnable(GL_CULL_FACE);
    for (GLuint i = 0; i < 2; ++i) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, texture[i]);
        if (!from_tracked || sampler[i] != 0)
            glBindSampler(i, sampler[i]);
    }
    glActiveTexture(unit);
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glScissor(scissor_box[0], scissor_box[1], scissor_box[2], scissor_box[3]);
    if (scissor) glEnable(GL_SCISSOR_TEST);
    else glDisable(GL_SCISSOR_TEST);
}

// Whether an image of w x h fits the GL's texture and viewport limits.
inline bool WorldImageFits(int w, int h)
{
    GLint max_texture, max_viewport[2];
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture);
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, max_viewport);
    return w > 0 && h > 0 && w <= max_texture && h <= max_texture && w <= max_viewport[0] && h <= max_viewport[1];
}

// Allocates the 2D texture image of w x h (nearest filtering, no depth compare) and attaches it to framebuffer at
// attachment. Leaves framebuffer bound and texture bound to the active unit.
inline void WorldImageAttach(GLuint framebuffer, GLenum attachment, GLuint texture, GLint format, GLenum layout,
                             GLenum type, int w, int h)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    if (attachment == GL_DEPTH_STENCIL_ATTACHMENT) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, layout, type, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, texture, 0);
}

// An image that cannot be allocated is reported once per size and cause: the view it was for is drawn unsealed.
inline void ReportWorldImage(const char* image, int w, int h, const char* cause)
{
    static ReportOnce reported;
    char line[160];
    std::snprintf(line, sizeof line, "world %s image %dx%d %s", image, w, h, cause);
    if (reported.First(line)) std::fprintf(stderr, "boot-gl: %s\n", line);
}

// The world target's colour and depth at w x h. A depth texture, not a renderbuffer: the seal pass reads it. Its format
// is the one Fast3D gives each colour image's depth, so depth blits either way between them.
inline bool F3dWorldTarget::PrepareTarget(int w, int h)
{
    if (target.width == w && target.height == h) return target.complete;
    if (!WorldImageFits(w, h)) {
        ReportWorldImage("target", w, h, "exceeds the GL limits");
        return false;
    }
    GLint draw, read, texture;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    if (!target.framebuffer) {
        glGenFramebuffers(1, &target.framebuffer);
        glGenTextures(1, &target.texture);
        glGenTextures(1, &depth);
    }
    WorldImageAttach(target.framebuffer, GL_COLOR_ATTACHMENT0, target.texture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h);
    WorldImageAttach(target.framebuffer, GL_DEPTH_STENCIL_ATTACHMENT, depth, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL,
                     GL_UNSIGNED_INT_24_8, w, h);
    target.complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    target.width = w;
    target.height = h;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, read);
    glBindTexture(GL_TEXTURE_2D, texture);
    if (!target.complete) ReportWorldImage("target", w, h, "is an incomplete framebuffer");
    return target.complete;
}

// The sealed colour at w x h: the world target's size for the composite, the clip's for the in place seal. The image of
// that size when there is one, else the image used least lately takes that size.
// The seal of a clip draws and reads only the first w x h pixels of its image, so with reuse_larger an image already
// allocated at least that big and at most four times as large in pixels stands in for one of the exact size: the
// views, weapon boxes and ranges of a split screen ask for many sizes, and an exact size each evicted and reallocated a
// surface sized texture every task. An exact size is kept for what reads the whole image (the composite).
inline F3dWorldTarget::Image* F3dWorldTarget::PrepareSealed(int w, int h, bool reuse_larger)
{
    int pick = -1;
    for (int i = 0; i < kSealedImages && pick < 0; ++i)
        if (sealed[i].width == w && sealed[i].height == h) pick = i;
    if (pick < 0 && reuse_larger) {
        int64_t best = INT64_MAX;
        for (int i = 0; i < kSealedImages; ++i) {
            const int64_t area = (int64_t)sealed[i].width * sealed[i].height;
            if (sealed[i].complete && sealed[i].width >= w && sealed[i].height >= h && area <= 4 * (int64_t)w * h &&
                area < best) {
                best = area;
                pick = i;
            }
        }
    }
    if (pick < 0) {
        if (!WorldImageFits(w, h)) {
            ReportWorldImage("sealed", w, h, "exceeds the GL limits");
            return nullptr;
        }
        pick = 0;
        for (int i = 1; i < kSealedImages; ++i)
            if (sealed_used[i] < sealed_used[pick]) pick = i;
        Image& image = sealed[pick];
        GLint draw, read, texture;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        if (!image.framebuffer) {
            glGenFramebuffers(1, &image.framebuffer);
            glGenTextures(1, &image.texture);
        }
        WorldImageAttach(image.framebuffer, GL_COLOR_ATTACHMENT0, image.texture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w,
                         h);
        image.complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        image.width = w;
        image.height = h;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, read);
        glBindTexture(GL_TEXTURE_2D, texture);
        if (!image.complete) ReportWorldImage("sealed", w, h, "is an incomplete framebuffer");
    }
    sealed_used[pick] = ++sealed_clock;
    return sealed[pick].complete ? &sealed[pick] : nullptr;
}

// The sealed multisampled colour at w x h and samples: view-sized and allocated lazily when sealing a multisampled
// surface. Changing sample count releases stale slots from the prior sample count.
inline F3dWorldTarget::MsaaImage* F3dWorldTarget::PrepareSealedMsaa(int w, int h, int samples)
{
    if (!msaa_gl.Supported(samples)) return nullptr;
    int pick = -1;
    for (int i = 0; i < kSealedMsaaImages; ++i) {
        if (sealed_ms[i].samples != 0 && sealed_ms[i].samples != samples) {
            if (sealed_ms[i].texture) glDeleteTextures(1, &sealed_ms[i].texture);
            if (sealed_ms[i].framebuffer) glDeleteFramebuffers(1, &sealed_ms[i].framebuffer);
            sealed_ms[i] = {};
            sealed_ms_used[i] = 0;
        } else if (pick < 0 && sealed_ms[i].width == w && sealed_ms[i].height == h &&
                   sealed_ms[i].samples == samples) {
            pick = i;
        }
    }
    if (pick < 0) {
        if (!WorldImageFits(w, h)) {
            ReportWorldImage("sealed msaa", w, h, "exceeds the GL limits");
            return nullptr;
        }
        pick = 0;
        for (int i = 1; i < kSealedMsaaImages; ++i)
            if (sealed_ms_used[i] < sealed_ms_used[pick]) pick = i;
        MsaaImage& image = sealed_ms[pick];
        GLint draw = 0, read = 0, texture = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
        glGetIntegerv(GL_TEXTURE_BINDING_2D_MULTISAMPLE, &texture);
        if (!image.framebuffer) glGenFramebuffers(1, &image.framebuffer);
        if (image.texture) glDeleteTextures(1, &image.texture);
        glGenTextures(1, &image.texture);
        msaa_gl.AllocateTexture(image.texture, samples, GL_RGBA8, w, h);
        glBindFramebuffer(GL_FRAMEBUFFER, image.framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, image.texture, 0);
        image.complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        image.width = w;
        image.height = h;
        image.samples = samples;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, read);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, texture);
        if (!image.complete) ReportWorldImage("sealed msaa", w, h, "is an incomplete framebuffer");
    }
    sealed_ms_used[pick] = ++sealed_ms_clock;
    return sealed_ms[pick].complete ? &sealed_ms[pick] : nullptr;
}

// The area composite's body over source_at(ivec2) and source_pixels, shared by the plain program and the one that reads
// a clean pixel from the unsealed colour.
inline const char* WorldAreaBody()
{
    // Per-axis destination footprints and overlapping source texel areas,
    // expressed in integer units of one destination pixel width.
    return R"(
        uniform ivec2 destination_size;
        out vec4 color_out;
        void main() {
            ivec2 source_size = textureSize(source_pixels, 0);
            if (source_size == destination_size * 2) {
                // An exact 2x reduction: the 2 x 2 source texels under the destination pixel, each of weight
                // destination x * destination y. The same products added in the same order and divided by the same
                // area as the general loop below, without its integer divisions, bounds and loop control.
                ivec2 corner = ivec2(gl_FragCoord.xy) * 2;
                float weight = float(destination_size.x) * float(destination_size.y);
                vec4 total = vec4(0.0);
                total += source_at(corner) * weight;
                total += source_at(corner + ivec2(1, 0)) * weight;
                total += source_at(corner + ivec2(0, 1)) * weight;
                total += source_at(corner + ivec2(1, 1)) * weight;
                color_out = total / (float(source_size.x) * float(source_size.y));
                return;
            }
            ivec2 begin = ivec2(gl_FragCoord.xy) * source_size;
            ivec2 end = begin + source_size;
            ivec2 first = begin / destination_size;
            ivec2 last = (end - 1) / destination_size;
            vec4 sum = vec4(0.0);
            for (int y = first.y; y <= last.y; ++y) {
                int wy = min((y + 1) * destination_size.y, end.y) -
                         max(y * destination_size.y, begin.y);
                for (int x = first.x; x <= last.x; ++x) {
                    int wx = min((x + 1) * destination_size.x, end.x) -
                             max(x * destination_size.x, begin.x);
                    sum += source_at(ivec2(x, y)) * (float(wx) * float(wy));
                }
            }
            color_out = sum / (float(source_size.x) * float(source_size.y));
        }
    )";
}

inline bool F3dWorldTarget::PrepareAreaProgram()
{
    if (program) return true;
    // Per-axis destination footprints and overlapping source texel areas,
    // expressed in integer units of one destination pixel width.
    const std::string fragment = std::string(R"(
        uniform sampler2D source_pixels;
        vec4 source_at(ivec2 p) { return texelFetch(source_pixels, p, 0); }
    )") + WorldAreaBody();
    program = BuildGlProgram("world composite", WorldShaderVersion(), WorldCoverVertex(), fragment.c_str());
    if (!program) return false;
    destination_size = glGetUniformLocation(program, "destination_size");
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// The tile test of a pixel that the seal leaves as drawn, shared by the seal and by what reads its image (shaders that
// declare bounds and kGap first). The depth range of the 3 x 3 tiles of 16 x 16 around a pixel (tile_range: the
// smallest depth in red, the largest in green) proves it with no depth read of the pixel:
//  - Nothing drawn in them (the smallest is the clear) and the pixel 17 inside the seal's bounds: a cleared pixel with
//    nothing drawn within the 16 pixels the seal reads from it, which finds no run and keeps the colour.
//  - Everything drawn and the range under kGap: every branch the seal takes for a drawn pixel needs a neighbour at
//    distance 1 nearer than the pixel by more than kGap (across_drawn, and ends_drawn which edge_drawn needs), and no
//    neighbour is, so the pixel keeps its colour.
inline const char* WorldTileClean()
{
    return R"(
        uniform highp sampler2D tile_range;
        uniform int tile_skip;
        bool clean_in_range(ivec2 p, vec2 range) {
            if (range.y < 1.0) return range.y - range.x < kGap;
            if (range.x < 1.0) return false;
            return !(p.x - bounds.x < 17 || bounds.z - p.x < 17 || p.y - bounds.y < 17 || bounds.w - p.y < 17);
        }
        bool clean_tile(ivec2 p) {
            if (tile_skip == 0) return false;
            return clean_in_range(p, texelFetch(tile_range, p >> 4, 0).rg);
        }
    )";
}

inline const char* WorldCleanPreamble()
{
    return R"(
        uniform ivec4 bounds;
        const float kGap = 1.0 / 65536.0;
    )";
}

// The area composite of a seal that left its clean pixels unwritten: each source pixel is read from the sealed image
// or, where the tile ranges call it clean, from the unsealed colour, which holds the colour the seal would have kept.
inline bool F3dWorldTarget::PrepareAreaCleanProgram()
{
    if (area_clean_program) return true;
    const std::string fragment = std::string(R"(
        uniform sampler2D source_pixels;
        uniform sampler2D raw_pixels;
    )") + WorldCleanPreamble() + WorldTileClean() + R"(
        // The composite of a destination pixel reads a block of source pixels, the 2 x 2 of an exact 2x reduction in the
        // common case, and the block lies in one 16 x 16 tile (an even corner, an even tile). The tile's range is
        // fetched once for the invocation and kept while the next pixel is in the same tile, in place of a fetch for
        // each of the four. The test of each pixel is the one clean_tile makes.
        ivec2 area_tile = ivec2(-1, -1);
        vec2 area_range = vec2(0.0);
        bool area_clean(ivec2 p) {
            if (tile_skip == 0) return false;
            ivec2 tile = p >> 4;
            if (tile != area_tile) {
                area_tile = tile;
                area_range = texelFetch(tile_range, tile, 0).rg;
            }
            return clean_in_range(p, area_range);
        }
        vec4 source_at(ivec2 p) { return area_clean(p) ? texelFetch(raw_pixels, p, 0) : texelFetch(source_pixels, p, 0); }
    )" + WorldAreaBody();
    area_clean_program =
        BuildGlProgram("world composite clean", WorldShaderVersion(), WorldCoverVertex(), fragment.c_str());
    if (!area_clean_program) return false;
    area_clean_sealed = glGetUniformLocation(area_clean_program, "source_pixels");
    area_clean_raw = glGetUniformLocation(area_clean_program, "raw_pixels");
    area_clean_range = glGetUniformLocation(area_clean_program, "tile_range");
    area_clean_size = glGetUniformLocation(area_clean_program, "destination_size");
    area_clean_bounds = glGetUniformLocation(area_clean_program, "bounds");
    area_clean_skip = glGetUniformLocation(area_clean_program, "tile_skip");
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// Draws the sealed image back over the surface except where the tile ranges call a pixel clean: the seal left those
// unwritten, and the surface holds the colour it would have kept.
inline bool F3dWorldTarget::PrepareCopyCleanProgram()
{
    if (copy_clean_program) return true;
    const std::string fragment = std::string(R"(
        uniform highp sampler2D world_color;
        uniform ivec2 origin;
        out vec4 color_out;
    )") + WorldCleanPreamble() + WorldTileClean() + R"(
        void main() {
            ivec2 p = ivec2(gl_FragCoord.xy);
            if (clean_tile(p)) discard;
            ivec2 q = p - origin;
            ivec2 sz = textureSize(world_color, 0);
            if (q.x < 0 || q.y < 0 || q.x >= sz.x || q.y >= sz.y) discard;
            color_out = texelFetch(world_color, q, 0);
        }
    )";
    copy_clean_program = BuildGlProgram("world copy clean", WorldShaderVersion(), WorldCoverVertex(), fragment.c_str());
    if (!copy_clean_program) return false;
    copy_clean_color = glGetUniformLocation(copy_clean_program, "world_color");
    copy_clean_origin = glGetUniformLocation(copy_clean_program, "origin");
    copy_clean_range = glGetUniformLocation(copy_clean_program, "tile_range");
    copy_clean_bounds = glGetUniformLocation(copy_clean_program, "bounds");
    copy_clean_skip = glGetUniformLocation(copy_clean_program, "tile_skip");
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// Shared seal body for single-sampled (sampler2D) and per-sample multisampled (sampler2DMS) passes.
// The preamble supplies color_at(ivec2) and depth_at(ivec2). The pass draws into an image whose first pixel is the
// source's pixel origin.
//
// A pixel at the depth clear shows the cartridge's fog fill: nothing was drawn there. Such a pixel closes a run of up
// to reach gap pixels along an axis (F3dSealReach): at 2400x1080 a sub-pixel N64 gap is a slit 2 to 5 pixels wide,
// and a run of 1 left every pixel of it red. Nothing passes through a cleared pixel, so no concave crease can lie
// there and the surfaces that end its run need not be carried on to it either. A drawn pixel seen through a gap keeps
// the run of 1 and the carried bound: there the seal must tell a gap from a crease, and a drawn pixel is never fog red.
inline const char* WorldSealFragmentBody()
{
    return R"(
        uniform ivec4 bounds;
        uniform ivec2 reach;
        uniform ivec2 origin;
        out vec4 color_out;
        const float kGap = 1.0 / 65536.0;
        const int kNotch = 3;
        bool inside(ivec2 p) { return all(greaterThanEqual(p, bounds.xy)) && all(lessThanEqual(p, bounds.zw)); }
        bool cleared(float d) { return d >= 1.0; }
        // Whether p is known to keep its colour without reading its neighbours, and what the pass writes for such a
        // pixel: each program defines these after the body.
        bool n64c_skip(ivec2 p);
        void n64c_keep(ivec2 p);
        int axis_room(ivec2 p, ivec2 s) {
            return s.x > 0 ? bounds.z - p.x : s.x < 0 ? p.x - bounds.x : s.y > 0 ? bounds.w - p.y : p.y - bounds.y;
        }
        // How far the surface at n recedes over one step toward p, read from the two steps beyond n. A plane changes as
        // much over each step. A step onto another surface is a jump, not a slope: onto a pillar nearer than the wall
        // beside a seam, or onto the gap of a seam further on. The step that changes less is the surface's own.
        float recede(ivec2 n, ivec2 s, float dn) {
            if (!inside(n + s)) return 0.0;
            float beyond = depth_at(n + s);
            float rise = dn - beyond;
            if (inside(n + 2 * s)) {
                float further = beyond - depth_at(n + 2 * s);
                if (abs(further) < abs(rise)) rise = further;
            }
            return max(rise, 0.0);
        }
        // One-sided check for a drawn pixel (run limit is 1): whether p + s is a nearer surface whose carried plane
        // lies in front of d.
        bool ends_drawn(ivec2 p, ivec2 s, float d) {
            ivec2 q = p + s;
            if (!inside(q)) return false;
            float dq = depth_at(q);
            if (d <= dq + kGap) return false;
            return d > dq + recede(q, s, dq) + kGap;
        }
        // Two-sided gap check for a drawn pixel along s (run limit is 1): verify both immediate neighbours are nearer
        // before reading recede() slopes, rejecting monotonic walls/floors in 1 to 2 depth fetches with zero slope reads.
        bool across_drawn(ivec2 p, ivec2 s, float d) {
            ivec2 pa = p + s;
            ivec2 pb = p - s;
            if (!inside(pa) || !inside(pb)) return false;
            float da = depth_at(pa);
            if (d <= da + kGap) return false;
            float db = depth_at(pb);
            if (d <= db + kGap) return false;
            return d > da + recede(pa, s, da) + kGap && d > db + recede(pb, -s, db) + kGap;
        }
        // One-sided scan for a cleared pixel along a cardinal step s (bounds clamped before the loop, no recede).
        int ends_cleared(ivec2 p, ivec2 s, float thresh, int most) {
            int max_k = min(most, axis_room(p, s));
            for (int k = 1; k <= max_k; ++k) {
                if (depth_at(p + k * s) < thresh) return k;
            }
            return 0;
        }
        // Two-sided gap run for a cleared pixel along a cardinal step s.
        ivec2 run_cleared(ivec2 p, ivec2 s, float thresh, int most) {
            if (axis_room(p, s) <= 0 || axis_room(p, -s) <= 0) return ivec2(0);
            int a = ends_cleared(p, s, thresh, most);
            if (a == 0) return ivec2(0);
            int b = ends_cleared(p, -s, thresh, most + 1 - a);
            return b == 0 ? ivec2(0) : ivec2(a, b);
        }
        bool across_cleared_diag(ivec2 p, ivec2 s, float thresh) {
            ivec2 pa = p + s;
            ivec2 pb = p - s;
            return inside(pa) && inside(pb) && depth_at(pa) < thresh && depth_at(pb) < thresh;
        }
        bool straight(ivec2 p, float d) {
            if (!cleared(d)) return across_drawn(p, ivec2(1, 0), d) || across_drawn(p, ivec2(0, 1), d);
            float thresh = d - kGap;
            return run_cleared(p, ivec2(1, 0), thresh, reach.x).x > 0 ||
                   run_cleared(p, ivec2(0, 1), thresh, reach.y).x > 0;
        }
        bool junction_drawn(ivec2 p, float d) {
            for (int i = 0; i < 4; ++i) {
                ivec2 n = p + (i == 0 ? ivec2(1, 0) : i == 1 ? ivec2(-1, 0) : i == 2 ? ivec2(0, 1) : ivec2(0, -1));
                if (!inside(n)) return false;
                float dn = depth_at(n);
                if (d <= dn + kGap && !straight(n, dn)) return false;
            }
            return true;
        }
        bool junction_cleared(ivec2 p, ivec2 diagonal, float thresh) {
            for (int i = 0; i < 4; ++i) {
                ivec2 n = p + (i == 0 ? ivec2(1, 0) : i == 1 ? ivec2(-1, 0) : i == 2 ? ivec2(0, 1) : ivec2(0, -1));
                if (!inside(n)) return false;
                float dn = depth_at(n);
                if (dn >= thresh && !straight(n, dn) && !(cleared(dn) && across_cleared_diag(n, diagonal, dn - kGap)))
                    return false;
            }
            return true;
        }
        // Whether the run of gap pixels from p along t, each with a nearer surface within most steps inward, ends at a
        // nearer surface within kNotch N64 pixels.
        bool closed(ivec2 p, ivec2 inward, ivec2 t, float d, int most, int notch) {
            int max_k = min(notch, axis_room(p, t));
            for (int k = 1; k <= max_k; ++k) {
                ivec2 q = p + k * t;
                float dq = depth_at(q);
                bool has_end = cleared(dq) ? (ends_cleared(q, inward, dq - kGap, most) > 0)
                                           : ends_drawn(q, inward, dq);
                if (has_end) continue;
                return d > dq + kGap;
            }
            return false;
        }
        bool edge_drawn(ivec2 p, ivec2 s, float d, out vec4 color) {
            int low = s.y == 0 ? p.x - bounds.x : p.y - bounds.y;
            int high = s.y == 0 ? bounds.z - p.x : bounds.w - p.y;
            if (min(low, high) >= 1 || low == high) return false;
            ivec2 inward = low < high ? s : -s;
            if (!ends_drawn(p, inward, d)) return false;
            int notch = kNotch * (s.y == 0 ? reach.y : reach.x);
            ivec2 t = s.yx;
            if (!closed(p, inward, t, d, 1, notch) || !closed(p, inward, -t, d, 1, notch)) return false;
            color = color_at(p + inward);
            return true;
        }
        bool edge_cleared(ivec2 p, ivec2 s, float d, float thresh, out vec4 color) {
            int most = s.y == 0 ? reach.x : reach.y;
            int low = s.y == 0 ? p.x - bounds.x : p.y - bounds.y;
            int high = s.y == 0 ? bounds.z - p.x : bounds.w - p.y;
            int out_steps = min(low, high);
            if (out_steps >= most || low == high) return false;
            ivec2 inward = low < high ? s : -s;
            for (int step = 1; step <= out_steps; ++step)
                if (depth_at(p - step * inward) < thresh) return false;
            int k = ends_cleared(p, inward, thresh, most - out_steps);
            if (k == 0) return false;
            int notch = kNotch * (s.y == 0 ? reach.y : reach.x);
            ivec2 t = s.yx;
            if (!closed(p, inward, t, d, most - out_steps, notch) ||
                !closed(p, inward, -t, d, most - out_steps, notch))
                return false;
            color = color_at(p + k * inward);
            return true;
        }
        void main() {
            ivec2 p = ivec2(gl_FragCoord.xy) + origin;
            if (!inside(p)) {
                color_out = color_at(p);
                return;
            }
            if (n64c_skip(p)) {
                n64c_keep(p);
                return;
            }
            float d = depth_at(p);
            vec4 sum = vec4(0.0);
            float count = 0.0;
            if (!cleared(d)) {
                if (across_drawn(p, ivec2(1, 0), d)) {
                    sum += color_at(p + ivec2(1, 0)) + color_at(p - ivec2(1, 0));
                    count += 2.0;
                }
                if (across_drawn(p, ivec2(0, 1), d)) {
                    sum += color_at(p + ivec2(0, 1)) + color_at(p - ivec2(0, 1));
                    count += 2.0;
                }
                if (count == 0.0) {
                    if (across_drawn(p, ivec2(1, 1), d) && junction_drawn(p, d)) {
                        sum += color_at(p - ivec2(1, 1)) + color_at(p + ivec2(1, 1));
                        count += 2.0;
                    } else if (across_drawn(p, ivec2(1, -1), d) && junction_drawn(p, d)) {
                        sum += color_at(p - ivec2(1, -1)) + color_at(p + ivec2(1, -1));
                        count += 2.0;
                    }
                }
                if (count == 0.0 && (p.x == bounds.x || p.x == bounds.z || p.y == bounds.y || p.y == bounds.w)) {
                    vec4 color;
                    if (edge_drawn(p, ivec2(1, 0), d, color) || edge_drawn(p, ivec2(0, 1), d, color)) {
                        sum = color;
                        count = 1.0;
                    }
                }
            } else {
                float thresh = d - kGap;
                ivec2 rx = run_cleared(p, ivec2(1, 0), thresh, reach.x);
                if (rx.x > 0) {
                    sum += color_at(p + ivec2(rx.x, 0)) * float(rx.y) + color_at(p - ivec2(rx.y, 0)) * float(rx.x);
                    count += float(rx.x + rx.y);
                }
                ivec2 ry = run_cleared(p, ivec2(0, 1), thresh, reach.y);
                if (ry.x > 0) {
                    sum += color_at(p + ivec2(0, ry.x)) * float(ry.y) + color_at(p - ivec2(0, ry.y)) * float(ry.x);
                    count += float(ry.x + ry.y);
                }
                if (count == 0.0) {
                    if (across_cleared_diag(p, ivec2(1, 1), thresh) && junction_cleared(p, ivec2(1, 1), thresh)) {
                        sum += color_at(p - ivec2(1, 1)) + color_at(p + ivec2(1, 1));
                        count += 2.0;
                    } else if (across_cleared_diag(p, ivec2(1, -1), thresh) &&
                               junction_cleared(p, ivec2(1, -1), thresh)) {
                        sum += color_at(p - ivec2(1, -1)) + color_at(p + ivec2(1, -1));
                        count += 2.0;
                    }
                }
                int band = max(reach.x, reach.y);
                if (count == 0.0 && (p.x - bounds.x < band || bounds.z - p.x < band || p.y - bounds.y < band ||
                                     bounds.w - p.y < band)) {
                    vec4 color;
                    if (edge_cleared(p, ivec2(1, 0), d, thresh, color) ||
                        edge_cleared(p, ivec2(0, 1), d, thresh, color)) {
                        sum = color;
                        count = 1.0;
                    }
                }
            }
            color_out = count > 0.0 ? sum / count : color_at(p);
        }
    )";
}

// The multisampled seals read a depth per sample and have no tile flags: no pixel is skipped.
inline const char* WorldSealNoSkip()
{
    return "\n        bool n64c_skip(ivec2 p) { return false; }\n        void n64c_keep(ivec2 p) { color_out = color_at(p); }\n";
}

// The single sampled seal, with the depth range of each 16 x 16 tile of the surface dilated by one tile
// (SealTileFlags). A pixel the range proves unchanged (WorldTileClean) takes one fetch of it in place of the dozens of
// depth reads, and is left unwritten when the caller reads it from the unsealed colour (clean_discard).
inline std::string WorldSealTileSkip()
{
    return std::string(WorldTileClean()) + R"(
        uniform int clean_discard;
        bool n64c_skip(ivec2 p) { return clean_tile(p); }
        void n64c_keep(ivec2 p) {
            if (clean_discard != 0) discard;
            color_out = color_at(p);
        }
    )";
}

inline bool F3dWorldTarget::PrepareSealProgram()
{
    if (seal_program) return true;
    const std::string fragment = std::string(R"(
        uniform highp sampler2D world_color;
        uniform highp sampler2D world_depth;
        vec4 color_at(ivec2 p) { return texelFetch(world_color, p, 0); }
        float depth_at(ivec2 p) { return texelFetch(world_depth, p, 0).r; }
    )") + WorldSealFragmentBody() + WorldSealTileSkip();
    seal_program = BuildGlProgram("world seal", WorldShaderVersion(), WorldCoverVertex(), fragment.c_str());
    if (!seal_program) return false;
    seal_tile_flags = glGetUniformLocation(seal_program, "tile_range");
    seal_tile_skip = glGetUniformLocation(seal_program, "tile_skip");
    seal_clean_discard = glGetUniformLocation(seal_program, "clean_discard");
    seal_color = glGetUniformLocation(seal_program, "world_color");
    seal_depth = glGetUniformLocation(seal_program, "world_depth");
    seal_bounds = glGetUniformLocation(seal_program, "bounds");
    seal_runs = glGetUniformLocation(seal_program, "reach");
    seal_origin = glGetUniformLocation(seal_program, "origin");
    // The grid seal is an extra: without it the seal draws its one triangle over the whole image as before.
    seal_grid_program = BuildGlProgram("world seal grid", WorldShaderVersion(), WorldSealGridVertex(), fragment.c_str());
    if (seal_grid_program) {
        grid_color = glGetUniformLocation(seal_grid_program, "world_color");
        grid_depth = glGetUniformLocation(seal_grid_program, "world_depth");
        grid_tile_flags = glGetUniformLocation(seal_grid_program, "tile_range");
        grid_tile_skip = glGetUniformLocation(seal_grid_program, "tile_skip");
        grid_clean_discard = glGetUniformLocation(seal_grid_program, "clean_discard");
        grid_bounds = glGetUniformLocation(seal_grid_program, "bounds");
        grid_runs = glGetUniformLocation(seal_grid_program, "reach");
        grid_origin = glGetUniformLocation(seal_grid_program, "origin");
        grid_tiles = glGetUniformLocation(seal_grid_program, "tiles");
        grid_view = glGetUniformLocation(seal_grid_program, "view");
    }
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// The seal's pixel function with its output and input made over for a compute shader: no fragment output, and the pixel
// taken from g_pixel in place of the fragment's coordinate. Nothing else of the body changes.
inline std::string WorldSealComputeBody()
{
    std::string body = WorldSealFragmentBody();
    const auto replace_once = [&body](const char* from, const char* to) {
        const size_t at = body.find(from);
        if (at != std::string::npos) body.replace(at, std::strlen(from), to);
    };
    replace_once("out vec4 color_out;", "vec4 color_out;");
    replace_once("void main() {", "void seal_pixel() {");
    replace_once("ivec2(gl_FragCoord.xy)", "g_pixel");
    return body;
}

// The seal of the dirty tiles as one workgroup of 16 x 16 invocations a tile (the tile of the flags, tiles.xy and up). A
// tile the ranges call clean in whole is left unwritten, as the grid's vertex shader drops it. The workgroup loads the
// 18 x 18 depth texels around its tile once into shared memory, and depth_at reads them from there (a read past that
// window, the long scans of a gap run, fetches from the texture as before). The pixel function is the fragment seal's
// own, so a pixel takes the colour it takes there.
inline std::string WorldSealComputeSource()
{
    return std::string(R"(
        layout(local_size_x = 16, local_size_y = 16) in;
        uniform highp sampler2D world_color;
        uniform highp sampler2D world_depth;
        layout(rgba8, binding = 0) writeonly uniform highp image2D sealed;
        uniform ivec4 tiles;
        shared float tile_depth[18 * 18];
        ivec2 tile_corner;
        ivec2 g_pixel;
        bool g_keep = false;
        vec4 color_at(ivec2 p) { return texelFetch(world_color, p, 0); }
        float depth_at(ivec2 p) {
            ivec2 q = p - tile_corner;
            if (q.x >= 0 && q.y >= 0 && q.x < 18 && q.y < 18) return tile_depth[q.y * 18 + q.x];
            return texelFetch(world_depth, p, 0).r;
        }
    )") + WorldSealComputeBody() + WorldTileClean() + R"(
        bool n64c_skip(ivec2 p) { return clean_tile(p); }
        void n64c_keep(ivec2 p) { g_keep = true; }
        void main() {
            ivec2 tile = ivec2(tiles.x + int(gl_WorkGroupID.x), tiles.y + int(gl_WorkGroupID.y));
            ivec2 low = tile * 16;
            ivec2 high = low + 15;
            vec2 range = texelFetch(tile_range, tile, 0).rg;
            bool inside_bounds = all(greaterThanEqual(low, bounds.xy)) && all(lessThanEqual(high, bounds.zw));
            bool clean;
            if (range.y < 1.0) clean = range.y - range.x < kGap && inside_bounds;
            else if (range.x < 1.0) clean = false;
            else clean = low.x - bounds.x >= 17 && bounds.z - high.x >= 17 && low.y - bounds.y >= 17 &&
                         bounds.w - high.y >= 17;
            if (clean) return;
            tile_corner = low - 1;
            ivec2 size = textureSize(world_depth, 0);
            for (int i = int(gl_LocalInvocationIndex); i < 18 * 18; i += 16 * 16) {
                ivec2 a = tile_corner + ivec2(i % 18, i / 18);
                tile_depth[i] = (all(greaterThanEqual(a, ivec2(0))) && all(lessThan(a, size))) ? texelFetch(world_depth, a, 0).r : 2.0;
            }
            barrier();
            ivec2 p = low + ivec2(gl_LocalInvocationID.xy);
            g_pixel = p - origin;
            ivec2 image_size = imageSize(sealed);
            if (any(lessThan(g_pixel, ivec2(0))) || any(greaterThanEqual(g_pixel, image_size))) return;
            seal_pixel();
            if (!g_keep) imageStore(sealed, g_pixel, color_out);
        }
    )";
}

// Whether the compute seal can run here, probed once: an OpenGL (not ES) context of 4.3 or later with the compute and
// image entry points, and the shader building. ES waits on immutable sealed images, which image binding needs there.
inline bool F3dWorldTarget::UseSealCompute()
{
    if (!compute_enabled.load(std::memory_order_relaxed)) return false;
    if (compute_probed) return seal_compute_program != 0;
    compute_probed = true;
#ifdef USE_OPENGLES
    return false;
#else
    int major = 0, minor = 0;
    bool es = false;
    if (!f3d_gl_parse_version(reinterpret_cast<const char*>(glGetString(GL_VERSION)), &major, &minor, &es) || es ||
        !(major > 4 || (major == 4 && minor >= 3)))
        return false;
    dispatch_compute = reinterpret_cast<DispatchComputeFn>(SDL_GL_GetProcAddress("glDispatchCompute"));
    bind_image_texture = reinterpret_cast<BindImageTextureFn>(SDL_GL_GetProcAddress("glBindImageTexture"));
    memory_barrier = reinterpret_cast<MemoryBarrierFn>(SDL_GL_GetProcAddress("glMemoryBarrier"));
    if (!dispatch_compute || !bind_image_texture || !memory_barrier) return false;
    const std::string source = WorldSealComputeSource();
    const char* parts[] = {"#version 430 core\n", source.c_str()};
    const GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(shader, 2, parts, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char text[1024] = {};
        glGetShaderInfoLog(shader, sizeof text, nullptr, text);
        std::fprintf(stderr, "boot-gl: world seal compute shader failed: %s\n", text);
        glDeleteShader(shader);
        return false;
    }
    const GLuint program = glCreateProgram();
    glAttachShader(program, shader);
    glLinkProgram(program);
    glDeleteShader(shader);
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char text[1024] = {};
        glGetProgramInfoLog(program, sizeof text, nullptr, text);
        std::fprintf(stderr, "boot-gl: world seal compute program failed to link: %s\n", text);
        glDeleteProgram(program);
        return false;
    }
    seal_compute_program = program;
    cs_color = glGetUniformLocation(program, "world_color");
    cs_depth = glGetUniformLocation(program, "world_depth");
    cs_tile_flags = glGetUniformLocation(program, "tile_range");
    cs_tile_skip = glGetUniformLocation(program, "tile_skip");
    cs_bounds = glGetUniformLocation(program, "bounds");
    cs_runs = glGetUniformLocation(program, "reach");
    cs_origin = glGetUniformLocation(program, "origin");
    cs_tiles = glGetUniformLocation(program, "tiles");
    return true;
#endif
}

// The scaled composite of a view that does not fill the target: each pixel of dst_rect takes the pixel of src_rect (a
// rectangle of the world target) that the blit of src_rect onto dst_rect would, nearest or bilinear, but a read past the
// rectangle's edge is clamped to the edge. A blit filters across it, and there the world target holds the clear colour
// (the views of a split screen share one target and each clears it), so the view's border and the seams between views
// took the clear's colour at a scale that magnifies, such as 50.
inline bool F3dWorldTarget::PrepareClipCompositeProgram()
{
    if (clip_program) return true;
    const char* fragment = R"(
        uniform highp sampler2D source_pixels;
        uniform ivec4 src_rect;
        uniform ivec4 dst_rect;
        uniform int smooth_filter;
        out vec4 color_out;
        vec4 texel(ivec2 p) {
            return texelFetch(source_pixels, clamp(p, src_rect.xy, src_rect.xy + src_rect.zw - 1), 0);
        }
        void main() {
            vec2 s = (gl_FragCoord.xy - vec2(dst_rect.xy)) * vec2(src_rect.zw) / vec2(dst_rect.zw);
            if (smooth_filter == 0) {
                color_out = texel(src_rect.xy + ivec2(floor(s)));
                return;
            }
            vec2 f = s - 0.5;
            ivec2 i0 = ivec2(floor(f));
            vec2 w = f - vec2(i0);
            ivec2 at = src_rect.xy + i0;
            color_out = mix(mix(texel(at), texel(at + ivec2(1, 0)), w.x),
                            mix(texel(at + ivec2(0, 1)), texel(at + ivec2(1, 1)), w.x), w.y);
        }
    )";
    clip_program = BuildGlProgram("world composite clip", WorldShaderVersion(), WorldCoverVertex(), fragment);
    if (!clip_program) return false;
    clip_source = glGetUniformLocation(clip_program, "source_pixels");
    clip_src_rect = glGetUniformLocation(clip_program, "src_rect");
    clip_dst_rect = glGetUniformLocation(clip_program, "dst_rect");
    clip_smooth = glGetUniformLocation(clip_program, "smooth_filter");
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// Draws the sealed image's pixel under each fragment: every sample a fragment covers takes it.
inline bool F3dWorldTarget::PrepareCopyProgram()
{
    if (copy_program) return true;
    const char* fragment = R"(
        uniform highp sampler2D world_color;
        uniform ivec2 origin;
        out vec4 color_out;
        void main() {
            ivec2 p = ivec2(gl_FragCoord.xy) - origin;
            ivec2 sz = textureSize(world_color, 0);
            if (p.x < 0 || p.y < 0 || p.x >= sz.x || p.y >= sz.y) discard;
            color_out = texelFetch(world_color, p, 0);
        }
    )";
    copy_program = BuildGlProgram("world copy", WorldShaderVersion(), WorldCoverVertex(), fragment);
    if (!copy_program) return false;
    copy_color = glGetUniformLocation(copy_program, "world_color");
    copy_origin = glGetUniformLocation(copy_program, "origin");
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// The resolved colour (in format, the surface's colour format) and depth at w x h.
inline bool F3dWorldTarget::PrepareResolved(int w, int h, GLint format)
{
    if (resolved.width == w && resolved.height == h && resolved_format == format) return resolved.complete;
    if (!WorldImageFits(w, h)) {
        ReportWorldImage("resolved", w, h, "exceeds the GL limits");
        return false;
    }
    GLint draw, read, texture;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    if (!resolved.framebuffer) {
        glGenFramebuffers(1, &resolved.framebuffer);
        glGenTextures(1, &resolved.texture);
        glGenTextures(1, &resolved_depth);
    }
    const GLenum layout = format == GL_RGB8 ? GL_RGB : GL_RGBA;
    WorldImageAttach(resolved.framebuffer, GL_COLOR_ATTACHMENT0, resolved.texture, format, layout, GL_UNSIGNED_BYTE, w,
                     h);
    WorldImageAttach(resolved.framebuffer, GL_DEPTH_STENCIL_ATTACHMENT, resolved_depth, GL_DEPTH24_STENCIL8,
                     GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, w, h);
    resolved.complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    resolved.width = w;
    resolved.height = h;
    resolved_format = format;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, read);
    glBindTexture(GL_TEXTURE_2D, texture);
    if (!resolved.complete) ReportWorldImage("resolved", w, h, "is an incomplete framebuffer");
    return resolved.complete;
}

inline bool F3dWorldTarget::PrepareMsaaPrograms()
{
    if (seal_ms_program && copy_ms_program) return true;
    if (!msaa_gl.Init()) return false;
    if (!seal_ms_program) {
        const std::string fragment = std::string(R"(
            uniform highp sampler2DMS world_color;
            uniform highp sampler2DMS world_depth;
            uniform int sample_index;
            vec4 color_at(ivec2 p) { return texelFetch(world_color, p, sample_index); }
            float depth_at(ivec2 p) { return texelFetch(world_depth, p, sample_index).r; }
        )") + WorldSealFragmentBody() + WorldSealNoSkip();
        seal_ms_program = BuildGlProgram("world seal msaa", WorldMsaaShaderVersion(), WorldCoverVertex(), fragment.c_str());
        if (!seal_ms_program) return false;
        seal_ms_color = glGetUniformLocation(seal_ms_program, "world_color");
        seal_ms_depth = glGetUniformLocation(seal_ms_program, "world_depth");
        seal_ms_bounds = glGetUniformLocation(seal_ms_program, "bounds");
        seal_ms_runs = glGetUniformLocation(seal_ms_program, "reach");
        seal_ms_sample = glGetUniformLocation(seal_ms_program, "sample_index");
        seal_ms_origin = glGetUniformLocation(seal_ms_program, "origin");
    }
    if (!copy_ms_program) {
        const char* copy_fragment = R"(
            uniform highp sampler2DMS world_color;
            uniform int sample_index;
            uniform ivec2 origin;
            out vec4 color_out;
            void main() {
                ivec2 p = ivec2(gl_FragCoord.xy) - origin;
                ivec2 sz = textureSize(world_color);
                if (p.x < 0 || p.y < 0 || p.x >= sz.x || p.y >= sz.y) discard;
                color_out = texelFetch(world_color, p, sample_index);
            }
        )";
        copy_ms_program = BuildGlProgram("world copy msaa", WorldMsaaShaderVersion(), WorldCoverVertex(), copy_fragment);
        if (!copy_ms_program) return false;
        copy_ms_color = glGetUniformLocation(copy_ms_program, "world_color");
        copy_ms_sample = glGetUniformLocation(copy_ms_program, "sample_index");
        copy_ms_origin = glGetUniformLocation(copy_ms_program, "origin");
    }
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

inline bool F3dWorldTarget::PrepareMsaaSamplePrograms()
{
    if (seal_ms_sample_program && copy_ms_sample_program) return true;
    if (!msaa_gl.SampleShadingSupported()) return false;
    if (!seal_ms_sample_program) {
        const std::string fragment = std::string(R"(
            uniform highp sampler2DMS world_color;
            uniform highp sampler2DMS world_depth;
            vec4 color_at(ivec2 p) { return texelFetch(world_color, p, gl_SampleID); }
            float depth_at(ivec2 p) { return texelFetch(world_depth, p, gl_SampleID).r; }
        )") + WorldSealFragmentBody() + WorldSealNoSkip();
        seal_ms_sample_program =
            BuildGlProgram("world seal msaa sample", WorldMsaaSampleShaderVersion(), WorldCoverVertex(), fragment.c_str());
        if (!seal_ms_sample_program) return false;
        seal_ms_sample_color = glGetUniformLocation(seal_ms_sample_program, "world_color");
        seal_ms_sample_depth = glGetUniformLocation(seal_ms_sample_program, "world_depth");
        seal_ms_sample_bounds = glGetUniformLocation(seal_ms_sample_program, "bounds");
        seal_ms_sample_runs = glGetUniformLocation(seal_ms_sample_program, "reach");
        seal_ms_sample_origin = glGetUniformLocation(seal_ms_sample_program, "origin");
    }
    if (!copy_ms_sample_program) {
        const char* copy_fragment = R"(
            uniform highp sampler2DMS world_color;
            uniform ivec2 origin;
            out vec4 color_out;
            void main() {
                ivec2 p = ivec2(gl_FragCoord.xy) - origin;
                ivec2 sz = textureSize(world_color);
                if (p.x < 0 || p.y < 0 || p.x >= sz.x || p.y >= sz.y) discard;
                color_out = texelFetch(world_color, p, gl_SampleID);
            }
        )";
        copy_ms_sample_program =
            BuildGlProgram("world copy msaa sample", WorldMsaaSampleShaderVersion(), WorldCoverVertex(), copy_fragment);
        if (!copy_ms_sample_program) return false;
        copy_ms_sample_color = glGetUniformLocation(copy_ms_sample_program, "world_color");
        copy_ms_sample_origin = glGetUniformLocation(copy_ms_sample_program, "origin");
    }
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

inline bool F3dWorldTarget::Begin(uint32_t w, uint32_t h, bool area)
{
    if (w > INT32_MAX || h > INT32_MAX || !PrepareSealProgram() || (area && !PrepareAreaProgram()) ||
        !PrepareTarget((int)w, (int)h) || !PrepareSealed((int)w, (int)h))
        return false;
    if (area) PrepareAreaCleanProgram(); // without it the composite reads the whole sealed image
    F3dWorldGlState tracked;
    if (gl_state_reader && gl_state_reader(gl_state_user, &tracked))
        native_framebuffer = (GLint)tracked.draw_fbo;
    else
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &native_framebuffer);
    return native_framebuffer != 0;
}

inline void F3dWorldTarget::DiscardColorTarget(bool leaves_pixels_unwritten)
{
    // A pass that skips pixels takes a clear, not an invalidate: a tile GPU gives an invalidated target's unwritten
    // pixels back as stale tile memory (f3d_present_policy.h).
    if (SealDiscardInvalidates(UsesInvalidateFramebuffer(), leaves_pixels_unwritten)) {
        const GLenum attachment = GL_COLOR_ATTACHMENT0;
        invalidate_fb(GL_DRAW_FRAMEBUFFER, 1, &attachment);
    } else {
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

// Draws the pixels of color inside shade, its gaps inside bounds sealed, into the sealed image of shade's size: the
// image's first pixel is shade's. The seal reads no pixel outside bounds, so a shade of bounds leaves every pixel it
// needs. The image is invalidated (or cleared when glInvalidateFramebuffer is unavailable) before the full-coverage
// pass so tile-based GPUs skip tile loads and desktop GPUs skip redundant clear writes. The caller keeps the GL state
// it changes.
inline F3dWorldTarget::Image* F3dWorldTarget::Seal(GLuint color_texture, GLuint depth_texture, int width,
                                                   int height, F3dWorldRect bounds, F3dWorldRect shade,
                                                   bool discard_clean, bool* tiled_out, bool reuse_larger)
{
    Image* image = PrepareSealed(shade.width, shade.height, reuse_larger);
    if (!image) return nullptr;
    const int x0 = std::max(bounds.x, 0), y0 = std::max(bounds.y, 0);
    const int x1 = std::min(bounds.x + bounds.width, width) - 1;
    const int y1 = std::min(bounds.y + bounds.height, height) - 1;
    // The tile flags pay for themselves on a seal over a large area: one read of the depth in place of the dozens a
    // pixel of an empty sky takes. The seal reads at most reach <= kMaxSealReach (16) pixels from a pixel before it
    // meets a drawn one, and the 3 x 3 tiles of 16 x 16 reach 16 pixels past any pixel of the middle tile.
    const bool tiled = tile_skip_enabled && seal_reach.x <= kMaxSealReach && seal_reach.y <= kMaxSealReach &&
                       x1 >= x0 && y1 >= y0 &&
                       (int64_t)(x1 - x0 + 1) * (y1 - y0 + 1) >= (int64_t)kTileSkipMinPixels &&
                       SealTileFlags(depth_texture, width, height, x0, y0, x1, y1);
    last_seal_bounds[0] = x0;
    last_seal_bounds[1] = y0;
    last_seal_bounds[2] = x1;
    last_seal_bounds[3] = y1;
    if (tiled_out) *tiled_out = tiled;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, image->framebuffer);
    glViewport(0, 0, shade.width, shade.height);
    glDisable(GL_SCISSOR_TEST);
    DiscardColorTarget(tiled && discard_clean);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, depth_texture);
    glBindSampler(1, 0);
    if (tiled) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, tile_texture);
        glBindSampler(2, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, color_texture);
    glBindSampler(0, 0);
    glBindVertexArray(vao);
    if (tiled && discard_clean && UseSealCompute()) {
        const int first_tile_x = x0 >> 4, first_tile_y = y0 >> 4;
        const int columns = (x1 >> 4) - first_tile_x + 1, rows = (y1 >> 4) - first_tile_y + 1;
        glUseProgram(seal_compute_program);
        glUniform1i(cs_color, 0);
        glUniform1i(cs_depth, 1);
        glUniform1i(cs_tile_flags, 2);
        glUniform1i(cs_tile_skip, 1);
        glUniform4i(cs_bounds, x0, y0, x1, y1);
        glUniform2i(cs_runs, seal_reach.x, seal_reach.y);
        glUniform2i(cs_origin, shade.x, shade.y);
        glUniform4i(cs_tiles, first_tile_x, first_tile_y, columns, rows);
        bind_image_texture(0, image->texture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
        dispatch_compute((GLuint)columns, (GLuint)rows, 1);
        memory_barrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT |
                       GL_TEXTURE_UPDATE_BARRIER_BIT);
    } else if (tiled && discard_clean && seal_grid_program) {
        // The clean pixels are left unwritten and nothing reads them from this image, so only the tiles that may hold a
        // pixel to seal are drawn: a sky or a flat wall costs one vertex fetch of its tile in place of a fragment per pixel.
        const int first_tile_x = x0 >> 4, first_tile_y = y0 >> 4;
        const int columns = (x1 >> 4) - first_tile_x + 1, rows = (y1 >> 4) - first_tile_y + 1;
        glUseProgram(seal_grid_program);
        glUniform1i(grid_color, 0);
        glUniform1i(grid_depth, 1);
        glUniform1i(grid_tile_flags, 2);
        glUniform1i(grid_tile_skip, 1);
        glUniform1i(grid_clean_discard, 1);
        glUniform4i(grid_bounds, x0, y0, x1, y1);
        glUniform2i(grid_runs, seal_reach.x, seal_reach.y);
        glUniform2i(grid_origin, shade.x, shade.y);
        glUniform4i(grid_tiles, first_tile_x, first_tile_y, columns, rows);
        glUniform2i(grid_view, shade.width, shade.height);
        glDrawArrays(GL_TRIANGLES, 0, 6 * columns * rows);
    } else {
        glUseProgram(seal_program);
        glUniform1i(seal_color, 0);
        glUniform1i(seal_depth, 1);
        glUniform1i(seal_tile_flags, 2);
        glUniform1i(seal_tile_skip, tiled ? 1 : 0);
        glUniform1i(seal_clean_discard, tiled && discard_clean ? 1 : 0);
        glUniform4i(seal_bounds, x0, y0, x1, y1);
        glUniform2i(seal_runs, seal_reach.x, seal_reach.y);
        glUniform2i(seal_origin, shade.x, shade.y);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    if (tiled) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }
    return image;
}

// The tile flags of a seal in three small passes, each over far fewer pixels than the depth: a flag per 4 x 4 block of
// the depth that holds a pixel nearer than the clear, a flag per 16 x 16 tile (any of its 16 blocks), and the tile
// flags dilated by one tile (any of the 3 x 3 tiles around). The seal reads the last: one fetch for a pixel.
inline bool F3dWorldTarget::PrepareTileProgram()
{
    if (tile_program && tile_or_program) return true;
    if (!tile_program) {
        const char* fragment = R"(
        uniform highp sampler2D world_depth;
        uniform ivec2 surface_size;
        out vec4 color_out;
        void main() {
            ivec2 first = ivec2(gl_FragCoord.xy) * 4;
            ivec2 last = min(first + 4, surface_size);
            vec2 range = vec2(2.0, -1.0); // the smallest and the largest depth: empty until a texel is read
            for (int y = first.y; y < last.y; ++y) {
                for (int x = first.x; x < last.x; ++x) {
                    float d = texelFetch(world_depth, ivec2(x, y), 0).r;
                    range = vec2(min(range.x, d), max(range.y, d));
                }
            }
            color_out = vec4(range, 0.0, 0.0);
        }
    )";
        tile_program = BuildGlProgram("world seal blocks", WorldShaderVersion(), WorldCoverVertex(), fragment);
        if (!tile_program) return false;
        tile_depth = glGetUniformLocation(tile_program, "world_depth");
        tile_surface = glGetUniformLocation(tile_program, "surface_size");
    }
    if (!tile_or_program) {
        // A range is the range of the span x span texels of the source from t * stride + base that lie inside it.
        const char* fragment = R"(
        uniform highp sampler2D flags;
        uniform ivec2 flags_size;
        uniform int span;
        uniform int stride;
        uniform int base;
        out vec4 color_out;
        void main() {
            ivec2 first = ivec2(gl_FragCoord.xy) * stride + base;
            vec2 range = vec2(2.0, -1.0);
            for (int y = 0; y < span; ++y) {
                for (int x = 0; x < span; ++x) {
                    ivec2 q = first + ivec2(x, y);
                    if (all(greaterThanEqual(q, ivec2(0))) && all(lessThan(q, flags_size))) {
                        vec2 r = texelFetch(flags, q, 0).rg;
                        range = vec2(min(range.x, r.x), max(range.y, r.y));
                    }
                }
            }
            color_out = vec4(range, 0.0, 0.0);
        }
    )";
        tile_or_program = BuildGlProgram("world seal tile or", WorldShaderVersion(), WorldCoverVertex(), fragment);
        if (!tile_or_program) return false;
        tile_or_flags = glGetUniformLocation(tile_or_program, "flags");
        tile_or_size = glGetUniformLocation(tile_or_program, "flags_size");
        tile_or_span = glGetUniformLocation(tile_or_program, "span");
        tile_or_stride = glGetUniformLocation(tile_or_program, "stride");
        tile_or_base = glGetUniformLocation(tile_or_program, "base");
    }
    if (!vao) glGenVertexArrays(1, &vao);
    return true;
}

// Makes image an RG32F texture of w x h (a depth range: exact, which no half float is) with a framebuffer on it. False
// when it is incomplete, as on a GL that cannot draw to float colour: the seal then reads every depth.
inline bool F3dWorldTarget::PrepareTileImage(TileImage& image, int w, int h)
{
    if (image.texture && image.width == w && image.height == h) return true;
    GLint draw, texture;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    if (!image.texture) glGenTextures(1, &image.texture);
    if (!image.framebuffer) glGenFramebuffers(1, &image.framebuffer);
    glBindTexture(GL_TEXTURE_2D, image.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG32F, w, h, 0, GL_RG, GL_FLOAT, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, image.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image.texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)draw);
    glBindTexture(GL_TEXTURE_2D, (GLuint)texture);
    image.width = complete ? w : 0;
    image.height = complete ? h : 0;
    return complete;
}

// One or pass from source into target over the texels first..last (scissored): each target texel is the or of
// span x span source texels from t * stride + base.
inline void F3dWorldTarget::TileOrPass(const TileImage& source, const TileImage& target, int span, int stride, int base,
                                       int first_x, int first_y, int last_x, int last_y)
{
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.framebuffer);
    glViewport(0, 0, target.width, target.height);
    glScissor(first_x, first_y, last_x - first_x + 1, last_y - first_y + 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, source.texture);
    glBindSampler(1, 0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(tile_or_program);
    glUniform1i(tile_or_flags, 1);
    glUniform2i(tile_or_size, source.width, source.height);
    glUniform1i(tile_or_span, span);
    glUniform1i(tile_or_stride, stride);
    glUniform1i(tile_or_base, base);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

inline bool F3dWorldTarget::SealTileFlags(GLuint depth_texture, int width, int height, int x0, int y0, int x1, int y1)
{
    if (tile_float_unsupported || !PrepareTileProgram() || width <= 0 || height <= 0) return false;
    const int tiles_x = (width + 15) / 16, tiles_y = (height + 15) / 16;
    if (!PrepareTileImage(tile_blocks, tiles_x * 4, tiles_y * 4) || !PrepareTileImage(tile_raw, tiles_x, tiles_y) ||
        !PrepareTileImage(tile_dilated, tiles_x, tiles_y)) {
        tile_float_unsupported = true;
        return false;
    }
    tile_texture = tile_dilated.texture;
    // The seal reads the dilated flag of the tiles of its bounds, which reads the raw flags one tile around them.
    const int first_x = std::max(0, (x0 >> 4) - 1), first_y = std::max(0, (y0 >> 4) - 1);
    const int last_x = std::min(tiles_x - 1, (x1 >> 4) + 1), last_y = std::min(tiles_y - 1, (y1 >> 4) + 1);
    glEnable(GL_SCISSOR_TEST);
    glBindVertexArray(vao);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, tile_blocks.framebuffer);
    glViewport(0, 0, tile_blocks.width, tile_blocks.height);
    glScissor(first_x * 4, first_y * 4, (last_x - first_x + 1) * 4, (last_y - first_y + 1) * 4);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, depth_texture);
    glBindSampler(1, 0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(tile_program);
    glUniform1i(tile_depth, 1);
    glUniform2i(tile_surface, width, height);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    TileOrPass(tile_blocks, tile_raw, 4, 4, 0, first_x, first_y, last_x, last_y);
    TileOrPass(tile_raw, tile_dilated, 3, 1, -1, std::max(0, x0 >> 4), std::max(0, y0 >> 4),
               std::min(tiles_x - 1, x1 >> 4), std::min(tiles_y - 1, y1 >> 4));
    glDisable(GL_SCISSOR_TEST);
    return true;
}

inline void F3dWorldTarget::End(int tw, int th, F3dWorldRect clip, bool area)
{
    const GLuint native = (GLuint)native_framebuffer;
    const int width = target.width, height = target.height;
    if (tw != reported_native_width || th != reported_native_height ||
        width != reported_width || height != reported_height || smooth != reported_smooth) {
        std::fprintf(stderr, "boot-render-scale: world=%dx%d native=%dx%d filter=%s\n",
                     width, height, tw, th, area ? "area" : smooth ? "smooth" : "sharp");
        reported_native_width = tw;
        reported_native_height = th;
        reported_width = width;
        reported_height = height;
        reported_smooth = smooth;
    }
    {
        F3dWorldGlState tracked;
        const bool has_tracked = gl_state_reader && gl_state_reader(gl_state_user, &tracked);
        KeepState keep(native, has_tracked ? &tracked : nullptr);
        // The view's depth goes back to the surface over the clip alone. The views of a split screen share the target
        // one after another, each cleared before it draws, so the depth outside this view's clip is the clear, not a
        // view: written over the surface it would wipe the depth of the views sealed before it.
        const F3dWorldRect scaled = ScaleWorldRect(clip, tw, th, width, height);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, target.framebuffer);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, native);
        glBlitFramebuffer(scaled.x, scaled.y, scaled.x + scaled.width, scaled.y + scaled.height, clip.x, clip.y,
                          clip.x + clip.width, clip.y + clip.height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
        // The world target holds one view at a time: its edges are the clip's, at the world scale. The scaled
        // composite filters across the clip's edge, so every pixel of the sealed image is drawn. Without a sealed
        // image the view is composited unsealed.
        const Image* image;
        // A sealed image only the composite reads: with the area composite, the pixels the tile ranges call clean are
        // left unwritten and read from the unsealed colour, so a clean tile moves no sealed pixel in or out.
        bool clean_read = false;
        {
            F3dPassScope timed(pass_timer, F3dPass::Seal);
            image = Seal(target.texture, depth, width, height, scaled, {0, 0, width, height},
                         area && area_clean_program != 0, &clean_read);
            clean_read = clean_read && area && area_clean_program != 0;
        }
        const Image& source = image ? *image : target;

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, native);
        glEnable(GL_SCISSOR_TEST);
        glScissor(clip.x, clip.y, clip.width, clip.height);
        const bool whole_view = clip.x == 0 && clip.y == 0 && clip.width == tw && clip.height == th;
        if (!area && !whole_view && scaled.width > 0 && scaled.height > 0 && PrepareClipCompositeProgram()) {
            // A view of a split screen: filter inside its own pixels of the world target (see PrepareClipCompositeProgram).
            glBindVertexArray(vao);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, source.texture);
            glBindSampler(0, 0);
            glViewport(0, 0, tw, th);
            glUseProgram(clip_program);
            glUniform1i(clip_source, 0);
            glUniform4i(clip_src_rect, scaled.x, scaled.y, scaled.width, scaled.height);
            glUniform4i(clip_dst_rect, clip.x, clip.y, clip.width, clip.height);
            glUniform1i(clip_smooth, smooth ? 1 : 0);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        } else if (!area) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, source.framebuffer);
            glBlitFramebuffer(0, 0, width, height, 0, 0, tw, th,
                              GL_COLOR_BUFFER_BIT, smooth ? GL_LINEAR : GL_NEAREST);
        } else if (clean_read && image) {
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, tile_texture);
            glBindSampler(2, 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, target.texture);
            glBindSampler(1, 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, source.texture);
            glBindSampler(0, 0);
            glViewport(0, 0, tw, th);
            glUseProgram(area_clean_program);
            glUniform1i(area_clean_sealed, 0);
            glUniform1i(area_clean_raw, 1);
            glUniform1i(area_clean_range, 2);
            glUniform1i(area_clean_skip, 1);
            glUniform4i(area_clean_bounds, last_seal_bounds[0], last_seal_bounds[1], last_seal_bounds[2],
                        last_seal_bounds[3]);
            glUniform2i(area_clean_size, tw, th);
            {
                F3dPassScope timed(pass_timer, F3dPass::Area);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
        } else {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, source.texture);
            glViewport(0, 0, tw, th);
            glUseProgram(program);
            glUniform2i(destination_size, tw, th);
            F3dPassScope timed(pass_timer, F3dPass::Area);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    native_framebuffer = 0;
}

// The world target holds the view alone, so its own colour and depth are a single sampled surface the in place seal reads
// and writes: the clip, taken from the native picture to the world scale, is sealed where it stands. End then seals
// what is drawn after the clear (the weapon), and finds the gaps of the walls already closed.
inline void F3dWorldTarget::SealBeforeClear(int native_width, int native_height, F3dWorldRect clip)
{
    if (!target.complete || !depth || native_width <= 0 || native_height <= 0) return;
    const F3dWorldRect region = IntersectRect(ScaleWorldRect(clip, native_width, native_height, target.width, target.height),
                                              {0, 0, target.width, target.height});
    if (region.width <= 0 || region.height <= 0 || !PrepareSealProgram()) return;
    // The world target is bound with a plain glBindFramebuffer, so the draw framebuffer Fast3D tracks is still the game
    // surface: the sealed colour is copied into the world target by name, and the state goes back as it was.
    F3dWorldGlState tracked;
    const bool has_tracked = gl_state_reader && gl_state_reader(gl_state_user, &tracked);
    KeepState keep(target.framebuffer, has_tracked ? &tracked : nullptr);
    // As the in place seal does: a pixel the tile ranges call clean is left unwritten by the seal and by the copy, so
    // the world target keeps the colour the seal would have kept and only the dirty tiles are written back.
    const bool copy_clean = PrepareCopyCleanProgram();
    bool tiled = false;
    Image* image = Seal(target.texture, depth, target.width, target.height, region, region, copy_clean, &tiled, true);
    if (!image) return;
    if (copy_clean && tiled) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.framebuffer);
        glViewport(region.x, region.y, region.width, region.height);
        glEnable(GL_SCISSOR_TEST);
        glScissor(region.x, region.y, region.width, region.height);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, tile_texture);
        glBindSampler(2, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0); // the target's own depth, which its framebuffer holds
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, image->texture);
        glBindSampler(0, 0);
        glBindVertexArray(vao);
        glUseProgram(copy_clean_program);
        glUniform1i(copy_clean_color, 0);
        glUniform1i(copy_clean_range, 2);
        glUniform1i(copy_clean_skip, 1);
        glUniform4i(copy_clean_bounds, last_seal_bounds[0], last_seal_bounds[1], last_seal_bounds[2],
                    last_seal_bounds[3]);
        glUniform2i(copy_clean_origin, region.x, region.y);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        return;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, image->framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.framebuffer);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, region.width, region.height, region.x, region.y, region.x + region.width,
                      region.y + region.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

// The seal reads the surface's colour and depth where they are and writes the clip into a sealed image of the clip's
// size, which is copied back over the clip. Every pixel the seal leaves comes back unchanged and no pixel outside the
// clip is touched.
inline void F3dWorldTarget::SealInPlace(const F3dWorldSurface& surface, F3dWorldRect clip)
{
    const F3dWorldRect region = IntersectRect(clip, {0, 0, surface.width, surface.height});
    if (region.width <= 0 || region.height <= 0) return;
    if (surface.samples > 1) {
        SealInPlaceMsaa(surface, clip, region);
        return;
    }
    if (!surface.color || !surface.depth) {
        ReportWorldImage("surface", surface.width, surface.height, "has no colour or depth texture to seal");
        return;
    }
    F3dWorldGlState tracked;
    const bool has_tracked = gl_state_reader && gl_state_reader(gl_state_user, &tracked);
    GLint bound = 0;
    if (has_tracked)
        bound = (GLint)tracked.draw_fbo;
    else
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &bound);
    if (bound == 0) return;
    if (!PrepareSealProgram()) return;
    const GLuint native = (GLuint)bound;
    KeepState keep(native, has_tracked ? &tracked : nullptr);
    const bool can_swap = color_swapper != nullptr && swap_enabled.load(std::memory_order_relaxed) &&
                          (int64_t)region.width * region.height * 4 >= (int64_t)surface.width * surface.height * 3;
    const F3dWorldRect shade = can_swap ? F3dWorldRect{0, 0, surface.width, surface.height} : region;
    // Copied back over the surface (no swap), a clean pixel is left unwritten by the seal and by the copy: the surface
    // holds the colour the seal would have kept. A swap takes the whole sealed image, so it is written whole.
    const bool copy_clean = !can_swap && PrepareCopyCleanProgram();
    bool tiled = false;
    // A swap takes the whole sealed image for the surface's colour, so it needs the exact size.
    Image* image = Seal(surface.color, surface.depth, surface.width, surface.height, clip, shade, copy_clean, &tiled,
                        !can_swap);
    if (!image) return;
    if (can_swap && color_swapper(color_swap_user, native, surface.color, image->texture, 1)) {
        image->texture = surface.color;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, image->framebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, image->texture, 0);
        return;
    }
    if (copy_clean && tiled) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, native);
        glViewport(region.x, region.y, region.width, region.height);
        glEnable(GL_SCISSOR_TEST);
        glScissor(region.x, region.y, region.width, region.height);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, tile_texture);
        glBindSampler(2, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0); // the surface's own depth, which the draw's framebuffer holds
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, image->texture);
        glBindSampler(0, 0);
        glBindVertexArray(vao);
        glUseProgram(copy_clean_program);
        glUniform1i(copy_clean_color, 0);
        glUniform1i(copy_clean_range, 2);
        glUniform1i(copy_clean_skip, 1);
        glUniform4i(copy_clean_bounds, last_seal_bounds[0], last_seal_bounds[1], last_seal_bounds[2],
                    last_seal_bounds[3]);
        glUniform2i(copy_clean_origin, shade.x, shade.y);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        return;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, image->framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, native);
    const int sx0 = can_swap ? region.x : 0, sy0 = can_swap ? region.y : 0;
    const int sx1 = sx0 + region.width, sy1 = sy0 + region.height;
    const int x1 = region.x + region.width, y1 = region.y + region.height;
    glBlitFramebuffer(sx0, sy0, sx1, sy1, region.x, region.y, x1, y1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

// Copies the colour of region of the bound surface into an image of its own. The copy is a blit between two single
// sampled colour images, so it reads what the seal left and writes nothing on the surface.
inline uint32_t F3dWorldTarget::SaveSealed(const F3dWorldSurface& surface, F3dWorldRect region)
{
    if (surface.samples > 1 || region.width <= 0 || region.height <= 0 || !WorldImageFits(region.width, region.height))
        return 0;
    F3dWorldGlState tracked;
    const bool has_tracked = gl_state_reader && gl_state_reader(gl_state_user, &tracked);
    GLint bound = 0;
    if (has_tracked)
        bound = (GLint)tracked.draw_fbo;
    else
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &bound);
    if (bound == 0) return 0;
    const GLuint native = (GLuint)bound;
    KeepState keep(native, has_tracked ? &tracked : nullptr);
    Image image;
    glGenFramebuffers(1, &image.framebuffer);
    glGenTextures(1, &image.texture);
    WorldImageAttach(image.framebuffer, GL_COLOR_ATTACHMENT0, image.texture, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE,
                     region.width, region.height);
    image.complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    image.width = region.width;
    image.height = region.height;
    if (!image.complete) {
        glDeleteFramebuffers(1, &image.framebuffer);
        glDeleteTextures(1, &image.texture);
        return 0;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, native);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, image.framebuffer);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(region.x, region.y, region.x + region.width, region.y + region.height, 0, 0, region.width,
                      region.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    const uint32_t handle = next_saved_sealed++;
    saved_sealed[handle] = image;
    return handle;
}

inline void F3dWorldTarget::RestoreSealed(uint32_t handle, F3dWorldRect region)
{
    const auto found = saved_sealed.find(handle);
    if (found == saved_sealed.end() || found->second.width != region.width || found->second.height != region.height)
        return;
    F3dWorldGlState tracked;
    const bool has_tracked = gl_state_reader && gl_state_reader(gl_state_user, &tracked);
    GLint bound = 0;
    if (has_tracked)
        bound = (GLint)tracked.draw_fbo;
    else
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &bound);
    if (bound == 0) return;
    const GLuint native = (GLuint)bound;
    KeepState keep(native, has_tracked ? &tracked : nullptr);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, found->second.framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, native);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, region.width, region.height, region.x, region.y, region.x + region.width,
                      region.y + region.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
}

inline void F3dWorldTarget::DropSealed(uint32_t handle)
{
    const auto found = saved_sealed.find(handle);
    if (found == saved_sealed.end()) return;
    glDeleteFramebuffers(1, &found->second.framebuffer);
    glDeleteTextures(1, &found->second.texture);
    saved_sealed.erase(found);
}

// Seals a multisampled surface per sample index into sealed_ms, then copies sealed samples back into the bound
// multisampled surface inside region using glSampleMaski (works on both OpenGL 3.2 and OpenGL ES 3.1, where
// glBlitFramebuffer into a multisampled draw framebuffer is invalid). A surface it cannot read per sample is sealed
// resolved: multisampled renderbuffers, or a GL without multisample textures (OpenGL ES 3.0, refused storage).
inline void F3dWorldTarget::SealInPlaceMsaa(const F3dWorldSurface& surface, F3dWorldRect clip, F3dWorldRect region)
{
    F3dWorldGlState tracked;
    const bool has_tracked = gl_state_reader && gl_state_reader(gl_state_user, &tracked);
    GLint bound = 0;
    if (has_tracked)
        bound = (GLint)tracked.draw_fbo;
    else
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &bound);
    if (bound == 0) return;
    const GLuint native = (GLuint)bound;
    if (!surface.color || !surface.depth || !msaa_gl.Init()) {
        SealResolvedMsaa(surface, clip, region, native, has_tracked ? &tracked : nullptr);
        return;
    }
    int samples = surface.samples;
    if (samples_cache.fbo == native && samples_cache.color == surface.color && samples_cache.width == surface.width &&
        samples_cache.height == surface.height && samples_cache.requested == surface.samples &&
        samples_cache.actual > 1) {
        samples = samples_cache.actual;
    } else {
        GLint fb_samples = 0;
        glGetIntegerv(GL_SAMPLES, &fb_samples);
        samples = fb_samples > 1 ? (int)fb_samples : surface.samples;
        samples_cache = {native, surface.color, surface.width, surface.height, surface.samples, samples};
    }
    const bool single_pass = msaa_gl.SampleShadingSupported() && PrepareMsaaSamplePrograms();
    if (!msaa_gl.Supported(samples) || (!single_pass && !PrepareMsaaPrograms())) {
        SealResolvedMsaa(surface, clip, region, native, has_tracked ? &tracked : nullptr);
        return;
    }
    const bool can_swap = color_swapper != nullptr && swap_enabled.load(std::memory_order_relaxed) &&
                          (int64_t)region.width * region.height * 4 >= (int64_t)surface.width * surface.height * 3;
    const F3dWorldRect shade = can_swap ? F3dWorldRect{0, 0, surface.width, surface.height} : region;
    MsaaImage* image = PrepareSealedMsaa(shade.width, shade.height, samples);
    if (!image) {
        SealResolvedMsaa(surface, clip, region, native, has_tracked ? &tracked : nullptr);
        return;
    }
    KeepState keep(native, has_tracked ? &tracked : nullptr);
#ifndef USE_OPENGLES
    const bool multisample_enabled = has_tracked ? true : (glIsEnabled(GL_MULTISAMPLE) == GL_TRUE);
    if (!multisample_enabled) glEnable(GL_MULTISAMPLE);
#endif
    const int x0 = std::max(clip.x, 0), y0 = std::max(clip.y, 0);
    const int x1 = std::min(clip.x + clip.width, surface.width) - 1;
    const int y1 = std::min(clip.y + clip.height, surface.height) - 1;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, image->framebuffer);
    glViewport(0, 0, shade.width, shade.height);
    glDisable(GL_SCISSOR_TEST);
    DiscardColorTarget();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, surface.depth);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, surface.color);
    glBindVertexArray(vao);
    if (single_pass) {
        glUseProgram(seal_ms_sample_program);
        glUniform1i(seal_ms_sample_color, 0);
        glUniform1i(seal_ms_sample_depth, 1);
        glUniform4i(seal_ms_sample_bounds, x0, y0, x1, y1);
        glUniform2i(seal_ms_sample_runs, seal_reach.x, seal_reach.y);
        glUniform2i(seal_ms_sample_origin, shade.x, shade.y);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    } else {
        glEnable(GL_SAMPLE_MASK);
        glUseProgram(seal_ms_program);
        glUniform1i(seal_ms_color, 0);
        glUniform1i(seal_ms_depth, 1);
        glUniform4i(seal_ms_bounds, x0, y0, x1, y1);
        glUniform2i(seal_ms_runs, seal_reach.x, seal_reach.y);
        glUniform2i(seal_ms_origin, shade.x, shade.y);
        for (int s = 0; s < samples; ++s) {
            msaa_gl.SetSampleMask(1u << s);
            glUniform1i(seal_ms_sample, s);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    bool swapped = false;
    if (can_swap && color_swapper(color_swap_user, native, surface.color, image->texture, samples)) {
        const GLuint new_native_color = image->texture;
        image->texture = surface.color;
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, image->framebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, image->texture, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
        if (samples_cache.fbo == native && samples_cache.color == surface.color)
            samples_cache.color = new_native_color;
        swapped = true;
    }
    if (!swapped) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, native);
        glViewport(region.x, region.y, region.width, region.height);
        glEnable(GL_SCISSOR_TEST);
        glScissor(region.x, region.y, region.width, region.height);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, image->texture);
        if (single_pass) {
            glUseProgram(copy_ms_sample_program);
            glUniform1i(copy_ms_sample_color, 0);
            glUniform2i(copy_ms_sample_origin, shade.x, shade.y);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        } else {
            glUseProgram(copy_ms_program);
            glUniform1i(copy_ms_color, 0);
            glUniform2i(copy_ms_origin, shade.x, shade.y);
            for (int s = 0; s < samples; ++s) {
                msaa_gl.SetSampleMask(1u << s);
                glUniform1i(copy_ms_sample, s);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
        }
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    }
    if (!single_pass) {
        msaa_gl.SetSampleMask(~0u);
        glDisable(GL_SAMPLE_MASK);
    }
#ifndef USE_OPENGLES
    if (!multisample_enabled) glDisable(GL_MULTISAMPLE);
#endif
}

// The bound multisampled surface's region is resolved, colour and depth, into the resolved image, sealed there, and the
// sealed colour is drawn back over the region. A draw writes every sample it covers, so each pixel the seal leaves
// takes the colour it resolves to already and the final resolve gives it back unchanged, while each sealed pixel
// resolves to its seal. The resolving blit needs the surface's own colour format and both rectangles the same. A
// surface without depth is left as drawn.
inline void F3dWorldTarget::SealResolvedMsaa(const F3dWorldSurface& surface, F3dWorldRect clip, F3dWorldRect region,
                                             GLuint native, const F3dWorldGlState* tracked)
{
    GLint read = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, native);
    GLint depth_type = GL_NONE, alpha = 0;
    glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                          GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &depth_type);
    glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                          GL_FRAMEBUFFER_ATTACHMENT_ALPHA_SIZE, &alpha);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
    if (depth_type == GL_NONE) {
        ReportWorldImage("multisampled surface", surface.width, surface.height, "has no depth to seal");
        return;
    }
    if (!PrepareSealProgram() || !PrepareCopyProgram() ||
        !PrepareResolved(surface.width, surface.height, alpha > 0 ? GL_RGBA8 : GL_RGB8))
        return;
    KeepState keep(native, tracked);
    const int x1 = region.x + region.width, y1 = region.y + region.height;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, native);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolved.framebuffer);
    glBlitFramebuffer(region.x, region.y, x1, y1, region.x, region.y, x1, y1,
                      GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    const Image* image = Seal(resolved.texture, resolved_depth, surface.width, surface.height, clip, region);
    if (!image) return;
    glBindFramebuffer(GL_FRAMEBUFFER, native);
    glViewport(region.x, region.y, region.width, region.height);
    glEnable(GL_SCISSOR_TEST);
    glScissor(region.x, region.y, region.width, region.height);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, image->texture);
    glBindSampler(0, 0);
    glUseProgram(copy_program);
    glUniform1i(copy_color, 0);
    glUniform2i(copy_origin, region.x, region.y);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

inline void F3dWorldTarget::Destroy()
{
    if (vao) glDeleteVertexArrays(1, &vao);
    if (program) glDeleteProgram(program);
    if (seal_program) glDeleteProgram(seal_program);
    if (seal_ms_program) glDeleteProgram(seal_ms_program);
    if (copy_ms_program) glDeleteProgram(copy_ms_program);
    if (seal_ms_sample_program) glDeleteProgram(seal_ms_sample_program);
    if (copy_ms_sample_program) glDeleteProgram(copy_ms_sample_program);
    if (copy_program) glDeleteProgram(copy_program);
    if (tile_program) glDeleteProgram(tile_program);
    if (tile_or_program) glDeleteProgram(tile_or_program);
    if (area_clean_program) glDeleteProgram(area_clean_program);
    if (copy_clean_program) glDeleteProgram(copy_clean_program);
    area_clean_program = copy_clean_program = 0;
    tile_float_unsupported = false;
    for (TileImage* image : {&tile_blocks, &tile_raw, &tile_dilated}) {
        if (image->texture) glDeleteTextures(1, &image->texture);
        if (image->framebuffer) glDeleteFramebuffers(1, &image->framebuffer);
        *image = {};
    }
    tile_program = tile_or_program = tile_texture = 0;
    if (depth) glDeleteTextures(1, &depth);
    if (resolved_depth) glDeleteTextures(1, &resolved_depth);
    resolved_depth = 0;
    resolved_format = 0;
    const auto release = [](Image& image) {
        if (image.texture) glDeleteTextures(1, &image.texture);
        if (image.framebuffer) glDeleteFramebuffers(1, &image.framebuffer);
        image = {};
    };
    release(target);
    release(resolved);
    for (int i = 0; i < kSealedImages; ++i) {
        release(sealed[i]);
        sealed_used[i] = 0;
    }
    for (int i = 0; i < kSealedMsaaImages; ++i) {
        if (sealed_ms[i].texture) glDeleteTextures(1, &sealed_ms[i].texture);
        if (sealed_ms[i].framebuffer) glDeleteFramebuffers(1, &sealed_ms[i].framebuffer);
        sealed_ms[i] = {};
        sealed_ms_used[i] = 0;
    }
    sealed_ms_clock = 0;
    samples_cache = {};
    vao = program = seal_program = seal_ms_program = copy_ms_program = seal_ms_sample_program = copy_ms_sample_program =
        copy_program = depth = 0;
}
} // namespace N64c
