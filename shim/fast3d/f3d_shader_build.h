// SPDX-License-Identifier: GPL-3.0-or-later
// A shader program the renderer builds from its own source. Each stage and the link are checked, and a failure names the
// program, the stage and the driver's log, so a shader that does not compile is never a feature that quietly never draws.
// The GL calls sit behind `Gl` (f3d_shader_gl.h holds the real one) so the checks are tested without a context.
#pragma once
#include "f3d_report_once.h"
#include <string>

namespace N64c {
// Gl needs: unsigned CreateShader(bool fragment); void Source(unsigned shader, const char* version, const char* body);
// bool Compile(unsigned shader, std::string& log); void DeleteShader(unsigned shader); unsigned CreateProgram();
// bool Link(unsigned program, unsigned vertex, unsigned fragment, std::string& log); void DeleteProgram(unsigned program).
// Returns the linked program, or 0 with failure holding what the driver said about the stage or the link.
template <class Gl>
unsigned BuildShaderProgram(Gl& gl, const char* name, const char* version, const char* vertex, const char* fragment,
                            std::string& failure)
{
    const auto stage = [&](bool is_fragment, const char* body) {
        const unsigned shader = gl.CreateShader(is_fragment);
        gl.Source(shader, version, body);
        std::string log;
        if (gl.Compile(shader, log)) return shader;
        failure = std::string(name) + " " + (is_fragment ? "fragment" : "vertex") + " shader: " + log;
        gl.DeleteShader(shader);
        return 0u;
    };
    const unsigned vs = stage(false, vertex);
    if (!vs) return 0;
    const unsigned fs = stage(true, fragment);
    if (!fs) {
        gl.DeleteShader(vs);
        return 0;
    }
    const unsigned program = gl.CreateProgram();
    std::string log;
    const bool linked = gl.Link(program, vs, fs, log);
    gl.DeleteShader(vs);
    gl.DeleteShader(fs);
    if (linked) return program;
    failure = std::string(name) + " link: " + log;
    gl.DeleteProgram(program);
    return 0;
}
} // namespace N64c
