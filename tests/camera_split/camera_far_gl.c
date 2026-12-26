/* SPDX-License-Identifier: GPL-3.0-or-later */
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <assert.h>
#include <stdio.h>

static GLuint shader(GLenum type, int es, const char *body) {
    const char *source[] = {es ? "#version 300 es\nprecision highp float;\n" : "#version 330 core\n", body};
    GLuint id = glCreateShader(type);
    glShaderSource(id, 2, source, NULL);
    glCompileShader(id);
    GLint ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    assert(ok);
    return id;
}

int render_patch(int es, int width, int height, int visible, const float clip[4]) {
    EGLDisplay display = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    assert(eglInitialize(display, NULL, NULL));
    assert(eglBindAPI(es ? EGL_OPENGL_ES_API : EGL_OPENGL_API));
    const EGLint attrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_DEPTH_SIZE, 24,
                            EGL_RENDERABLE_TYPE, es ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT, EGL_NONE};
    EGLConfig config;
    EGLint count;
    assert(eglChooseConfig(display, attrs, &config, 1, &count) && count);
    const EGLint size[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display, config, size);
    const EGLint version[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, es ? 0 : 3, EGL_NONE};
    EGLContext ctx = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
    assert(eglMakeCurrent(display, surface, surface, ctx));
    GLuint program = glCreateProgram();
    GLuint vert = shader(GL_VERTEX_SHADER, es,
        "uniform vec4 center; void main(){gl_Position=center; gl_PointSize=1.;}");
    GLuint frag = shader(GL_FRAGMENT_SHADER, es, "out vec4 color; void main(){color=vec4(0,1,0,1);}");
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);
    glUseProgram(program);
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0, 0, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUniform4fv(glGetUniformLocation(program, "center"), 1, clip);
    if (visible) glDrawArrays(GL_POINTS, 0, 1);
    unsigned char pixel[4];
    glReadPixels((int)((1 + clip[0]/clip[3]) * (float)width * .5f), (int)((1 + clip[1]/clip[3]) * (float)height * .5f),
                 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    assert(glGetError() == GL_NO_ERROR);
    printf("%s %dx%d green=%u blue=%u\n", glGetString(GL_VERSION), width, height, pixel[1], pixel[2]);
    glDeleteVertexArrays(1, &vao);
    glDeleteShader(vert);
    glDeleteShader(frag);
    glDeleteProgram(program);
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, ctx);
    eglDestroySurface(display, surface);
    eglTerminate(display);
    return pixel[1] == 255 && !pixel[2];
}
