// SPDX-License-Identifier: GPL-3.0-or-later
// The real GL under BuildShaderProgram (f3d_shader_build.h). The includer has the GL entry points in scope.
#pragma once
#include "f3d_shader_build.h"
#include <cstdio>
#include <string>

namespace N64c {
struct GlShaderApi {
    unsigned CreateShader(bool fragment) { return glCreateShader(fragment ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER); }
    void Source(unsigned shader, const char* version, const char* body)
    {
        const char* parts[] = {version, body};
        glShaderSource(shader, 2, parts, nullptr);
    }
    bool Compile(unsigned shader, std::string& log)
    {
        glCompileShader(shader);
        GLint compiled = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (!compiled) {
            char text[1024] = {};
            glGetShaderInfoLog(shader, sizeof text, nullptr, text);
            log = text;
        }
        return compiled != GL_FALSE;
    }
    void DeleteShader(unsigned shader) { glDeleteShader(shader); }
    unsigned CreateProgram() { return glCreateProgram(); }
    bool Link(unsigned program, unsigned vertex, unsigned fragment, std::string& log)
    {
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (!linked) {
            char text[1024] = {};
            glGetProgramInfoLog(program, sizeof text, nullptr, text);
            log = text;
        }
        return linked != GL_FALSE;
    }
    void DeleteProgram(unsigned program) { glDeleteProgram(program); }
};

// Builds one renderer program. A failure prints one "boot-gl:" line naming the program, the stage and the driver's log,
// and returns 0 for the caller to stop on.
inline unsigned BuildGlProgram(const char* name, const char* version, const char* vertex, const char* fragment)
{
    static ReportOnce reported;
    GlShaderApi gl;
    std::string failure;
    const unsigned program = BuildShaderProgram(gl, name, version, vertex, fragment, failure);
    if (!program && reported.First(failure))
        std::fprintf(stderr, "boot-gl: %s\n", failure.c_str());
    return program;
}
} // namespace N64c
