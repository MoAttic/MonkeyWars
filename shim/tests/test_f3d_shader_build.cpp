// SPDX-License-Identifier: GPL-3.0-or-later
// A shader that does not compile is reported with the driver's log and builds no program. A fault is reported once per
// message and never hidden behind earlier ones. The dynamic lights patch refuses a shader text without its anchors.
// No renderer or display required.
#include "../fast3d/f3d_shader_build.h"
#include "../fast3d/f3d_dynamic_lights.h"
#include "../fast3d/f3d_2d_enhance.h"
#include <cstdio>
#include <string>
#include <vector>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)

// A driver that refuses the stage whose body contains "BROKEN" and the link when asked.
struct FakeGl {
    std::vector<std::string> calls;
    std::vector<std::string> bodies;
    bool refuse_link = false;
    unsigned CreateShader(bool fragment)
    {
        calls.push_back(fragment ? "create fragment" : "create vertex");
        bodies.emplace_back();
        return (unsigned)bodies.size();
    }
    void Source(unsigned shader, const char*, const char* body) { bodies[shader - 1] = body; }
    bool Compile(unsigned shader, std::string& log)
    {
        const bool ok = bodies[shader - 1].find("BROKEN") == std::string::npos;
        if (!ok) log = "0:3: 'BROKEN' : undeclared identifier";
        return ok;
    }
    void DeleteShader(unsigned shader) { calls.push_back("delete shader " + std::to_string(shader)); }
    unsigned CreateProgram() { calls.push_back("create program"); return 9; }
    bool Link(unsigned, unsigned, unsigned, std::string& log)
    {
        if (refuse_link) log = "varying mismatch";
        return !refuse_link;
    }
    void DeleteProgram(unsigned program) { calls.push_back("delete program " + std::to_string(program)); }
};

static void StageFailureIsNamedWithTheDriversLog()
{
    FakeGl gl;
    std::string failure;
    CHECK(N64c::BuildShaderProgram(gl, "menu cover", "#version 330\n", "void main(){}", "BROKEN", failure) == 0);
    CHECK(failure == "menu cover fragment shader: 0:3: 'BROKEN' : undeclared identifier");
    failure.clear();
    CHECK(N64c::BuildShaderProgram(gl, "menu cover", "#version 330\n", "BROKEN", "void main(){}", failure) == 0);
    CHECK(failure == "menu cover vertex shader: 0:3: 'BROKEN' : undeclared identifier");
    // The vertex stage that built is not leaked when the fragment stage fails.
    FakeGl later;
    failure.clear();
    CHECK(N64c::BuildShaderProgram(later, "p", "", "ok", "BROKEN", failure) == 0);
    CHECK(later.calls.back() == "delete shader 1");
}

static void LinkFailureIsNamedAndTheProgramDropped()
{
    FakeGl gl;
    gl.refuse_link = true;
    std::string failure;
    CHECK(N64c::BuildShaderProgram(gl, "area blit", "", "ok", "ok", failure) == 0);
    CHECK(failure == "area blit link: varying mismatch");
    CHECK(gl.calls.back() == "delete program 9");
    FakeGl good;
    failure.clear();
    CHECK(N64c::BuildShaderProgram(good, "area blit", "", "ok", "ok", failure) == 9);
    CHECK(failure.empty());
}

static void EachMessageSpeaksOnceAndNoFaultIsHiddenByAnEarlierOne()
{
    N64c::ReportOnce reported;
    CHECK(reported.First("stage a raised glGetError 0x0502"));
    CHECK(!reported.First("stage a raised glGetError 0x0502"));
    // Far more than a handful of other faults came before: a new one still speaks.
    for (int i = 0; i < 100; ++i) CHECK(reported.First("stage b" + std::to_string(i) + " raised glGetError 0x0501"));
    CHECK(reported.First("stage c raised glGetError 0x0506"));
    CHECK(!reported.First("stage b7 raised glGetError 0x0501"));
    // Every occurrence is counted, the silent ones too.
    CHECK(reported.Count("stage a raised glGetError 0x0502") == 2);
    CHECK(reported.Count("stage b7 raised glGetError 0x0501") == 2);
    CHECK(reported.Count("never raised") == 0);
}

static void LightsPatchRefusesATextWithoutItsAnchors()
{
    std::string vertex = "attribute vec4 aVtxPos;\nvoid main() {\n    gl_Position = aVtxPos;\n}\n";
    CHECK(N64c::PatchVertexShaderDynamicLights(vertex));
    CHECK(vertex.find("vDynPos = aDynPos;") != std::string::npos);
    CHECK(vertex.find("aDynPos;") < vertex.find("void main()"));
    std::string moved = "void main() {\n    gl_Position = aVtxPos * 2.0;\n}\n";
    const std::string untouched = moved;
    CHECK(!N64c::PatchVertexShaderDynamicLights(moved));
    CHECK(moved == untouched);

    std::string fragment = "void main() {\n        texel = clamp(texel, 0.0, 1.0);\n}\n";
    CHECK(N64c::PatchFragmentShaderDynamicLights(fragment));
    CHECK(fragment.find("n64cApplyDynamicLighting(texel.rgb") != std::string::npos);
    CHECK(fragment.find("vec3 n64cApplyDynamicLighting") < fragment.find("void main()"));
    std::string renamed = "void main() {\n        texel = saturate(texel);\n}\n";
    const std::string renamed_before = renamed;
    CHECK(!N64c::PatchFragmentShaderDynamicLights(renamed));
    CHECK(renamed == renamed_before);
}

static void Enhance2DPatchRefusesATextWithoutItsAnchors()
{
    std::string fs =
        "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
        "    return texture2D(tex, uv);\n"
        "}\n"
        "void main() {\n"
        "    vec4 texVal0 = hookTexture2D(0, uTex0, vTexCoordAdj0, texSize0);\n"
        "    texel = clamp(texel, 0.0, 1.0);\n"
        "}\n";
    CHECK(N64c::PatchFragmentShader2DEnhance(fs, true, true, false));
    CHECK(fs.find("n64cSample2DClean(id, tex, uv, texSize)") != std::string::npos);
    CHECK(fs.find("n64cSample2DDropShadow(uTex0") != std::string::npos);
    CHECK(fs.find("texture2D(tex,") != std::string::npos);
    // The one read path comes before the four reads of the blend, and reads at level 0.
    CHECK(fs.find("textureLod(tex, vec2(w.x == 0.0 ? t00.x : t11.x, w.y == 0.0 ? t00.y : t11.y), 0.0)") <
          fs.find("vec4 c00 = texture2D(tex,"));

    std::string cutout =
        "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
        "    return texture(tex, uv);\n"
        "}\n"
        "void main() {\n"
        "    texel = clamp(texel, 0.0, 1.0);\n"
        "    if (texel.a > 0.19) texel.a = 1.0; else discard;\n"
        "}\n";
    CHECK(N64c::PatchFragmentShader2DEnhance(cutout, true, true, true));
    CHECK(cutout.find("n64cSample2DClean(id, tex, uv, texSize)") != std::string::npos);
    CHECK(cutout.find("n64cSample2DDropShadow(uTex0") == std::string::npos);

    std::string missing_hook = "void main() {\n    texel = clamp(texel, 0.0, 1.0);\n}\n";
    const std::string missing_before = missing_hook;
    CHECK(!N64c::PatchFragmentShader2DEnhance(missing_hook, true, true, false));
    CHECK(missing_hook == missing_before);
}

int main()
{
    StageFailureIsNamedWithTheDriversLog();
    LinkFailureIsNamedAndTheProgramDropped();
    EachMessageSpeaksOnceAndNoFaultIsHiddenByAnEarlierOne();
    LightsPatchRefusesATextWithoutItsAnchors();
    Enhance2DPatchRefusesATextWithoutItsAnchors();
    std::printf("f3d_shader_build: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
