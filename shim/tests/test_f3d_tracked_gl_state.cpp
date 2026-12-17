// SPDX-License-Identifier: GPL-3.0-or-later
// Regression test for Fast::GfxRenderingAPIOGL::GetTrackedGlState on freshly constructed
// instances in non-zero heap memory before Init/LoadShader/SelectTexture have run.
#ifdef _WIN32
#include <GL/glew.h>
#endif
#include "fast/backends/gfx_opengl.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

namespace {
int checks = 0;
int failures = 0;

void check(bool ok, const char* what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}

void verify_clean_state(const Fast::GfxRenderingAPIOGL::TrackedGlState& s, const char* label)
{
    char msg[160];
    std::snprintf(msg, sizeof msg, "%s: draw_fbo is 0", label);
    check(s.draw_fbo == 0, msg);
    std::snprintf(msg, sizeof msg, "%s: program is 0", label);
    check(s.program == 0, msg);
    std::snprintf(msg, sizeof msg, "%s: vao is 0", label);
    check(s.vao == 0, msg);
    std::snprintf(msg, sizeof msg, "%s: tex0 is 0", label);
    check(s.tex0 == 0, msg);
    std::snprintf(msg, sizeof msg, "%s: tex1 is 0", label);
    check(s.tex1 == 0, msg);
    std::snprintf(msg, sizeof msg, "%s: active_unit is GL_TEXTURE0", label);
    check(s.active_unit == GL_TEXTURE0, msg);
    for (int i = 0; i < 4; ++i) {
        std::snprintf(msg, sizeof msg, "%s: viewport[%d] is 0", label, i);
        check(s.viewport[i] == 0, msg);
        std::snprintf(msg, sizeof msg, "%s: scissor[%d] is 0", label, i);
        check(s.scissor[i] == 0, msg);
    }
    std::snprintf(msg, sizeof msg, "%s: blend is false", label);
    check(!s.blend, msg);
    std::snprintf(msg, sizeof msg, "%s: depth is false", label);
    check(!s.depth, msg);
    std::snprintf(msg, sizeof msg, "%s: scissor_enabled is false", label);
    check(!s.scissor_enabled, msg);
}

void test_poisoned_bytes(unsigned char fill, const char* label)
{
    alignas(Fast::GfxRenderingAPIOGL) unsigned char raw[sizeof(Fast::GfxRenderingAPIOGL)];
    std::memset(raw, fill, sizeof raw);
    auto* renderer = new (raw) Fast::GfxRenderingAPIOGL(nullptr, nullptr);
    const auto state = renderer->GetTrackedGlState();
    verify_clean_state(state, label);
    renderer->UnloadShader(nullptr);
    renderer->ClearShaderCache();
    verify_clean_state(renderer->GetTrackedGlState(), label);
    renderer->~GfxRenderingAPIOGL();
}

void test_poisoned_word(uintptr_t word, const char* label)
{
    alignas(Fast::GfxRenderingAPIOGL) unsigned char raw[sizeof(Fast::GfxRenderingAPIOGL)];
    std::memset(raw, 0, sizeof raw);
    for (size_t off = 0; off + sizeof word <= sizeof raw; off += sizeof word)
        std::memcpy(raw + off, &word, sizeof word);
    auto* renderer = new (raw) Fast::GfxRenderingAPIOGL(nullptr, nullptr);
    const auto state = renderer->GetTrackedGlState();
    verify_clean_state(state, label);
    renderer->~GfxRenderingAPIOGL();
}
} // namespace

int main()
{
    test_poisoned_bytes(0xA5u, "poison-0xA5");
    test_poisoned_word(static_cast<uintptr_t>(0x3u), "poison-word-0x3");
    std::printf("tracked gl state: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
