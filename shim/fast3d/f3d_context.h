// SPDX-License-Identifier: GPL-3.0-or-later
// Native rendering and presentation are serialized by the scheduler but may run on different
// host threads. Bind only for the public adapter call, then restore that thread's prior context.
#pragma once
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>

namespace N64c {
class F3dContextScope final {
  public:
    F3dContextScope() : previous_window(SDL_GL_GetCurrentWindow()),
                        previous_context(SDL_GL_GetCurrentContext()),
                        active(true) {}
    F3dContextScope(SDL_Window* window, SDL_GLContext context) : F3dContextScope()
    {
        active_context = context;
        switched = previous_window != window || previous_context != context;
        if (switched)
            make_current(window, context, false);
    }
    // Non-fatal bind gated by lifecycle pause state. When paused or bind fails, Active() is false
    // and the destructor touches no GL state.
    static F3dContextScope TryBind(SDL_Window* window, SDL_GLContext context, bool paused,
                                   void (*on_failure)(void*) = nullptr, void* on_failure_user = nullptr)
    {
        return F3dContextScope(window, context, paused, on_failure, on_failure_user);
    }
    ~F3dContextScope()
    {
        if (!active)
            return;
        if (switched || SDL_GL_GetCurrentWindow() != previous_window || SDL_GL_GetCurrentContext() != previous_context)
            make_current(previous_window, previous_context, failable);
    }
    F3dContextScope(const F3dContextScope&) = delete;
    F3dContextScope& operator=(const F3dContextScope&) = delete;
    bool Active() const { return active; }
    explicit operator bool() const { return active; }
    // Keep the newly bound context active on the calling thread instead of restoring the previous one on scope exit.
    void Keep() { active = false; }
    // Closing the renderer must not restore a context it just destroyed.
    void Retire()
    {
        if (previous_context == active_context) {
            previous_window = nullptr;
            previous_context = nullptr;
            switched = true;
        }
    }

  private:
    F3dContextScope(SDL_Window* window, SDL_GLContext context, bool paused,
                    void (*on_failure)(void*), void* on_failure_user)
        : previous_window(nullptr), previous_context(nullptr), failable(true), active(false)
    {
        if (paused || !window || !context)
            return;
        previous_window = SDL_GL_GetCurrentWindow();
        previous_context = SDL_GL_GetCurrentContext();
        active_context = context;
        switched = previous_window != window || previous_context != context;
        if (!switched || SDL_GL_MakeCurrent(window, context)) {
            active = true;
            return;
        }
        std::fprintf(stderr, "f3d context: %s\n", SDL_GetError());
        if (on_failure)
            on_failure(on_failure_user);
    }
    static void make_current(SDL_Window* window, SDL_GLContext context, bool nonfatal)
    {
        if (SDL_GL_MakeCurrent(window, context)) return;
        std::fprintf(stderr, "f3d context: %s\n", SDL_GetError());
        if (!nonfatal)
            std::_Exit(78);
    }
    SDL_Window* previous_window;
    SDL_GLContext previous_context;
    SDL_GLContext active_context = nullptr;
    bool failable = false;
    bool active = false;
    bool switched = false;
};
} // namespace N64c
