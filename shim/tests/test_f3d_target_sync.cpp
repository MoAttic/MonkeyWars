// SPDX-License-Identifier: GPL-3.0-or-later
// The render-target sync backend forwards the interpreter's calls and adds nothing between them: no synchronisation at a
// target switch or a copy. The call order is recorded from the task that hung the port on the second menu screen of the
// PORT-PLAY-MATCH movie (Return at screen 1): two cleared targets, the 160-draw pass into the game framebuffer, then the
// window. The world pass composites the union of its draws' scissors.
#include "../fast3d/f3d_target_sync.h"
#include "../fast3d/f3d_native_raster.h"
#include "../fast3d/f3d_widescreen.h"
#include "fast/interpreter.h"
#include "f3d_marker_calls.h"
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); } } while (0)

// Records the calls the interpreter makes; everything else is outside this test's concern.
struct Recorder final : Fast::GfxRenderingAPI {
    std::vector<std::string>* log;
    int next_fb = 7;
    N64c::F3dWorldRect viewport{}, scissor{};
    explicit Recorder(std::vector<std::string>* l) : log(l) {}
    const char* GetName() override { return "recorder"; }
    int GetMaxTextureSize() override { return 0; }
    Fast::GfxClipParameters GetClipParameters() override { return {}; }
    void UnloadShader(Fast::ShaderProgram*) override {}
    void LoadShader(Fast::ShaderProgram*) override {}
    void ClearShaderCache() override {}
    Fast::ShaderProgram* CreateAndLoadNewShader(uint64_t, uint64_t) override { return nullptr; }
    Fast::ShaderProgram* LookupShader(uint64_t, uint64_t) override { return nullptr; }
    void ShaderGetInfo(Fast::ShaderProgram*, uint8_t* inputs, bool textures[2]) override
    {
        *inputs = 0;
        textures[0] = textures[1] = false;
    }
    uint32_t NewTexture() override { return 0; }
    void SelectTexture(int, uint32_t) override {}
    void UploadTexture(const uint8_t*, uint32_t, uint32_t) override {}
    void SetSamplerParameters(int, bool, uint32_t, uint32_t) override {}
    void SetDepthTestAndMask(bool, bool) override {}
    void SetZmodeDecal(bool) override {}
    void SetViewport(int x, int y, int w, int h) override { viewport = {x, y, w, h}; }
    void SetScissor(int x, int y, int w, int h) override { scissor = {x, y, w, h}; }
    void SetUseAlpha(bool) override {}
    void DrawTriangles(float[], size_t, size_t) override { log->push_back("draw"); }
    void Init() override {}
    void OnResize() override {}
    void StartFrame() override {}
    void EndFrame() override {}
    void FinishRender() override {}
    int CreateFramebuffer() override { return next_fb++; }
    void UpdateFramebufferParameters(int id, uint32_t w, uint32_t h, uint32_t samples, bool, bool, bool, bool) override
    {
        log->push_back("size " + std::to_string(id) + " " + std::to_string(w) + "x" + std::to_string(h) +
                       " " + std::to_string(samples));
    }
    void StartDrawToFramebuffer(int id, float) override { log->push_back("target " + std::to_string(id)); }
    void CopyFramebuffer(int, int, int, int, int, int, int, int, int, int, bool filtered) override
    {
        log->push_back(filtered ? "copy filtered" : "copy");
    }
    void ClearFramebuffer(bool, bool) override { log->push_back("clear"); }
    void ClearDepthRegion(int, int, int, int) override
    {
        if (log) log->push_back("clear depth region");
    }
    void ReadFramebufferToCPU(int, uint32_t, uint32_t, uint16_t*) override {}
    void ResolveMSAAColorBuffer(int d, int s) override
    {
        log->push_back("resolve " + std::to_string(s) + " to " + std::to_string(d));
    }
    std::unordered_map<std::pair<float, float>, uint16_t, Fast::hash_pair_ff>
    GetPixelDepth(int, const std::set<std::pair<float, float>>&) override { return {}; }
    // Each image's colour and depth texture names are its id plus 100 and plus 200, so a call shows whose it read.
    void* GetFramebufferTextureId(int id) override { return (void*)(uintptr_t)(100 + id); }
    void* GetFramebufferDepthTextureId(int id) override { return (void*)(uintptr_t)(200 + id); }
    void SelectTextureFb(int) override {}
    void DeleteTexture(uint32_t) override {}
    void SetTextureFilter(Fast::FilteringMode) override {}
    Fast::FilteringMode GetTextureFilter() override { return {}; }
    void SetSrgbMode() override {}
    ImTextureID GetTextureById(int) override { return {}; }
    void SetCurrentPrimDepth(float) override {}
};

struct WorldRecorder final : N64c::F3dWorldPass {
    std::vector<std::string>* log;
    bool drawable = true;
    N64c::F3dWorldRect clip{};
    explicit WorldRecorder(std::vector<std::string>* log) : log(log) {}
    bool Begin(uint32_t w, uint32_t h, bool area) override
    {
        log->push_back("world " + std::to_string(w) + "x" + std::to_string(h) + (area ? " area" : ""));
        return drawable;
    }
    void Bind() const override { log->push_back("bind world"); }
    void End(int w, int h, N64c::F3dWorldRect clip, bool area) override
    {
        CHECK(w == 800);
        CHECK(h == 600);
        this->clip = clip;
        log->push_back(area ? "composite area" : "composite");
    }
    void SealBeforeClear(int w, int h, N64c::F3dWorldRect clip) override
    {
        log->push_back("seal world before clear " + std::to_string(w) + "x" + std::to_string(h) + " clip " +
                       std::to_string(clip.x) + "," + std::to_string(clip.y) + " " + std::to_string(clip.width) + "x" +
                       std::to_string(clip.height));
    }
    void SealInPlace(const N64c::F3dWorldSurface& surface, N64c::F3dWorldRect clip) override
    {
        this->clip = clip;
        log->push_back("seal "+ std::to_string(surface.width) + "x" + std::to_string(surface.height) + " color " +
                       std::to_string(surface.color) + " depth " + std::to_string(surface.depth) +
                       (surface.samples > 1 ? " msaa " + std::to_string(surface.samples) : ""));
    }
    uint32_t saved = 0;
    uint32_t SaveSealed(const N64c::F3dWorldSurface&, N64c::F3dWorldRect region) override
    {
        log->push_back("save " + std::to_string(region.width) + "x" + std::to_string(region.height));
        return ++saved;
    }
    void RestoreSealed(uint32_t handle, N64c::F3dWorldRect region) override
    {
        log->push_back("restore " + std::to_string(handle) + " " + std::to_string(region.width) + "x" +
                       std::to_string(region.height));
    }
    void DropSealed(uint32_t handle) override { log->push_back("drop " + std::to_string(handle)); }
};

static int count_calls(const std::vector<std::string>& log, const char* prefix)
{
    int found = 0;
    for (const std::string& call : log)
        if (call.rfind(prefix, 0) == 0) ++found;
    return found;
}

// A range that draws what it drew the frame before is not sealed again: the colour its seal kept goes back in. The seal
// is kept once the range has repeated three tasks in a row, a range that changes is sealed as ever, and a kept seal goes
// when its range is not drawn, or when a texture is put on the GPU.
static void a_repeated_range_restores_its_kept_seal(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    N64c::F3dTargetSync sync(inner);
    // The game draws into two colour images in turn: a repeated range is the same range on either.
    sync.TrackColorSurface(3, 1280, 800);
    sync.TrackColorSurface(5, 1280, 800);
    sync.SetViewport(0, 0, 1280, 800);
    sync.ConfigureWorldPass(&world, 3, 100, false);
    float vertices[84] = {};
    const float xs[6] = {-1, 1, 1, -1, 1, -1}, ys[6] = {-0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f};
    for (int i = 0; i < 6; ++i) {
        vertices[i * 14 + 0] = xs[i];
        vertices[i * 14 + 1] = ys[i];
        vertices[i * 14 + 3] = 2.0f;
    }
    int turn = 0;
    const auto task = [&]() {
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(turn++ % 2 ? 5 : 3, 1);
        sync.SetScissor(0, 0, 1280, 800);
        sync.DrawTriangles(vertices, 84, 2);
        sync.EndWorld();
        sync.EndTask();
    };
    task();
    task();
    CHECK(count_calls(log, "seal") == 2 && count_calls(log, "save") == 0);
    task();
    CHECK(count_calls(log, "seal") == 3 && count_calls(log, "save 674x234") == 1);
    task();
    task();
    CHECK(count_calls(log, "seal") == 3 && count_calls(log, "restore 1 674x234") == 2);
    CHECK(sync.TakeCounts().seal_hits == 2);

    // A range that changes is sealed on its own, and the kept seal of the one that is gone is dropped.
    vertices[0] += 0.25f;
    task();
    CHECK(count_calls(log, "seal") == 4 && count_calls(log, "drop 1") == 1);

    // A texture put on the GPU drops what is kept.
    vertices[0] -= 0.25f;
    task();
    task();
    task();
    task();
    const int kept = count_calls(log, "restore");
    CHECK(kept >= 1);
    const uint8_t texels[4] = {};
    sync.UploadTexture(texels, 1, 1);
    CHECK(count_calls(log, "drop") >= 2);
    task();
    CHECK(count_calls(log, "restore") == kept);

    // With the cache off every range is sealed every task.
    log.clear();
    sync.SetSealCache(false);
    task();
    task();
    task();
    task();
    CHECK(count_calls(log, "seal") == 4 && count_calls(log, "save") == 0 && count_calls(log, "restore") == 0);
    inner.log = nullptr;
}

// The pause menu's world cycles through a few pictures of one texture, one per task, so a range comes back after as many
// tasks as there are pictures. Its seal is kept on its third sighting and goes back in every task from then on, with
// nothing sealed again. A range that never comes back is never kept, and a kept seal goes once its range stays away
// longer than the longest gap it kept.
static void a_range_that_cycles_through_pictures_keeps_one_seal_per_picture(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 1280, 800);
    sync.SetViewport(0, 0, 1280, 800);
    sync.ConfigureWorldPass(&world, 3, 100, false);
    float vertices[84] = {};
    const float xs[6] = {-1, 1, 1, -1, 1, -1}, ys[6] = {-0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f};
    for (int i = 0; i < 6; ++i) {
        vertices[i * 14 + 0] = xs[i];
        vertices[i * 14 + 1] = ys[i];
        vertices[i * 14 + 3] = 2.0f;
    }
    const auto task = [&](uint32_t picture) {
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(3, 1);
        sync.SelectTexture(0, picture);
        sync.SetScissor(0, 0, 1280, 800);
        sync.DrawTriangles(vertices, 84, 2);
        sync.EndWorld();
        sync.EndTask();
    };
    const uint32_t pictures[4] = {409, 429, 430, 431};
    // Three rounds of four pictures: every picture is sealed each time it comes, and the third sighting is kept.
    // The 4 pictures' seals are held for 4 tasks each.
    for (int i = 0; i < 12; ++i) task(pictures[i % 4]);
    CHECK(count_calls(log, "seal") == 12 && count_calls(log, "save") == 4);
    // From the fourth round on every task restores and nothing is sealed.
    for (int i = 12; i < 24; ++i) task(pictures[i % 4]);
    CHECK(count_calls(log, "seal") == 12 && count_calls(log, "restore") == 12);
    CHECK(sync.TakeCounts().seal_hits == 12);
    // A picture that stays away longer than the gap it kept is released, the others stay.
    task(pictures[0]);
    task(pictures[1]);
    task(pictures[2]);
    task(pictures[0]);
    task(pictures[0]);
    CHECK(count_calls(log, "drop") >= 1);
    // A range that never comes back is never kept.
    log.clear();
    sync.SetSealCache(false);
    sync.SetSealCache(true);
    for (uint32_t i = 0; i < 40; ++i) task(2000 + i);
    CHECK(count_calls(log, "save") == 0 && count_calls(log, "restore") == 0);
    // A range that comes back at gaps that differ is kept on its third sighting, and held as long as its longest gap.
    uint32_t next = 3000;
    const auto away = [&](int tasks) {
        for (int i = 0; i < tasks; ++i) task(next++);
    };
    task(7);
    away(2);
    task(7);
    away(5);
    task(7);
    CHECK(count_calls(log, "save") == 1);
    away(4);
    task(7);
    CHECK(count_calls(log, "restore") == 1);
    away(6);
    task(7);
    CHECK(count_calls(log, "restore") == 1 && count_calls(log, "save") == 2);
    inner.log = nullptr;
}

// The counts a boot log line reports: every draw, its triangles, the draws made while the menu font span is open, and
// the draws of two triangles or fewer. Taking them clears them.
static void draw_counts_name_triangles_font_and_small_draws()
{
    std::vector<std::string> log;
    Recorder inner(&log);
    float vertices[84] = {};
    N64c::F3dTargetSync sync(inner);
    sync.DrawTriangles(vertices, 84, 2);
    N64c::g_menu_font = true;
    sync.DrawTriangles(vertices, 84, 2);
    sync.DrawTriangles(vertices, 84, 40);
    N64c::g_menu_font = false;
    const auto counts = sync.TakeCounts();
    CHECK(counts.draws == 3 && counts.tris == 44 && counts.font == 2 && counts.small == 2);
    CHECK(sync.TakeCounts().draws == 0);
    // Each draw is counted under what changed since the draw before it.
    sync.SelectTexture(0, 1);
    sync.SetScissor(0, 0, 8, 8);
    sync.DrawTriangles(vertices, 84, 2);
    sync.DrawTriangles(vertices, 84, 2);
    sync.SetUseAlpha(true);
    sync.DrawTriangles(vertices, 84, 2);
    const auto why = sync.TakeCounts();
    CHECK(why.draws == 3 && why.by_texture == 1 && why.by_scissor == 1 && why.by_state == 1 && why.by_none == 1);
    CHECK(why.by_shader == 0 && why.by_viewport == 0);
    // The textures the draws used: two selects of one id and one of another are two distinct textures, and each upload
    // and its texels are counted.
    const uint8_t texels[16] = {};
    sync.SelectTexture(0, 7);
    sync.SelectTexture(1, 7);
    sync.SelectTexture(0, 9);
    sync.UploadTexture(texels, 2, 2);
    sync.UploadTexture(texels, 4, 4);
    const auto used = sync.TakeCounts();
    CHECK(used.distinct == 2 && used.uploads == 2 && used.upload_texels == 20);
    CHECK(sync.TakeCounts().distinct == 0);
    // The scissor pixels add up per draw, so two draws under a 10 by 20 scissor ask for 400 pixels.
    sync.SetScissor(0, 0, 10, 20);
    sync.DrawTriangles(vertices, 84, 2);
    sync.DrawTriangles(vertices, 84, 2);
    CHECK(sync.TakeCounts().scissor_pixels == 400);
    // A depth region clear is timed as its own pass when the sync backend has a pass timer.
    N64c::F3dPassTimer timer;
    sync.SetPassTimer(&timer);
    sync.ClearDepthRegion(0, 0, 4, 4);
    sync.SetPassTimer(nullptr);
    sync.ClearDepthRegion(0, 0, 4, 4);
    CHECK(timer.Take().count[(int)N64c::F3dPass::DepthClear] == 1);
}

// A range drawn in place is sealed over the pixels its triangles reach, not over the whole scissor they were drawn
// under: a small view in a full screen scissor costs a small seal. A draw whose vertices cannot be bounded keeps the
// whole scissor, and a draw whose triangles lie outside the scissor seals nothing.
static void seal_covers_what_the_triangles_reach(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 1280, 800);
    sync.SetViewport(0, 0, 1280, 800);
    sync.ConfigureWorldPass(&world, 3, 100, false);
    // Six vertices of 14 floats, clip positions spanning x -0.5 to 0.5 and y -0.25 to 0.25 at w 2.
    float vertices[84] = {};
    const float xs[6] = {-1, 1, 1, -1, 1, -1}, ys[6] = {-0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f};
    for (int i = 0; i < 6; ++i) {
        vertices[i * 14 + 0] = xs[i];
        vertices[i * 14 + 1] = ys[i];
        vertices[i * 14 + 3] = 2.0f;
    }
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.SetScissor(0, 0, 1280, 800);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    // x 320 to 960 and y 300 to 500, each side grown by the widest seal reach and a pixel.
    CHECK(world.clip.x == 303 && world.clip.y == 283 && world.clip.width == 674 && world.clip.height == 234);
    CHECK(sync.TakeCounts().seal_pixels == 674u * 234u);

    // A second draw in the range grows the sealed area to the union of both boxes.
    for (int i = 0; i < 6; ++i) vertices[i * 14 + 0] += 1.0f;
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.DrawTriangles(vertices, 84, 2);
    for (int i = 0; i < 6; ++i) vertices[i * 14 + 0] -= 2.0f;
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    CHECK(world.clip.x == 0 && world.clip.width == 1280 - 0 && world.clip.y == 283 && world.clip.height == 234);

    // A vertex behind the eye leaves the whole scissor, as does a buffer of no whole vertices.
    vertices[3] = -1.0f;
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    CHECK(world.clip.x == 0 && world.clip.y == 0 && world.clip.width == 1280 && world.clip.height == 800);
    log.clear();
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.DrawTriangles(vertices, 83, 2);
    sync.EndWorld();
    CHECK(world.clip.width == 1280 && world.clip.height == 800);

    // Triangles wholly outside the scissor leave nothing to seal.
    for (int i = 0; i < 6; ++i) {
        vertices[i * 14 + 0] = xs[i];
        vertices[i * 14 + 3] = 2.0f;
    }
    sync.SetScissor(1000, 0, 280, 800);
    log.clear();
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.SetScissor(0, 0, 100, 800);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    for (const std::string& call : log) CHECK(call.rfind("seal", 0) != 0);
    inner.log = nullptr;
}

// The VM's case: the default render scale of 100 never redirects the world, and before the in-place seal no seal ran on
// any frame. Each range is sealed on the surface it drew into, over the union of its draws' scissors, live and under the
// pause menu that draws after the range closes. The seal reads the surface's own colour and depth textures in place.
// A multisampled frame, a range over two surfaces and an untracked surface are left alone.
static void native_scale_world_is_sealed_in_place(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    float vertices[84] = {};
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 1280, 800);
    sync.TrackColorSurface(5, 320, 240);
    sync.SetViewport(0, 0, 1280, 800);

    sync.ConfigureWorldPass(&world, 3, 100, false);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    CHECK(!sync.WorldBound());
    sync.SetScissor(0, 0, 1280, 800);
    sync.DrawTriangles(vertices, 84, 2);
    sync.SetScissor(10, 20, 30, 40);
    sync.DrawTriangles(vertices, 84, 2);
    const auto live = sync.EndWorld();
    // The pause menu draws over the sealed view.
    sync.SetScissor(100, 100, 200, 100);
    sync.DrawTriangles(vertices, 84, 2);
    CHECK(live.id == -1);
    CHECK(world.clip.x == 0 && world.clip.y == 0 && world.clip.width == 1280 && world.clip.height == 800);
    const std::vector<std::string> sealed = {"target 3", "draw", "draw", "seal 1280x800 color 103 depth 203", "draw"};
    CHECK(log == sealed);
    CHECK(inner.scissor.x == 100 && inner.scissor.width == 200);

    // The cartridge clears the depth of a full view before it draws the weapon: the world is sealed before that clear, and
    // the weapon is a range of its own, sealed over what it drew.
    log.clear();
    sync.ConfigureWorldPass(&world, 3, 100, false);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.SetScissor(0, 0, 1280, 800);
    sync.DrawTriangles(vertices, 84, 2);
    sync.ClearFramebuffer(false, true);
    sync.SetScissor(10, 20, 30, 40);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    const std::vector<std::string> weapon = {"target 3", "draw", "seal 1280x800 color 103 depth 203", "clear", "draw",
                                             "seal 1280x800 color 103 depth 203"};
    CHECK(log == weapon);

    // A scaled pass the world target refuses is sealed in place too.
    log.clear();
    world.drawable = false;
    sync.ConfigureWorldPass(&world, 3, 200, true);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.SetScissor(4, 8, 400, 300);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    world.drawable = true;
    const std::vector<std::string> refused = {"target 3", "world 2560x1600 area", "draw", "seal 1280x800 color 103 depth 203"};
    CHECK(log == refused);
    CHECK(world.clip.x == 4 && world.clip.width == 400);

    // A range with no draw, one over two surfaces, and one on a surface the sync does not track: nothing to seal.
    log.clear();
    sync.ConfigureWorldPass(&world, -1, 100, false);
    sync.BeginWorld();
    sync.EndWorld();
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.StartDrawToFramebuffer(5, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(9, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    for (const std::string& call : log) CHECK(call.rfind("seal", 0) != 0);

    // Under MSAA the multisampled companion surface is sealed per sample before resolve.
    log.clear();
    const int msaa_fb = inner.next_fb;
    sync.SetColorSamples(4);
    sync.ConfigureWorldPass(&world, -1, 100, false);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.SetScissor(12, 16, 600, 400);
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    sync.CopyFramebuffer(0, 3, 0, 0, 1280, 800, 0, 0, 1280, 800);
    const std::string msaa_id = std::to_string(msaa_fb);
    const std::vector<std::string> msaa_sealed = {
        "size " + msaa_id + " 1280x800 4", "target " + msaa_id, "clear", "draw",
        "seal 1280x800 color " + std::to_string(100 + msaa_fb) + " depth " + std::to_string(200 + msaa_fb) + " msaa 4",
        "resolve " + msaa_id + " to 3", "copy"};
    CHECK(log == msaa_sealed);
    CHECK(world.clip.x == 12 && world.clip.y == 16 && world.clip.width == 600 && world.clip.height == 400);

    // When the MSAA companion is incomplete, drawing falls back to single-sampled 3 and seals 3 in place.
    log.clear();
    const int incomplete_fb = inner.next_fb;
    N64c::F3dTargetSync fallback_sync(inner, {}, [] { return false; });
    fallback_sync.TrackColorSurface(3, 1280, 800);
    fallback_sync.SetColorSamples(8);
    fallback_sync.ConfigureWorldPass(&world, -1, 100, false);
    fallback_sync.BeginWorld();
    fallback_sync.StartDrawToFramebuffer(3, 1);
    fallback_sync.SetScissor(0, 0, 1280, 800);
    fallback_sync.DrawTriangles(vertices, 84, 2);
    fallback_sync.EndWorld();
    const std::vector<std::string> msaa_fallback_sealed = {
        "size " + std::to_string(incomplete_fb) + " 1280x800 8", "target 3", "draw",
        "seal 1280x800 color 103 depth 203"};
    CHECK(log == msaa_fallback_sealed);
}

// Split screen views (2-view and 4-view) run back-to-back BeginWorld/EndWorld ranges on the same game surface with
// redirect=false (keeping the dedicated world target for single view). Each view seals in place over its own scissor
// clip only; ClearDepthRegion and intervening HUD/border draws never widen or cross-contaminate another view's clip.
static void split_screen_views_seal_in_place_per_clip(Recorder& inner)
{
    struct ClipWorldRecorder final : N64c::F3dWorldPass {
        std::vector<N64c::F3dWorldRect> seal_clips;
        int world_begins = 0;
        bool Begin(uint32_t, uint32_t, bool) override
        {
            ++world_begins;
            return true;
        }
        void Bind() const override {}
        void End(int, int, N64c::F3dWorldRect, bool) override {}
        void SealInPlace(const N64c::F3dWorldSurface& surface, N64c::F3dWorldRect clip) override
        {
            CHECK(surface.width == 1280 && surface.height == 720);
            CHECK(surface.color == 103 && surface.depth == 203);
            seal_clips.push_back(clip);
        }
    };
    std::vector<std::string> log;
    inner.log = &log;
    ClipWorldRecorder world;
    float vertices[84] = {};
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 1280, 720);
    sync.StartDrawToFramebuffer(3, 1);

    const auto run_views = [&](const std::vector<N64c::F3dWorldRect>& clips, int scale) {
        world.seal_clips.clear();
        world.world_begins = 0;
        sync.ConfigureWorldPass(&world, -1, scale, false);
        for (const auto& c : clips) {
            sync.BeginWorld();
            sync.SetViewport(c.x, c.y, c.width, c.height);
            sync.SetScissor(c.x, c.y, c.width, c.height);
            sync.ClearDepthRegion(c.x, c.y, c.width, c.height);
            sync.StartDrawToFramebuffer(3, 1);
            CHECK(!sync.WorldBound());
            sync.DrawTriangles(vertices, 84, 2);
            const auto res = sync.EndWorld();
            CHECK(res.id == -1);
            // Overlay / border draw outside the world range must not affect any view's seal clip.
            sync.SetScissor(0, 0, 1280, 720);
            sync.DrawTriangles(vertices, 84, 2);
        }
        CHECK(world.world_begins == 0);
        CHECK(world.seal_clips.size() == clips.size());
        for (size_t i = 0; i < clips.size() && i < world.seal_clips.size(); ++i) {
            CHECK(world.seal_clips[i].x == clips[i].x && world.seal_clips[i].y == clips[i].y &&
                  world.seal_clips[i].width == clips[i].width && world.seal_clips[i].height == clips[i].height);
        }
    };

    const std::vector<N64c::F3dWorldRect> two_views = {{0, 0, 640, 720}, {640, 0, 640, 720}};
    const std::vector<N64c::F3dWorldRect> four_views = {
        {0, 0, 640, 360}, {640, 0, 640, 360}, {0, 360, 640, 360}, {640, 360, 640, 360}};
    run_views(two_views, 100);
    run_views(two_views, 200);
    run_views(four_views, 100);
    run_views(four_views, 50);
    inner.log = nullptr;
}

// A split screen view clears the depth of its own region before the weapon (ClearDepthRegion), and a region clear takes
// the depth of the world as a whole clear does. The world of the view is sealed before that clear, so the seal reads the
// depth the walls were drawn with, and the weapon is a range of its own sealed after it. At every layout and scale.
static void split_screen_world_is_sealed_before_a_region_depth_clear(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    float vertices[84] = {};
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 1280, 720);
    sync.StartDrawToFramebuffer(3, 1);
    const std::vector<N64c::F3dWorldRect> views = {{0, 0, 640, 360}, {640, 0, 640, 360}, {0, 360, 640, 360},
                                                   {640, 360, 640, 360}};
    for (const int scale : {100, 200}) {
        for (const auto& view : views) {
            log.clear();
            sync.ConfigureWorldPass(&world, -1, scale, false);
            sync.BeginWorld();
            sync.SetViewport(view.x, view.y, view.width, view.height);
            sync.SetScissor(view.x, view.y, view.width, view.height);
            sync.ClearDepthRegion(view.x, view.y, view.width, view.height); // the view's own clear: nothing drawn yet
            sync.StartDrawToFramebuffer(3, 1);
            sync.DrawTriangles(vertices, 84, 2);                            // the world
            sync.ClearDepthRegion(view.x, view.y, view.width, view.height); // the weapon's clear
            sync.DrawTriangles(vertices, 84, 2);                            // the weapon
            sync.EndWorld();
            const std::string seal = "seal 1280x720 color 103 depth 203";
            CHECK((log == std::vector<std::string>{"clear depth region", "target 3", "draw", seal, "clear depth region",
                                                   "draw", seal}));
        }
    }
    inner.log = nullptr;
}

// A view drawn in the world target (a render scale other than 100, a single view or a split screen view) holds its depth
// in that target, and the composite seals it from what the clear leaves. The world target seals itself before the clear
// of a region (the weapon's, or the view's own once something is drawn), once for each clear that follows a draw, and
// a clear before anything is drawn asks for nothing. At every render scale.
static void world_target_is_sealed_before_a_region_depth_clear(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    float vertices[84] = {};
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 800, 600);
    const auto seal_calls = [&] { return count_calls(log, "seal world before clear"); };
    for (const int scale : {150, 200, 400}) {
        log.clear();
        sync.ConfigureWorldPass(&world, 3, scale, true);
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(3, 1);
        CHECK(sync.WorldBound());
        sync.SetViewport(0, 0, 400, 300);
        sync.SetScissor(0, 0, 400, 300);
        sync.ClearDepthRegion(0, 0, 400, 300); // the view's own clear: nothing is drawn yet
        CHECK(seal_calls() == 0);
        sync.DrawTriangles(vertices, 84, 2);   // the walls
        sync.ClearDepthRegion(0, 0, 400, 300); // the weapon's clear
        CHECK(seal_calls() == 1);
        sync.DrawTriangles(vertices, 84, 2);   // the weapon
        sync.EndWorld();
        size_t seal_at = 0, clear_at = 0, last_clear = 0;
        for (size_t i = 0; i < log.size(); ++i) {
            if (log[i].rfind("seal world before clear 800x600", 0) == 0) seal_at = i;
            if (log[i] == "clear depth region") {
                if (!clear_at) clear_at = i;
                last_clear = i;
            }
        }
        CHECK(seal_at > 0 && seal_at + 2 == last_clear);   // the seal and the world's bind come right before the clear
        CHECK(log[seal_at + 1] == "bind world");
        CHECK(clear_at < seal_at);                           // after the first clear, which drew nothing yet
        CHECK(log.back() == "composite area");
    }
    inner.log = nullptr;
}

// A clear seals only what it can take: a range with nothing drawn since the last seal before a clear is not sealed
// again, and a range whose pixels, with the reach of the seal around them, lie outside the cleared region waits for
// the clear that does reach it. In the world target and in place, and a clear that reaches the range still seals it.
static void a_clear_seals_only_what_it_reaches(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    float vertices[84] = {};
    {
        WorldRecorder world(&log);
        N64c::F3dTargetSync sync(inner);
        sync.TrackColorSurface(3, 800, 600);
        const auto seal_calls = [&] { return count_calls(log, "seal world before clear"); };
        sync.ConfigureWorldPass(&world, 3, 200, true);
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(3, 1);
        sync.SetViewport(0, 0, 200, 200);
        sync.SetScissor(0, 0, 200, 200);
        sync.DrawTriangles(vertices, 84, 2);
        sync.ClearDepthRegion(600, 400, 100, 100); // far from the range and its reach: nothing to take
        CHECK(seal_calls() == 0);
        sync.ClearDepthRegion(100, 100, 50, 50);   // inside the range
        CHECK(seal_calls() == 1);
        sync.ClearDepthRegion(100, 100, 50, 50);   // nothing drawn since that seal
        sync.ClearDepthRegion(0, 0, 800, 600);
        CHECK(seal_calls() == 1);
        sync.DrawTriangles(vertices, 84, 2);       // drawn again: the next clear that reaches it seals once more
        sync.ClearDepthRegion(0, 0, 800, 600);
        CHECK(seal_calls() == 2);
        sync.EndWorld();
    }
    log.clear();
    {
        WorldRecorder world(&log);
        N64c::F3dTargetSync sync(inner);
        sync.TrackColorSurface(3, 1280, 720);
        sync.StartDrawToFramebuffer(3, 1);
        const auto seals = [&] { return count_calls(log, "seal 1280x720"); };
        sync.ConfigureWorldPass(&world, -1, 100, false);
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(3, 1);
        sync.SetViewport(0, 0, 400, 300);
        sync.SetScissor(0, 0, 400, 300);
        sync.DrawTriangles(vertices, 84, 2);
        sync.ClearDepthRegion(800, 400, 200, 200); // another view's region: the range keeps its depth
        CHECK(seals() == 0);
        sync.ClearDepthRegion(0, 0, 400, 300);     // the range's own region
        CHECK(seals() == 1);
        sync.EndWorld();
        CHECK(seals() == 1);
    }
    inner.log = nullptr;
}

static void hud_rectangles_reach_the_vertex_buffer(Recorder& renderer)
{
    Fast::Interpreter gfx;
    gfx.mRapi = &renderer;
    gfx.mCurDimensions.width = 1920;
    gfx.mCurDimensions.height = 1080;
    gfx.mFrameBuffers.emplace(1, Fast::FBInfo{480, 360, 1920, 1080, 480, 360, true, false});
    gfx.mActiveFrameBuffer = gfx.mFrameBuffers.find(1);
    gfx.mFbActive = true;
    gfx.mRdp->scissor = {240, 0, 1440, 1080};

    // Sample the health and frag-counter spans in pause2 at poll 9250, in 480x360 coordinates. The health counter is
    // placed from the view's left edge and the frag counter from its right edge: each declares that anchor.
    struct Hud {
        int first, second;
        unsigned anchor;
    };
    for (const auto& span : {Hud{40, 89, N64c::WideLeft}, Hud{395, 447, N64c::WideRight}}) {
        N64c::g_wide_hud_anchor = N64c::WideNone;
        gfx.GfxDrawRectangle(span.first * 4, 40, span.second * 4, 84);
        CHECK(gfx.mBufVboLen == 60); // two triangles, ten floats per vertex (pos4 + dynPos3 + dynNrm3)
        const std::vector<float> centered(gfx.mBufVbo, gfx.mBufVbo + gfx.mBufVboLen);
        gfx.Flush();

        N64c::g_wide_hud_anchor = span.anchor;
        gfx.GfxDrawRectangle(span.first * 4, 40, span.second * 4, 84);
        N64c::g_wide_hud_anchor = N64c::WideNone;
        const float clip_shift = span.anchor == N64c::WideLeft ? -0.25f : 0.25f; // 240 of 1920 target pixels
        bool uploaded_shift = gfx.mBufVboLen == centered.size();
        for (size_t i = 0; i < gfx.mBufVboLen && i < centered.size(); ++i) {
            const float expected = centered[i] + (i % 10 == 0 ? clip_shift : 0.0f);
            uploaded_shift &= std::fabs(gfx.mBufVbo[i] - expected) < 0.0001f;
        }
        CHECK(uploaded_shift);
        gfx.Flush();
    }
}

static void hud_texrect_before_anchor_end_skips_native_preset21(Recorder& renderer)
{
    struct StubPreset21Source final : N64c::Preset21RasterSource {
        unsigned reads = 0;
        std::vector<N64c::RdpCombinerSample> src;
        std::vector<N64c::RdpMemorySample> dst, heads;
        bool Read(const N64c::Preset21Draw& draw, N64c::Preset21Packet& packet) override
        {
            ++reads;
            const auto bounds = N64c::Preset21WriteBounds(draw);
            const unsigned w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
            if (!w || !h) return false;
            src.assign(w * h, {{255, 255, 255}, 128});
            dst.assign(w * h, {0x0001, 3});
            heads.assign(h, {0x0001, 3});
            packet = {bounds, false, src, dst, heads};
            return true;
        }
    };
    StubPreset21Source source;
    unsigned presents = 0;
    auto present = [](void* ctx, const N64c::Preset21Packet&, std::span<const uint16_t>,
                      const N64c::RasterViewport&) -> bool {
        ++(*static_cast<unsigned*>(ctx));
        return true;
    };
    N64c::Preset21RasterPass pass{N64c::kPreset21Request, source, &presents, present, {}};

    Fast::Interpreter gfx;
    gfx.mRapi = &renderer;
    gfx.mCurDimensions.width = 1920;
    gfx.mCurDimensions.height = 1080;
    gfx.mFrameBuffers.emplace(1, Fast::FBInfo{480, 360, 1920, 1080, 480, 360, true, false});
    gfx.mActiveFrameBuffer = gfx.mFrameBuffers.find(1);
    gfx.mFbActive = true;
    gfx.mRdp->scissor = {240, 0, 1440, 1080};
    gfx.mRdp->native_scissor[0] = 0;
    gfx.mRdp->native_scissor[1] = 0;
    gfx.mRdp->native_scissor[2] = 480 * 4;
    gfx.mRdp->native_scissor[3] = 360 * 4;
    gfx.mRdp->native_scissor_valid = true;
    gfx.mRdp->native_rgba16 = true;
    gfx.mRdp->color_image_address = reinterpret_cast<void*>(0x10000);
    gfx.mRdp->z_buf_address = reinterpret_cast<void*>(0x20000);
    gfx.mRdp->other_mode_h = 0x102c10;
    gfx.mRdp->other_mode_l = 0x00504240;
    gfx.mRdp->combine_mode = N64c::kPreset21Combine;
    gfx.mRdp->env_color = {255, 255, 255, 128};
    gfx.mRdp->prim_color = {200, 200, 200, 255};

    // Integer-aligned final HUD glyph before n64c_f3d_hud_end (top-right FPS "S", placed from the right edge).
    const int32_t ulx = 424 * 4, uly = 18 * 4, lrx = 440 * 4, lry = 26 * 4;
    N64c::g_wide_hud_anchor = N64c::WideNone;
    // The interpreter's idle context asks for no shadow replay.
    gfx.GfxDpTextureRectangle(ulx, uly, lrx, lry, 0, 0, 0, 1 << 10, 1 << 10, false);
    CHECK(gfx.mBufVboLen == 60);
    const std::vector<float> centered(gfx.mBufVbo, gfx.mBufVbo + gfx.mBufVboLen);
    gfx.Flush();

    // A task whose request names another state is not replayed in preset 21's.
    N64c::Preset21RasterPass other{N64c::ShadowRequest{{0x20001u, 0xc00u, 0x111111u, 0x222222u}, 1}, source, &presents,
                                   present, {}};
    N64c::DrawContext other_draw;
    other_draw.shadow = &other;
    gfx.mN64cDraw = &other_draw;
    gfx.GfxDpTextureRectangle(ulx, uly, lrx, lry, 0, 0, 0, 1 << 10, 1 << 10, false);
    CHECK(source.reads == 0 && presents == 0);
    gfx.Flush();

    N64c::DrawContext draw;
    draw.shadow = &pass;
    gfx.mN64cDraw = &draw;

    // Inside a right anchored HUD span right before n64c_f3d_hud_end, the G_TEXRECT must bypass
    // preset21_pass and reach Fast3D with the +240px (+0.25 clip) widescreen shift.
    N64c::g_wide_hud_anchor = N64c::WideRight;
    gfx.GfxDpTextureRectangle(ulx, uly, lrx, lry, 0, 0, 0, 1 << 10, 1 << 10, false);
    N64c::g_wide_hud_anchor = N64c::WideNone;
    CHECK(source.reads == 0);
    CHECK(presents == 0);
    CHECK(gfx.mBufVboLen == centered.size());
    bool shifted = gfx.mBufVboLen == centered.size();
    for (size_t i = 0; i < gfx.mBufVboLen && i < centered.size(); ++i) {
        const float expected = centered[i] + (i % 10 == 0 ? 0.25f : 0.0f);
        shifted &= std::fabs(gfx.mBufVbo[i] - expected) < 0.0001f;
    }
    CHECK(shifted);
    CHECK(renderer.scissor.x == 240 && renderer.scissor.width == 1680);
    gfx.Flush();

    // Outside the HUD anchor (unanchored Preset 21 transition), preset21_pass still runs.
    gfx.GfxDpTextureRectangle(ulx, uly, lrx, lry, 0, 0, 0, 1 << 10, 1 << 10, false);
    CHECK(source.reads == 1);
    CHECK(presents == 1);
    CHECK(gfx.mBufVboLen == 0);
}

// The composite covers every draw of the world pass, whichever came first. A sky drawn first with a narrow scissor, then
// the 3D view with a wider one, must not crop the world to the sky's rectangle; a draw with an empty scissor adds nothing.
static void world_clip_is_the_union_of_the_draws(Recorder& inner, WorldRecorder& world)
{
    std::vector<std::string>* log = world.log;
    N64c::F3dTargetSync sync(inner);
    sync.TrackColorSurface(3, 800, 600);
    float vertices[84] = {};
    world.drawable = true;
    sync.ConfigureWorldPass(std::addressof(world), 3, 100, true);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    sync.SetScissor(100, 50, 200, 100);
    sync.DrawTriangles(vertices, 84, 2);
    sync.SetScissor(0, 0, 0, 40);
    sync.DrawTriangles(vertices, 84, 2);
    sync.SetScissor(40, 80, 500, 300);
    sync.DrawTriangles(vertices, 84, 2);
    const auto result = sync.EndWorld();
    CHECK(result.id == 3);
    CHECK(world.clip.x == 40 && world.clip.y == 50 && world.clip.width == 500 && world.clip.height == 330);
    log->clear();
}

// The S21 Ultra's red slits: at 2400x1080 an N64 gap of 0.4 pixel is a run of 2 pixels, and the seal closed runs of 1.
// Each pass seals with the reach of the picture it reads: one N64 pixel at that picture's scale (hor+ on every target),
// the in place seal at the surface's size, the world target at the scaled size, and a run of 1 for a surface whose N64
// size is unknown.
static void seal_reach_follows_the_n64_scale(Recorder& inner)
{
    struct ReachRecorder final : N64c::F3dWorldPass {
        std::vector<N64c::F3dSealReach> reaches;
        bool drawable = false;
        bool Begin(uint32_t, uint32_t, bool) override { return drawable; }
        void Bind() const override {}
        void End(int, int, N64c::F3dWorldRect, bool) override { reaches.push_back(SealReach()); }
        void SealInPlace(const N64c::F3dWorldSurface&, N64c::F3dWorldRect) override { reaches.push_back(SealReach()); }
    };
    std::vector<std::string> log;
    inner.log = &log;
    float vertices[84] = {};
    const auto reach = [&](int id, uint32_t w, uint32_t h, uint32_t n64_w, uint32_t n64_h, int scale, bool drawable) {
        ReachRecorder world;
        world.drawable = drawable;
        N64c::F3dTargetSync sync(inner);
        sync.TrackColorSurface(id, w, h, n64_w, n64_h);
        sync.ConfigureWorldPass(&world, id, scale, drawable);
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(id, 1);
        sync.SetScissor(0, 0, (int)w, (int)h);
        sync.DrawTriangles(vertices, 84, 2);
        sync.EndWorld();
        CHECK(world.reaches.size() == 1);
        return world.reaches.empty() ? N64c::F3dSealReach{0, 0} : world.reaches.back();
    };
    const auto s21 = reach(3, 2400, 1080, 320, 240, 100, false);
    std::printf("seal reach: 2400x1080 from 320x240 in place %dx%d\n", s21.x, s21.y);
    CHECK(s21.x == 5 && s21.y == 5);
    const auto native = reach(3, 320, 240, 320, 240, 100, false);
    CHECK(native.x == 1 && native.y == 1);
    const auto uhd = reach(3, 3840, 2160, 320, 240, 100, false);
    CHECK(uhd.x == 9 && uhd.y == 9);
    const auto hires = reach(3, 1920, 1080, 640, 480, 100, false);
    CHECK(hires.x == 3 && hires.y == 3);
    const auto unknown = reach(3, 2400, 1080, 0, 0, 100, false);
    CHECK(unknown.x == 1 && unknown.y == 1);
    // A render scale of 200 draws the world target at twice the surface: its seal reads 2160 rows.
    const auto scaled = reach(3, 1280, 1080, 320, 240, 200, true);
    std::printf("seal reach: world target 2560x2160 from 320x240 %dx%d\n", scaled.x, scaled.y);
    CHECK(scaled.x == 9 && scaled.y == 9);
    const auto far = N64c::F3dSealReachFor(100000, 320, 240);
    CHECK(far.x == N64c::kMaxSealReach && far.y == N64c::kMaxSealReach);
    log.clear();
}

// A render target the GL allocates holds undefined texels: on NVIDIA whatever the memory held, on Mesa zeros. The seal
// reads a view's depth across its whole clip and replays draw onto sub-surfaces nothing cleared, so every image the
// interpreter allocates or resizes is cleared at once (colour and depth), and the target that was bound is bound again,
// the world target included. The window, multisampled images and images that are no render target are left alone, and
// an image updated at the size it already has is not cleared again.
static void new_images_start_cleared(Recorder& inner)
{
    std::vector<std::string> log;
    inner.log = &log;
    WorldRecorder world(&log);
    float vertices[84] = {};
    N64c::F3dTargetSync sync(inner);
    sync.StartDrawToFramebuffer(5, 1);
    log.clear();
    sync.UpdateFramebufferParameters(9, 320, 240, 1, true, true, true, true);
    CHECK((log == std::vector<std::string>{"size 9 320x240 1", "target 9", "clear", "target 5"}));
    log.clear();
    sync.UpdateFramebufferParameters(9, 320, 240, 1, true, true, true, true);
    CHECK((log == std::vector<std::string>{"size 9 320x240 1"}));
    log.clear();
    sync.UpdateFramebufferParameters(9, 640, 480, 1, true, true, true, true);
    CHECK((log == std::vector<std::string>{"size 9 640x480 1", "target 9", "clear", "target 5"}));
    log.clear();
    sync.UpdateFramebufferParameters(0, 1920, 1080, 1, false, true, true, true);
    sync.UpdateFramebufferParameters(10, 640, 480, 4, true, true, true, true);
    sync.UpdateFramebufferParameters(12, 640, 480, 1, false, false, false, false);
    CHECK((log == std::vector<std::string>{"size 0 1920x1080 1", "size 10 640x480 4", "size 12 640x480 1"}));

    // A replay's sub-surface allocated inside a scaled world range: cleared, then the world target is bound again.
    sync.TrackColorSurface(3, 800, 600);
    sync.SetViewport(0, 0, 800, 600);
    sync.SetScissor(0, 0, 800, 600);
    sync.ConfigureWorldPass(&world, 3, 200, true);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    CHECK(sync.WorldBound());
    log.clear();
    sync.UpdateFramebufferParameters(11, 800, 600, 1, true, true, true, true);
    CHECK((log == std::vector<std::string>{"size 11 800x600 1", "target 11", "clear", "target 3", "bind world"}));
    sync.DrawTriangles(vertices, 84, 2);
    sync.EndWorld();
    inner.log = nullptr;
}

int main()
{
    std::vector<std::string> log;
    Recorder inner(&log);
    N64c::F3dTargetSync sync(inner);
    float vertices[84] = {};
    sync.TrackColorSurface(3, 640, 480);
    sync.StartDrawToFramebuffer(3, 1);
    sync.ClearFramebuffer(false, true);
    sync.StartDrawToFramebuffer(3, 1);
    sync.ClearFramebuffer(false, true);
    sync.StartDrawToFramebuffer(1, 1);
    for (int i = 0; i < 160; i++)
        sync.DrawTriangles(vertices, 84, 2);
    sync.CopyFramebuffer(0, 1, 0, 0, 640, 480, 0, 0, 640, 480);
    sync.StartDrawToFramebuffer(0, 1);
    sync.ClearFramebuffer(true, true);

    std::vector<std::string> expected = { "target 3", "clear", "target 3", "clear", "target 1" };
    expected.insert(expected.end(), 160, "draw");
    for (const char* call : { "copy", "target 0" })
        expected.push_back(call);
    // The interpreter's calls in order, nothing added between them. The clear of the window is the one call that stops
    // here: the presentation paints the window whole, so the fill would show nowhere.
    CHECK(log == expected);
    // A run opens on the window and clears it before it binds its first colour image: no fill reaches the GL, and the
    // clear of the colour image after it does.
    log.clear();
    sync.StartDrawToFramebuffer(0, 1);
    sync.ClearFramebuffer(true, true);
    sync.ClearFramebuffer(false, true);
    sync.StartDrawToFramebuffer(3, 1);
    sync.ClearFramebuffer(true, true);
    sync.StartDrawToFramebuffer(0, 1);
    CHECK((log == std::vector<std::string>{"target 0", "target 3", "clear", "target 0"}));
    log.clear();
    CHECK(std::string(sync.GetName()) == "recorder");
    // The totals the harness report reads keep counting across the windows the periodic log takes.
    const auto before_totals = sync.Totals();
    for (int i = 0; i < 3; i++)
        sync.DrawTriangles(vertices, 84, 2);
    CHECK(sync.TakeCounts().draws >= 3);
    for (int i = 0; i < 2; i++)
        sync.DrawTriangles(vertices, 84, 2);
    CHECK(sync.Totals().draws == before_totals.draws + 5);
    CHECK(sync.TakeCounts().draws == 2);
    CHECK(sync.Totals().draws == before_totals.draws + 5);
    log.clear();
    sync.SetColorSamples(4);
    sync.StartDrawToFramebuffer(3, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.StartDrawToFramebuffer(3, 1);
    sync.StartDrawToFramebuffer(0, 1);
    sync.CopyFramebuffer(0, 3, 0, 0, 640, 480, 0, 0, 1280, 720);
    const std::vector<std::string> multisample = {"size 7 640x480 4", "target 7", "clear",
        "draw", "target 7", "resolve 7 to 3", "target 0", "copy"};
    CHECK(log == multisample);
    // The VI copy says whether it interpolates in its own call, and the wrapper hands it on.
    log.clear();
    sync.CopyFramebuffer(0, 3, 0, 0, 640, 480, 0, 0, 1280, 720, true);
    sync.CopyFramebuffer(0, 3, 0, 0, 640, 480, 0, 0, 640, 480, false);
    CHECK(log.size() >= 2 && log[log.size() - 2] == "copy filtered" && log.back() == "copy");

    log.clear();
    sync.UpdateFramebufferParameters(3, 800, 600, 1, true, true, true, true);
    sync.StartDrawToFramebuffer(3, 1);
    sync.StartDrawToFramebuffer(0, 1);
    // Repeated reads of an active MSAA surface without intervening draws resolve only once.
    sync.StartDrawToFramebuffer(3, 1);
    sync.DrawTriangles(vertices, 84, 2);
    sync.GetFramebufferTextureId(3);
    sync.GetFramebufferTextureId(3);
    sync.CopyFramebuffer(0, 3, 0, 0, 800, 600, 0, 0, 800, 600);
    sync.StartDrawToFramebuffer(0, 1);
    sync.SetColorSamples(0);
    sync.StartDrawToFramebuffer(3, 1);
    std::vector<std::string> resized = {"size 3 800x600 1", "size 7 800x600 4", "target 7",
        "clear", "resolve 7 to 3", "target 0", "target 7", "draw", "resolve 7 to 3", "copy", "target 0", "target 3"};
    // The resized image is cleared where it was allocated, and the window is bound again (new_images_start_cleared).
    resized.insert(resized.begin() + 1, {"target 3", "clear", "target 0"});
    CHECK(log == resized);

    log.clear();
    N64c::F3dTargetSync incomplete(inner, {}, [] { return false; });
    incomplete.TrackColorSurface(3, 800, 600);
    incomplete.SetColorSamples(8);
    incomplete.StartDrawToFramebuffer(3, 1);
    incomplete.StartDrawToFramebuffer(0, 1);
    const std::vector<std::string> fallback = {"size 8 800x600 8", "target 3", "target 0"};
    CHECK(log == fallback);

    WorldRecorder world(std::addressof(log));
    for (int scale : {50, 150, 200}) {
        log.clear();
        sync.ConfigureWorldPass(std::addressof(world), 3, scale, true);
        sync.SetViewport(8, 8, 800, 600);
        sync.SetScissor(4, 8, 400, 300);
        sync.BeginWorld();
        sync.StartDrawToFramebuffer(3, 1);
        CHECK(sync.WorldBound());
        CHECK(inner.viewport.x == 8 * scale / 100);
        CHECK(inner.scissor.width == 400 * scale / 100);
        sync.DrawTriangles(vertices, 84, 2);
        sync.EndWorld();
        CHECK(world.clip.x == 4 && world.clip.y == 8 && world.clip.width == 400 && world.clip.height == 300);
        CHECK(!sync.WorldBound());
        CHECK(inner.viewport.x == 8);
        CHECK(inner.scissor.width == 400);
        sync.DrawTriangles(vertices, 84, 2);
        const std::string size = "world " + std::to_string(800 * scale / 100) + "x" +
                                 std::to_string(600 * scale / 100) + (scale > 100 ? " area" : "");
        const std::vector<std::string> plan = {"target 3", size, "bind world", "clear", "bind world",
            "draw", scale > 100 ? "composite area" : "composite", "draw"};
        CHECK(log == plan);
    }
    world.drawable = false;
    sync.ConfigureWorldPass(std::addressof(world), 3, 200, true);
    sync.BeginWorld();
    sync.StartDrawToFramebuffer(3, 1);
    CHECK(!sync.WorldBound());
    CHECK(inner.viewport.x == 8);
    sync.EndWorld();

    draw_counts_name_triangles_font_and_small_draws();
    world_clip_is_the_union_of_the_draws(inner, world);
    native_scale_world_is_sealed_in_place(inner);
    split_screen_world_is_sealed_before_a_region_depth_clear(inner);
    world_target_is_sealed_before_a_region_depth_clear(inner);
    a_clear_seals_only_what_it_reaches(inner);
    seal_covers_what_the_triangles_reach(inner);
    a_repeated_range_restores_its_kept_seal(inner);
    a_range_that_cycles_through_pictures_keeps_one_seal_per_picture(inner);
    split_screen_views_seal_in_place_per_clip(inner);
    new_images_start_cleared(inner);
    seal_reach_follows_the_n64_scale(inner);
    inner.log = &log;
    hud_rectangles_reach_the_vertex_buffer(inner);
    hud_texrect_before_anchor_end_skips_native_preset21(inner);
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
