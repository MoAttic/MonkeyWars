// SPDX-License-Identifier: GPL-3.0-or-later
// Verify F3dLifecycle state machine and F3dContextScope::TryBind gating across repeated
// background and foreground transitions, transient surface loss, and termination.
#include "../fast3d/f3d_context.h"
#include "../fast3d/f3d_lifecycle.h"
#include <cstdio>
#include <string>

static int failures, checks;
#define CHECK(c)                                                              \
    do {                                                                      \
        ++checks;                                                             \
        if (!(c)) {                                                           \
            ++failures;                                                       \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c);         \
        }                                                                     \
    } while (0)

static SDL_Window* current_window;
static SDL_GLContext current_context;
static bool reject_make_current;
static int make_current_calls;

extern "C" SDL_Window* SDLCALL SDL_GL_GetCurrentWindow() { return current_window; }
extern "C" SDL_GLContext SDLCALL SDL_GL_GetCurrentContext() { return current_context; }
extern "C" const char* SDLCALL SDL_GetError() { return "mock EGL surface unavailable"; }
extern "C" bool SDLCALL SDL_GL_MakeCurrent(SDL_Window* window, SDL_GLContext context)
{
    ++make_current_calls;
    if (reject_make_current && context != nullptr)
        return false;
    current_window = context ? window : nullptr;
    current_context = context;
    return true;
}

struct MockHost {
    std::string trace;
    bool allow_rebind = true;
    int detach_count = 0;
    int rebind_count = 0;
    int pause_count = 0;
    int resume_count = 0;
    int terminating_count = 0;
};

static void mock_detach(void* user)
{
    auto* h = static_cast<MockHost*>(user);
    ++h->detach_count;
    h->trace += "detach;";
    current_window = nullptr;
    current_context = nullptr;
}

static bool mock_rebind(void* user)
{
    auto* h = static_cast<MockHost*>(user);
    ++h->rebind_count;
    h->trace += h->allow_rebind ? "rebind-ok;" : "rebind-fail;";
    return h->allow_rebind;
}

static void mock_pause(void* user)
{
    auto* h = static_cast<MockHost*>(user);
    ++h->pause_count;
    h->trace += "pause;";
}

static void mock_resume(void* user)
{
    auto* h = static_cast<MockHost*>(user);
    ++h->resume_count;
    h->trace += "resume;";
}

static void mock_terminating(void* user)
{
    auto* h = static_cast<MockHost*>(user);
    ++h->terminating_count;
    h->trace += "term;";
}

static SDL_Window* const kWindow = reinterpret_cast<SDL_Window*>(0x1000);
static SDL_GLContext const kContext = reinterpret_cast<SDL_GLContext>(0x2000);

static void on_bind_fail(void* user)
{
    static_cast<N64c::F3dLifecycle*>(user)->OnGlSurfaceLost();
}

int main()
{
    MockHost host;
    const N64c::F3dLifecycleOps ops = {
        mock_detach,
        mock_rebind,
        mock_pause,
        mock_resume,
        mock_terminating,
    };
    N64c::F3dLifecycle lc(ops, &host);

    CHECK(!lc.IsPaused() && !lc.IsBackgrounded() && !lc.IsGlPaused());
    CHECK(!lc.HandleEvent(SDL_EVENT_KEY_DOWN));

    // Repeated full background and foreground cycles.
    for (int cycle = 1; cycle <= 5; ++cycle) {
        const uint64_t epoch_before = lc.Epoch();
        host.trace.clear();

        // Bind context before background to prove detach clears it synchronously.
        CHECK(SDL_GL_MakeCurrent(kWindow, kContext));
        CHECK(lc.HandleEvent(SDL_EVENT_WILL_ENTER_BACKGROUND));
        CHECK(lc.IsBackgrounded() && lc.IsGlPaused() && lc.IsPaused());
        CHECK(current_context == nullptr);
        CHECK(host.trace == "detach;pause;");

        // Duplicate DID_ENTER_BACKGROUND is idempotent.
        CHECK(lc.HandleEvent(SDL_EVENT_DID_ENTER_BACKGROUND));
        CHECK(host.trace == "detach;pause;");

        // TryBind while paused makes zero SDL_GL_MakeCurrent calls.
        const int before_calls = make_current_calls;
        {
            auto scope = N64c::F3dContextScope::TryBind(kWindow, kContext, lc.IsPaused(), on_bind_fail, &lc);
            CHECK(!scope.Active());
            CHECK(!scope);
        }
        CHECK(make_current_calls == before_calls);

        // WILL_ENTER_FOREGROUND keeps GL gated until DID_ENTER_FOREGROUND + CompleteResume.
        CHECK(lc.HandleEvent(SDL_EVENT_WILL_ENTER_FOREGROUND));
        CHECK(lc.IsPaused() && lc.IsGlPaused());
        CHECK(!lc.CompleteResume());

        // DID_ENTER_FOREGROUND marks foreground ready; CompleteResume rebinds and resumes.
        CHECK(lc.HandleEvent(SDL_EVENT_DID_ENTER_FOREGROUND));
        CHECK(!lc.IsBackgrounded() && lc.IsGlPaused() && lc.IsResumePending());
        CHECK(lc.CompleteResume());
        CHECK(!lc.IsPaused() && !lc.IsGlPaused() && !lc.IsResumePending());
        CHECK(host.trace == "detach;pause;rebind-ok;resume;");
        CHECK(lc.PauseCount() == (uint64_t)cycle);
        CHECK(lc.ResumeCount() == (uint64_t)cycle);
        CHECK(lc.Epoch() > epoch_before);

        // TryBind now succeeds and restores cleanly.
        {
            auto scope = N64c::F3dContextScope::TryBind(kWindow, kContext, lc.IsPaused(), on_bind_fail, &lc);
            CHECK(scope.Active());
            CHECK(current_context == kContext);
        }
        CHECK(current_context == nullptr);
    }

    // Transient rebind failure keeps GL gated and recovers when surface becomes ready.
    host.trace.clear();
    CHECK(lc.HandleEvent(SDL_EVENT_WILL_ENTER_BACKGROUND));
    CHECK(lc.HandleEvent(SDL_EVENT_DID_ENTER_FOREGROUND));
    host.allow_rebind = false;
    CHECK(!lc.CompleteResume());
    CHECK(lc.IsGlPaused() && lc.IsResumePending());
    host.allow_rebind = true;
    CHECK(lc.CompleteResume());
    CHECK(!lc.IsPaused() && !lc.IsGlPaused());
    CHECK(host.trace == "detach;pause;rebind-fail;rebind-ok;resume;");

    // Transient SDL_GL_MakeCurrent failure gates GL nonfatally and recovers via CompleteResume.
    host.trace.clear();
    reject_make_current = true;
    {
        auto scope = N64c::F3dContextScope::TryBind(kWindow, kContext, lc.IsPaused(), on_bind_fail, &lc);
        CHECK(!scope.Active());
    }
    CHECK(lc.IsGlPaused() && lc.IsResumePending());
    reject_make_current = false;
    CHECK(lc.CompleteResume());
    CHECK(!lc.IsPaused());

    // Direct DID_ENTER_BACKGROUND without prior WILL_ENTER_BACKGROUND still detaches and pauses.
    host.trace.clear();
    CHECK(lc.HandleEvent(SDL_EVENT_DID_ENTER_BACKGROUND));
    CHECK(lc.IsPaused() && host.trace == "detach;pause;");
    CHECK(lc.HandleEvent(SDL_EVENT_DID_ENTER_FOREGROUND));
    CHECK(lc.CompleteResume());

    // SDL_EVENT_TERMINATING pauses, detaches, and prevents future resume.
    host.trace.clear();
    CHECK(lc.HandleEvent(SDL_EVENT_TERMINATING));
    CHECK(lc.IsTerminating() && lc.IsPaused());
    CHECK(host.trace == "detach;pause;term;");
    CHECK(lc.HandleEvent(SDL_EVENT_DID_ENTER_FOREGROUND));
    CHECK(!lc.CompleteResume());
    CHECK(lc.IsPaused());

    std::printf("n64c_f3d_lifecycle: %s (%d checks)\n", failures ? "FAIL" : "ok", checks);
    return failures ? 1 : 0;
}
