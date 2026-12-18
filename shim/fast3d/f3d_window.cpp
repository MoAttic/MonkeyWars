// SPDX-License-Identifier: GPL-3.0-or-later
#include "f3d_window.h"
#include "f3d_fit.h"
#include "f3d_widescreen.h"
#include "f3d_window_mode.h"
#include "f3d_display_sdl.h"
#include "f3d_mesa_bundle.h"
#include "f3d_shader_build.h"
#include "f3d_gl_caps.h"
#include "f3d_opaque_alpha.h"
#include "n64c_f3d.h"
#include "f3d_teardown.h"
#include "../input/n64c_input.h"
#include "../core/n64c_wake.h"
#include "../gfx/n64c_world_scale.h"
#include <SDL3/SDL_opengl.h>
#include <cstdio>
#include <climits>
#include <algorithm>
#include <cstdlib>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif
#if RAGE_GL_RUNTIME_IMPORT
#include "f3d_gl_import.h"
#endif

static N64cF3dGlKnownHook g_gl_known_hook = nullptr;
extern "C" void n64c_f3d_set_gl_known_hook(N64cF3dGlKnownHook hook) { g_gl_known_hook = hook; }
static N64cF3dAudioDeviceHook g_audio_device_hook = nullptr;
extern "C" void n64c_f3d_set_audio_device_hook(N64cF3dAudioDeviceHook hook) { g_audio_device_hook = hook; }

namespace N64c {
// An SDL GL call that returns false leaves only SDL's error string: name the call. Each call and reason is reported once.
static void gl_call_failed(const char* call)
{
    static ReportOnce reported;
    const std::string message = std::string(call) + " failed: " + SDL_GetError();
    if (reported.First(message))
        std::fprintf(stderr, "boot-gl: %s\n", message.c_str());
}
#ifdef _WIN32
static bool file_exists(const char *path) { return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES; }

// Mesa's D3D12 driver _exit()s at the first draw when its sibling DLLs are absent: refuse before that, naming the file.
// The bundled llvmpipe comes from a libgallium_wgl.dll too and needs none of them.
static void require_mesa_bundle(const char *renderer)
{
    if (!f3d_mesa_is_d3d12(renderer))
        return;
    HMODULE gallium = GetModuleHandleA("libgallium_wgl.dll");
    char path[MAX_PATH];
    if (!gallium || !GetModuleFileNameA(gallium, path, sizeof path))
        return;
    if (const char *missing = f3d_mesa_missing_dll(path, file_exists)) {
        std::fprintf(stderr, "boot-gl: %s is missing beside %s; Mesa's D3D12 driver cannot create pipeline states without it\n",
                     missing, path);
        std::exit(1);
    }
}
#endif
static void* gl_loader(const char* name, void*) { return reinterpret_cast<void*>(SDL_GL_GetProcAddress(name)); }

#if RAGE_GL_RUNTIME_IMPORT
// The game's folder, where the software folder sits (SDL_GetBasePath ends in a separator).
static const char* game_folder()
{
    const char* base = SDL_GetBasePath();
    return base ? base : "";
}

// Whether the bundled software OpenGL is whole beside the game. A missing DLL is named once.
static bool software_gl_bundled()
{
    const char* missing = f3d_mesa_software_missing(game_folder(), file_exists);
    char path[1024];
    if (missing && f3d_mesa_software_path(game_folder(), missing, path, sizeof path))
        std::fprintf(stderr, "boot-gl: no bundled software OpenGL (%s is missing)\n", path);
    return !missing;
}

// Each opengl32 export resolves in the module SDL loaded: the one wglMakeCurrent, a plain export no wglGetProcAddress
// serves, comes from. GetProcAddress on that module, never wglGetProcAddress, whose misses some drivers return as small
// nonzero values.
static void* gl_import_resolve(const char* name, void* module)
{
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(module), name));
}

static bool bind_gl_imports()
{
    HMODULE module = nullptr;
    const SDL_FunctionPointer make_current = SDL_GL_GetProcAddress("wglMakeCurrent");
    if (!make_current ||
        !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(make_current), &module)) {
        std::fprintf(stderr, "boot-gl: the loaded OpenGL library has no wglMakeCurrent to bind the GL entry points to\n");
        return false;
    }
    char path[MAX_PATH] = "";
    GetModuleFileNameA(module, path, MAX_PATH);
    const size_t bound = f3d_gl_import_bind(gl_import_resolve, module);
    std::fprintf(stderr, "boot-gl: bound %lu of %lu opengl32 entry points to %s\n", (unsigned long)bound,
                 (unsigned long)f3d_gl_import_count(), path);
    return true;
}

// Points SDL at the bundled software OpenGL. Its opengl32.dll is loaded here first with its own folder searched, so
// the libgallium_wgl.dll it imports comes from the software folder too; SDL's later load of the same path takes this
// module. llvmpipe is asked for by name (Mesa reads GALLIUM_DRIVER with GetEnvironmentVariableA), so the D3D12 driver
// and its dxil.dll never load; a user's own GALLIUM_DRIVER stays.
static bool use_software_gl(std::string& library)
{
    char path[1024];
    if (!f3d_mesa_software_path(game_folder(), "opengl32.dll", path, sizeof path))
        return false;
    library = path;
    if (!GetEnvironmentVariableA("GALLIUM_DRIVER", nullptr, 0))
        SetEnvironmentVariableA("GALLIUM_DRIVER", "llvmpipe");
    SetEnvironmentVariableA("LIBGL_ALWAYS_SOFTWARE", "1");
    const int count = MultiByteToWideChar(CP_UTF8, 0, path, -1, nullptr, 0);
    std::wstring wide(count > 0 ? (size_t)count : 1, L'\0');
    if (count > 0)
        MultiByteToWideChar(CP_UTF8, 0, path, -1, wide.data(), count);
    // Held for the life of the process: the context and every bound entry point live in it.
    if (!LoadLibraryExW(wide.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH)) {
        std::fprintf(stderr, "boot-gl: cannot load %s (Windows error %lu)\n", path, (unsigned long)GetLastError());
        return false;
    }
    return SDL_SetHint(SDL_HINT_OPENGL_LIBRARY, path);
}
#else
static bool use_software_gl(std::string& library)
{
    library = "llvmpipe (LIBGL_ALWAYS_SOFTWARE=1)";
    SDL_setenv_unsafe("LIBGL_ALWAYS_SOFTWARE", "1", 1);
    return true;
}
#endif

// SDL's video subsystem, the window and its context, opened on the library SDL is pointed at. False with SDL's error
// when any step fails; what opened stays for close_gl_window.
static bool open_gl_window(const char* gameName, uint32_t width, uint32_t height, SDL_Window*& window,
                           SDL_GLContext& context, bool& video, bool& fullScreen)
{
    if (!video) {
        if (!SDL_Init(SDL_INIT_VIDEO))
            return false;
        video = true;
    }
    // Default (compatibility) context: the OpenGL backend draws without a vertex array object
    // outside Apple/GLES builds, which a core profile rejects.
#ifdef __ANDROID__
    // Android has OpenGL ES only (LUS USE_OPENGLES, shaders #version 300 es).
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
    // The game draws into framebuffers of its own, each with the depth image its draws need, and presents by drawing
    // their colour into the window. The window itself carries colour only: no depth or stencil image of window size.
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    fullScreen = false;
#if defined(__ANDROID__)
    // SDLActivity enters immersive mode and enables display cutouts on fullscreen creation.
    window = SDL_CreateWindow(gameName, (int)width, (int)height, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    fullScreen = true;
#else
    window = SDL_CreateWindow(gameName, (int)width, (int)height,
                              SDL_WINDOW_OPENGL | n64c_window_mode_flags(N64C_WIN_WINDOWED));
#endif
    if (window)
        context = SDL_GL_CreateContext(window);
    return window && context;
}

// Takes down what open_gl_window opened, the video subsystem last, so SDL unloads the OpenGL library and a reopen loads
// the one it is pointed at next. A window takes one pixel format for its life, so the reopen makes a new window.
static void close_gl_window(SDL_Window*& window, SDL_GLContext& context, bool& video)
{
    if (context) {
        (void)SDL_GL_MakeCurrent(window, nullptr);
        SDL_GL_DestroyContext(context);
        context = nullptr;
    }
    if (window) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }
    if (video) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        video = false;
    }
}

// The window and context are gone before the dialog, so the message is not hidden behind a black GL window.
static void show_gl_error(const char* text, bool headless)
{
    if (headless)
        return;
#ifdef _WIN32
    const int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    std::wstring wide(count > 0 ? (size_t)count : 1, L'\0');
    if (count > 0)
        MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), count);
    MessageBoxW(nullptr, wide.c_str(), L"MonkeyWars", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MonkeyWars", text, nullptr);
#endif
}

F3dWindow::~F3dWindow() { Destroy(); }

F3dContextScope F3dWindow::TryUseContext()
{
    return F3dContextScope::TryBind(mWindow, mContext, mLifecycle.IsPaused(), OnContextBindFailure, this);
}

void F3dWindow::SetLifecycleHook(LifecycleHook hook, void* user)
{
    mLifecycleHook = hook;
    mLifecycleUser = user;
}

bool SDLCALL F3dWindow::EventWatch(void* userdata, SDL_Event* event)
{
    if (!userdata || !event)
        return true;
    auto* self = static_cast<F3dWindow*>(userdata);
    self->mLifecycle.HandleEvent(event->type);
    return true;
}

void F3dWindow::DetachGl(void* user)
{
    auto* self = static_cast<F3dWindow*>(user);
    if (!self || !self->mWindow || !self->mContext)
        return;
    if (SDL_GL_GetCurrentContext() == self->mContext) {
        if (auto finish = reinterpret_cast<decltype(&glFinish)>(SDL_GL_GetProcAddress("glFinish")))
            finish();
        (void)SDL_GL_MakeCurrent(self->mWindow, nullptr);
    }
}

bool F3dWindow::RebindGl(void* user)
{
    auto* self = static_cast<F3dWindow*>(user);
    if (!self || !self->mWindow || !self->mContext)
        return false;
    SDL_Window* prevWindow = SDL_GL_GetCurrentWindow();
    SDL_GLContext prevContext = SDL_GL_GetCurrentContext();
    if (!SDL_GL_MakeCurrent(self->mWindow, self->mContext)) {
        SDL_GLContext current = SDL_GL_GetCurrentContext();
        if (current && current != self->mContext && SDL_GL_GetCurrentWindow() == self->mWindow) {
            self->mContext = current;
        } else {
            gl_call_failed("SDL_GL_MakeCurrent");
            return false;
        }
    }
    (void)SDL_GL_SetSwapInterval(self->mSwapInterval);
    int pixelW = 0, pixelH = 0;
    if (!SDL_GetWindowSizeInPixels(self->mWindow, &pixelW, &pixelH) || pixelW <= 0 || pixelH <= 0) {
        if (prevContext == self->mContext)
            (void)SDL_GL_MakeCurrent(nullptr, nullptr);
        else
            (void)SDL_GL_MakeCurrent(prevWindow, prevContext);
        return false;
    }
    self->mWidth = (uint32_t)pixelW;
    self->mHeight = (uint32_t)pixelH;
    self->mDrawableWidth = 0;
    self->mDrawableHeight = 0;
    self->PublishDrawable();
    if (auto viewport = reinterpret_cast<decltype(&glViewport)>(SDL_GL_GetProcAddress("glViewport")))
        viewport(0, 0, pixelW, pixelH);
    // Keep the rebound context current on the host thread so steady-state frames avoid per-tick MakeCurrent ping-pong.
    return true;
}

void F3dWindow::OnLifecyclePause(void* user)
{
    auto* self = static_cast<F3dWindow*>(user);
    if (!self)
        return;
    n64c_input_background_pause();
    if (self->mLifecycleHook)
        self->mLifecycleHook(self->mLifecycleUser, 1);
}

void F3dWindow::OnLifecycleResume(void* user)
{
    auto* self = static_cast<F3dWindow*>(user);
    if (!self)
        return;
    ResetFrameLayerTiming();
    n64c_input_background_resume();
    if (self->mLifecycleHook)
        self->mLifecycleHook(self->mLifecycleUser, 0);
}

void F3dWindow::OnLifecycleTerminating(void* user)
{
    auto* self = static_cast<F3dWindow*>(user);
    if (self)
        self->mIsRunning = false;
}

void F3dWindow::OnContextBindFailure(void* user)
{
    auto* self = static_cast<F3dWindow*>(user);
    if (self)
        self->mLifecycle.OnGlSurfaceLost();
}

void F3dWindow::Init(const char* gameName, const char*, bool startFullScreen, uint32_t width, uint32_t height,
                     int32_t, int32_t)
{
    // r_renderer and r_adapter: the registry lists what the machine offers and the choice resolves with a fallback
    // that ends at the software rasterizer, which Mesa serves through the same GL path.
    f3d_registry_build(&mRegistry, f3d_gpu_system_probe());
    f3d_registry_resolve(&mRegistry, mRendererChoice.c_str(), mAdapterChoice.c_str(), &mSelection);
    std::fprintf(stderr, "boot-gl: renderer choice %s adapter %s resolved to %s%s\n", mRendererChoice.c_str(),
                 mAdapterChoice.c_str(), f3d_renderer_name(mSelection.renderer),
                 mSelection.renderer_fell_back || mSelection.adapter_fell_back ? " (fell back)" : "");
    const bool softwareRequested = mSelection.renderer == F3D_RENDERER_SOFTWARE;
    // The software OpenGL: on x86_64 Windows Mesa's opengl32.dll in the software folder beside the game, when it is
    // there; on Linux and Android Mesa's llvmpipe through LIBGL_ALWAYS_SOFTWARE.
#if RAGE_GL_RUNTIME_IMPORT
    const bool softwareAvailable = software_gl_bundled();
#elif !defined(_WIN32)
    const bool softwareAvailable = true;
#else
    const bool softwareAvailable = false;
#endif
    // The system library opens first: a hardware driver is never replaced while it can run the renderer.
    F3dGlLibrary library = f3d_gl_first_library(softwareRequested, softwareAvailable);
    std::string softwareLibrary;
    if (library == F3D_GL_LIBRARY_SOFTWARE && !use_software_gl(softwareLibrary))
        library = F3D_GL_LIBRARY_SYSTEM;
    // The driver's strings are copied: a library that fails is unloaded before its name goes to the log and the dialog.
    std::string rendererText, versionText;
    const char *renderer = nullptr, *version = nullptr;
    for (;;) {
        const bool opened = open_gl_window(gameName, width, height, mWindow, mContext, mVideo, mFullScreen);
        if (!opened && !mVideo) {
            std::fprintf(stderr, "f3d window: SDL_Init: %s\n", SDL_GetError());
            std::exit(1);
        }
        renderer = version = nullptr;
        char missing[64] = "";
        F3dGlStatus gl_status = F3D_GL_OLD_VERSION;
        if (opened) {
            if (!SDL_GL_MakeCurrent(mWindow, mContext))
                gl_call_failed("SDL_GL_MakeCurrent");
            // Which GPU or software rasterizer serves the picture is part of every run log (perf and bug reports need it).
            if (auto getString = reinterpret_cast<decltype(&glGetString)>(SDL_GL_GetProcAddress("glGetString"))) {
                const char *r = reinterpret_cast<const char *>(getString(0x1F01));
                const char *v = reinterpret_cast<const char *>(getString(0x1F02));
                rendererText = r ? r : "";
                versionText = v ? v : "";
                renderer = r ? rendererText.c_str() : nullptr;
                version = v ? versionText.c_str() : nullptr;
                std::fprintf(stderr, "boot-gl: renderer=%s version=%s\n", renderer ? renderer : "?",
                             version ? version : "?");
            }
            // Refuse a host that cannot run the renderer before Fast3D makes its first GL call through a NULL pointer.
            gl_status = f3d_gl_check(renderer, version, gl_loader, nullptr, missing, sizeof missing);
        } else {
            std::fprintf(stderr, "boot-gl: no OpenGL context: %s\n", SDL_GetError());
        }
        const F3dGlStep step = f3d_gl_next_step(opened, gl_status, library, softwareAvailable);
        if (step == F3D_GL_STEP_RUN)
            break;
        if (step == F3D_GL_STEP_RETRY_SOFTWARE) {
            close_gl_window(mWindow, mContext, mVideo);
            if (use_software_gl(softwareLibrary)) {
                char line[1536];
                f3d_gl_format_fallback(opened, renderer, version, softwareLibrary.c_str(), line, sizeof line);
                std::fprintf(stderr, "%s\n", line);
                library = F3D_GL_LIBRARY_SOFTWARE;
                mSelection.renderer = F3D_RENDERER_SOFTWARE;
                mSelection.renderer_fell_back = true;
                continue;
            }
            // The bundle would not load: the system driver's refusal stands.
        }
        if (!opened) {
            std::fprintf(stderr, "f3d window: %s\n", SDL_GetError());
            std::exit(1);
        }
        char line[512], text[1024];
        f3d_gl_format_log(gl_status, renderer, version, missing, line, sizeof line);
        std::fprintf(stderr, "%s\n", line);
        if (g_gl_known_hook)
            g_gl_known_hook(renderer ? renderer : "", version ? version : "");
#ifdef _WIN32
        constexpr bool windows = true;
#else
        constexpr bool windows = false;
#endif
        f3d_gl_format_error(gl_status, renderer, version, missing, windows, text, sizeof text);
        // The window and context go before the dialog; SDL's video stays up for its message box.
        if (mContext)
            SDL_GL_DestroyContext(mContext);
        if (mWindow)
            SDL_DestroyWindow(mWindow);
        mContext = nullptr;
        mWindow = nullptr;
        show_gl_error(text, mHeadless);
        std::fflush(stderr);
        std::exit(1);
    }
    f3d_registry_note_active(&mRegistry, F3D_RENDERER_OPENGL, renderer);
    // The crash report names the GPU from here on, whatever fails next.
    if (g_gl_known_hook)
        g_gl_known_hook(renderer ? renderer : "", version ? version : "");
    if (const char *layer = f3d_gl_translation_layer(renderer, version))
        std::fprintf(stderr, "boot-gl: OpenGL is served through %s\n", layer);
#ifdef _WIN32
    require_mesa_bundle(renderer);
#endif
#if RAGE_GL_RUNTIME_IMPORT
    // Every GL call of the renderer and GLEW goes through these thunks: bound before the first one.
    if (!bind_gl_imports())
        std::exit(1);
#endif
    if (!n64c_input_start(mWindow, mHeadless)) {
        std::fprintf(stderr, "f3d input: %s\n", SDL_GetError());
        std::exit(1);
    }
    RefreshDisplays();
    // Whether the swap can wait for the display at all is learned once here, while the interval is still ours to set
    // (the read-back is the truth: a driver without it fails the request). Nothing asks the driver again.
    int interval = 0;
    SDL_GL_SetSwapInterval(1);
    mVsyncAvailable = SDL_GL_GetSwapInterval(&interval) && interval != 0;
    // Adaptive vsync (interval -1) is the swap a variable refresh display wants: learned the same way, once.
    mAdaptiveAvailable = SDL_GL_SetSwapInterval(-1) && SDL_GL_GetSwapInterval(&interval) && interval == -1;
    int profile_mask = 0;
    const bool is_es = SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile_mask) &&
                       profile_mask == SDL_GL_CONTEXT_PROFILE_ES;
    mSealWindowAlpha = is_es || ((SDL_GetWindowFlags(mWindow) & SDL_WINDOW_TRANSPARENT) != 0);
    // The port's VI paces presentation; a vsync wait per flip would hold back the guest clock.
    mVsyncEnabled = false;
    mSwapInterval = 0;
    if (!SDL_GL_SetSwapInterval(0))
        gl_call_failed("SDL_GL_SetSwapInterval");
    mWidth = width;
    mHeight = height;
    mMode = mFullScreen ? N64C_WIN_FULLSCREEN : N64C_WIN_WINDOWED;
    if (!startFullScreen && !mFullScreen) {
        mWindowedWidth = (int)width;
        mWindowedHeight = (int)height;
    }
    if (startFullScreen && !mFullScreen) {
        std::string error;
        if (!SetMode(N64C_WIN_FULLSCREEN, width, height, error)) {
            std::fprintf(stderr, "f3d window: %s\n", error.c_str());
            std::exit(1);
        }
    }
    PublishDrawable();
    const F3dLifecycleOps lifecycleOps = {
        DetachGl,
        RebindGl,
        OnLifecyclePause,
        OnLifecycleResume,
        OnLifecycleTerminating,
    };
    mLifecycle.Configure(lifecycleOps, this);
    mEventWatchAdded = SDL_AddEventWatch(F3dWindow::EventWatch, this);
}

void F3dWindow::Close() { mIsRunning = false; }
void F3dWindow::SetKeyboardCallbacks(bool (*)(int), bool (*)(int), void (*)()) {}
void F3dWindow::SetMouseCallbacks(bool (*)(int), bool (*)(int)) {}
void F3dWindow::SetFullscreenChangedCallback(void (*onFullscreenChanged)(bool))
{
    mOnFullscreenChanged = onFullscreenChanged;
}
void F3dWindow::SetFullscreen(bool fullscreen)
{
    if (fullscreen == mFullScreen)
        return;
    std::string error;
    SetMode(fullscreen ? N64C_WIN_FULLSCREEN : N64C_WIN_WINDOWED, mWidth, mHeight, error);
}
void F3dWindow::GetActiveWindowRefreshRate(uint32_t* refreshRate)
{
    const SDL_DisplayMode* mode = mWindow ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(mWindow)) : nullptr;
    *refreshRate = f3d_refresh_hz(mode ? mode->refresh_rate : 0.0f);
}
void F3dWindow::SetCursorVisibility(bool visible) { visible ? SDL_ShowCursor() : SDL_HideCursor(); }
void F3dWindow::SetMousePos(int32_t, int32_t) {}
void F3dWindow::GetMousePos(int32_t* x, int32_t* y) { *x = *y = 0; }
void F3dWindow::GetMouseDelta(int32_t* x, int32_t* y) { *x = *y = 0; }
void F3dWindow::GetMouseWheel(float* x, float* y) { *x = *y = 0; }
bool F3dWindow::GetMouseState(uint32_t) { return false; }
void F3dWindow::SetMouseCapture(bool) {}
bool F3dWindow::IsMouseCaptured() { return false; }
void F3dWindow::GetOutputDimensions(uint32_t* width, uint32_t* height) const
{
    int w = (int)mWidth, h = (int)mHeight;
    if (mWindow && !SDL_GetWindowSizeInPixels(mWindow, &w, &h))
        w = h = 0;
    *width = (uint32_t)std::max(0, w);
    *height = (uint32_t)std::max(0, h);
}
// The interpreter's projection, UI and presentation always use the drawable.
void F3dWindow::GetDimensions(uint32_t* width, uint32_t* height, int32_t* posX, int32_t* posY)
{
    GetOutputDimensions(width, height);
    // Fit the render target to the chosen aspect ratio inside the window (AUTO uses the full drawable).
    const FitSize base = FitRenderSize(*width, *height);
    const PresentRect fit = FitAspectRect(base.width, base.height, mAspectRatio);
    *width = std::max<uint32_t>(1, fit.width);
    *height = std::max<uint32_t>(1, fit.height);
    *posX = *posY = 0;
}
static bool Step(bool ok, const char* what, std::string& error)
{
    if (!ok)
        error = std::string(what) + ": " + SDL_GetError();
    return ok;
}
bool F3dWindow::Resize(int width, int height, std::string& error)
{
    return Step(SDL_SetWindowSize(mWindow, width, height), "set the window size", error) &&
           Step(SDL_SyncWindow(mWindow), "wait for the window size", error);
}

void F3dWindow::Place(int x, int y)
{
    // Wayland leaves top-level placement to the compositor.
    if (!SDL_SetWindowPosition(mWindow, x, y))
        std::fprintf(stderr, "f3d window: warning: place the window: %s\n", SDL_GetError());
    else if (!SDL_SyncWindow(mWindow))
        std::fprintf(stderr, "f3d window: warning: wait for the window position: %s\n", SDL_GetError());
}

bool F3dWindow::ApplyMode(int mode, int width, int height, SDL_DisplayID display,
                          int x, int y, bool leaving_fullscreen, std::string& error)
{
    const bool offscreen = SDL_strcmp(SDL_GetCurrentVideoDriver(), "offscreen") == 0;
    SDL_WindowFlags flags = n64c_window_mode_flags(mode);
    if (mode == N64C_WIN_BORDERLESS)
        flags |= SDL_WINDOW_RESIZABLE;
    SDL_Rect desktop{};
    if (mode == N64C_WIN_BORDERLESS &&
        !Step(SDL_GetDisplayBounds(display, &desktop), "read the desktop bounds", error))
        return false;

    if ((SDL_GetWindowFlags(mWindow) & SDL_WINDOW_FULLSCREEN) &&
        (!Step(SDL_SetWindowFullscreen(mWindow, false), "leave fullscreen", error) ||
         !Step(SDL_SyncWindow(mWindow), "wait to leave fullscreen", error)))
        return false;

    if (mode == N64C_WIN_WINDOWED &&
        (SDL_GetWindowFlags(mWindow) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_MAXIMIZED))) {
        (void)SDL_RestoreWindow(mWindow);
        (void)SDL_SyncWindow(mWindow);
    }

    if (!Step(SDL_SetWindowBordered(mWindow, !(flags & SDL_WINDOW_BORDERLESS)), "set the window border", error) ||
        !Step(SDL_SetWindowResizable(mWindow, (flags & SDL_WINDOW_RESIZABLE) != 0), "set window resizability", error))
        return false;

    if (flags & SDL_WINDOW_FULLSCREEN) {
        // Desktop fullscreen covers the display the window is on, so the window goes there first.
        if (SDL_GetDisplayForWindow(mWindow) != display)
            Place(x, y);
        if (!Step(SDL_SetWindowFullscreenMode(mWindow, nullptr), "use desktop fullscreen", error) ||
            !Step(SDL_SetWindowFullscreen(mWindow, true), "enter desktop fullscreen", error) ||
            !Step(SDL_SyncWindow(mWindow), "wait for desktop fullscreen", error))
            return false;
        if (!(SDL_GetWindowFlags(mWindow) & SDL_WINDOW_FULLSCREEN) || SDL_GetWindowFullscreenMode(mWindow)) {
            error = "the window did not enter desktop fullscreen";
            return false;
        }
    } else {
        if (flags & SDL_WINDOW_BORDERLESS) {
            x = desktop.x;
            y = desktop.y;
            width = desktop.w;
            height = desktop.h;
        } else if (!offscreen && (SDL_WINDOWPOS_ISCENTERED(x) || SDL_WINDOWPOS_ISCENTERED(y))) {
            SDL_Rect usable{};
            if (!SDL_GetDisplayUsableBounds(display, &usable))
                (void)SDL_GetDisplayBounds(display, &usable);
            if (usable.w > 0 && usable.h > 0) {
                int bt = 0, bl = 0, bb = 0, br = 0;
                (void)SDL_GetWindowBordersSize(mWindow, &bt, &bl, &bb, &br);
                const N64cWindowRect fit = n64c_windowed_fit(width, height, mWindowedWidth, mWindowedHeight,
                                                             usable.x, usable.y, usable.w, usable.h,
                                                             bt, bl, bb, br, leaving_fullscreen ? 1 : 0);
                width = fit.w;
                height = fit.h;
                x = fit.x;
                y = fit.y;
            }
        }
        if (!Resize(width, height, error))
            return false;
        Place(x, y);
        if (!offscreen) {
            (void)SDL_ShowWindow(mWindow);
            (void)SDL_RaiseWindow(mWindow);
        }
    }

    const SDL_WindowFlags modeMask = offscreen ? SDL_WINDOW_FULLSCREEN :
        SDL_WINDOW_FULLSCREEN | SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE;
    if ((SDL_GetWindowFlags(mWindow) & modeMask) != (flags & modeMask)) {
        error = "the window did not take the requested mode flags";
        return false;
    }
    int pixelWidth, pixelHeight;
    if (!Step(SDL_GetWindowSizeInPixels(mWindow, &pixelWidth, &pixelHeight), "read the drawable size", error))
        return false;
    if (pixelWidth <= 0 || pixelHeight <= 0) {
        error = "the drawable has no size";
        return false;
    }
    return true;
}
bool F3dWindow::SetMode(int mode, uint32_t width, uint32_t height, std::string& error)
{
    if (!mWindow) {
        error = "the window is not open";
        return false;
    }
    if (!n64c_window_mode_flags(mode)) {
        error = "window mode " + std::to_string(mode) + " is not 0, 1 or 2";
        return false;
    }
    if (width == 0 || height == 0 || width > INT_MAX || height > INT_MAX) {
        error = "window size " + std::to_string(width) + "x" + std::to_string(height) +
                (width == 0 || height == 0 ? " is empty" : " exceeds SDL's integer range");
        return false;
    }
    const SDL_DisplayID current = SDL_GetDisplayForWindow(mWindow);
    if (!Step(current != 0, "find the window's display", error))
        return false;
    // Fullscreen and Borderless Window cover the selected monitor. Windowed stays on the display it is on.
    const SDL_DisplayID display = TargetDisplay(mode, current);
    const int centered = (int)SDL_WINDOWPOS_CENTERED_DISPLAY(display);
    int priorX = (int)SDL_WINDOWPOS_CENTERED_DISPLAY(current), priorY = priorX;
    int priorWidth = (int)mWidth, priorHeight = (int)mHeight;
    if (!Step(SDL_GetWindowSize(mWindow, &priorWidth, &priorHeight), "read the previous window size", error))
        return false;
    if (mMode == N64C_WIN_WINDOWED) {
        if (!Step(SDL_GetWindowPosition(mWindow, &priorX, &priorY), "read the window position", error))
            return false;
        if (priorWidth > 0 && priorHeight > 0) {
            mWindowedWidth = priorWidth;
            mWindowedHeight = priorHeight;
        }
    }

    const bool leaving_fullscreen = mMode != N64C_WIN_WINDOWED && mode == N64C_WIN_WINDOWED;
    if (ApplyMode(mode, (int)width, (int)height, display, centered, centered, leaving_fullscreen, error)) {
        mMode = mode;
        mFullScreen = mode != N64C_WIN_WINDOWED;
        if (mode == N64C_WIN_WINDOWED) {
            int realizedW = 0, realizedH = 0;
            if (SDL_GetWindowSize(mWindow, &realizedW, &realizedH) && realizedW > 0 && realizedH > 0) {
                mWindowedWidth = realizedW;
                mWindowedHeight = realizedH;
            }
        }
        RefreshDisplays();
        PublishDrawable();
        return true;
    }
    std::string rollbackError;
    if (!ApplyMode(mMode, priorWidth, priorHeight, current, priorX, priorY, false, rollbackError))
        error += ". Restore window: " + rollbackError;
    PublishDrawable();
    return false;
}
bool F3dWindow::SetRenderScale(int percent, std::string& error)
{
    const bool supported = n64c_world_scale_valid(percent);
    if (!supported) {
        error = "render scale " + std::to_string(percent) + "% is unsupported";
        return false;
    }
    mRenderScale = percent;
    return true;
}
bool F3dWindow::SetDisplay(int mode, uint32_t width, uint32_t height, int percent, std::string& error)
{
    const int priorScale = mRenderScale;
    if (!SetRenderScale(percent, error))
        return false;
    if (mWindow && mode == mMode) {
        int currentWidth, currentHeight;
        if (!Step(SDL_GetWindowSizeInPixels(mWindow, &currentWidth, &currentHeight), "read the drawable size", error)) {
            mRenderScale = priorScale;
            return false;
        }
        if (currentWidth <= 0 || currentHeight <= 0) {
            error = "the drawable has no size";
            mRenderScale = priorScale;
            return false;
        }
        if (mode != N64C_WIN_WINDOWED || (width == (uint32_t)currentWidth && height == (uint32_t)currentHeight))
            return true;
    }
    if (SetMode(mode, width, height, error))
        return true;
    mRenderScale = priorScale;
    return false;
}
int F3dWindow::EffectiveRenderScale() const
{
    return mRenderScale;
}
void F3dWindow::SetDimensions(uint32_t width, uint32_t height, int32_t, int32_t)
{
    if (mWindow)
        SDL_SetWindowSize(mWindow, (int)width, (int)height);
    mWidth = width;
    mHeight = height;
}
Ship::WindowRect F3dWindow::GetPrimaryMonitorRect()
{
    SDL_Rect r = {0, 0, (int)mWidth, (int)mHeight};
    SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &r);
    return {r.x, r.y, r.x + r.w, r.y + r.h};
}
void F3dWindow::RefreshDisplays()
{
    f3d_display_enumerate(&mDisplays);
    const int index = f3d_display_resolve(&mDisplays, mMonitor);
    if (index >= 0)
        f3d_display_modes(mDisplays.display[index].id, &mModes);
    else
        mModes = F3dModeList{};
}

SDL_DisplayID F3dWindow::TargetDisplay(int mode, SDL_DisplayID current)
{
    if (mode == N64C_WIN_WINDOWED)
        return current;
    RefreshDisplays();
    const int index = f3d_display_resolve(&mDisplays, mMonitor);
    if (index >= 0)
        return (SDL_DisplayID)mDisplays.display[index].id;
    return current;
}

bool F3dWindow::SetMonitor(int index, std::string& error)
{
    if (index < 0) {
        error = "monitor " + std::to_string(index) + " is not a display index";
        return false;
    }
    const int prior = mMonitor;
    mMonitor = index;
    if (!mWindow || mMode == N64C_WIN_WINDOWED) {
        RefreshDisplays();
        return true;
    }
    const SDL_DisplayID current = SDL_GetDisplayForWindow(mWindow);
    if (prior == index && current && TargetDisplay(mMode, current) == current)
        return true;
    int width = 0, height = 0;
    if (!Step(SDL_GetWindowSize(mWindow, &width, &height), "read the window size", error) ||
        !SetMode(mMode, (uint32_t)std::max(1, width), (uint32_t)std::max(1, height), error)) {
        mMonitor = prior;
        RefreshDisplays();
        return false;
    }
    return true;
}

void F3dWindow::PublishDrawable()
{
    uint32_t width, height;
    GetOutputDimensions(&width, &height);
    if (width == mDrawableWidth && height == mDrawableHeight)
        return;
    mDrawableWidth = width;
    mDrawableHeight = height;
    n64c_menu_drawable_size(width, height);
}

void F3dWindow::FollowDisplay(SDL_DisplayID display)
{
    SDL_Rect bounds{};
    int width, height;
    if (!SDL_GetDisplayBounds(display, &bounds) || !SDL_GetWindowSize(mWindow, &width, &height))
        return;
    if (mMode == N64C_WIN_BORDERLESS) {
        std::string error;
        if ((width != bounds.w || height != bounds.h) && !Resize(bounds.w, bounds.h, error))
            std::fprintf(stderr, "f3d window: %s\n", error.c_str());
        int x, y;
        if (SDL_GetWindowPosition(mWindow, &x, &y) && (x != bounds.x || y != bounds.y))
            Place(bounds.x, bounds.y);
    } else if ((width != bounds.w || height != bounds.h) &&
               (SDL_GetWindowFlags(mWindow) & SDL_WINDOW_FULLSCREEN)) {
        // Reapply desktop fullscreen on drivers that still report the old dimensions.
        if (!SDL_SetWindowFullscreenMode(mWindow, nullptr) || !SDL_SyncWindow(mWindow))
            std::fprintf(stderr, "f3d window: refresh desktop fullscreen: %s\n", SDL_GetError());
    }
}

void F3dWindow::HandleEvents()
{
    SDL_Event event;
    const SDL_WindowID window = mWindow ? SDL_GetWindowID(mWindow) : 0;
    bool resized = false, display_changed = false;
    while (SDL_PollEvent(&event)) {
        if ((event.type == SDL_EVENT_WINDOW_RESIZED || event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
             event.type == SDL_EVENT_WINDOW_RESTORED || event.type == SDL_EVENT_WINDOW_EXPOSED) &&
            event.window.windowID == window)
            resized = true;
        if (event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED && event.window.windowID == window)
            display_changed = true;
        if ((event.type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED || event.type == SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED) &&
            mWindow && event.display.displayID == SDL_GetDisplayForWindow(mWindow))
            display_changed = true;
        if ((event.type == SDL_EVENT_AUDIO_DEVICE_ADDED || event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED) &&
            !event.adevice.recording && g_audio_device_hook)
            g_audio_device_hook(event.type == SDL_EVENT_AUDIO_DEVICE_ADDED ? 1 : 0, (uint32_t)event.adevice.which);
        n64c_input_event(&event);
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
            event.type == SDL_EVENT_TERMINATING)
            mIsRunning = false;
    }
    if (mLifecycle.IsResumePending())
        (void)mLifecycle.CompleteResume();
    if (!mLifecycle.IsPaused()) {
        if (display_changed && mMode != N64C_WIN_WINDOWED && mWindow)
            FollowDisplay(SDL_GetDisplayForWindow(mWindow));
        if (resized || display_changed)
            PublishDrawable();
    }
    if (n64c_wake_requested()) // SIGTERM or SIGINT: the same close as the window's (docs/Quit.md)
        mIsRunning = false;
    if (!mLifecycle.IsPaused())
        n64c_input_update();
}
bool F3dWindow::IsFrameReady() { return !mLifecycle.IsPaused(); } // the port's VI paces frames
void F3dWindow::SwapBuffersBegin()
{
    if (!mWindow || mLifecycle.IsPaused())
        return;
    DrawFrameLayer(mWindow);
    // Composited RGBA window surfaces (OpenGL ES / transparent windows) read alpha at swap (f3d_opaque_alpha.h).
    // When scanout already wrote opaque alpha 1.0 across the drawable (single-pass shader blit + alpha-preserving
    // overlays), skip the extra full-screen masked clear RMW and its synchronous GL state queries.
    const bool seal_alpha = mSealWindowAlpha && !mPresentedAlphaOpaque;
    mPresentedAlphaOpaque = false;
    if (seal_alpha) {
        static bool reported_alpha = false;
        if (!N64c::OpaqueAlpha(N64c::OpaqueAlphaGlCurrent()) && !reported_alpha) {
            reported_alpha = true;
            std::fprintf(stderr, "boot-gl: the window alpha cannot be made opaque: a GL entry point is missing\n");
        }
    }
    if (!SDL_GL_SwapWindow(mWindow)) {
        gl_call_failed("SDL_GL_SwapWindow");
        mLifecycle.OnGlSurfaceLost();
    }
}
void F3dWindow::SwapBuffersEnd() {}
double F3dWindow::GetTime() { return (double)SDL_GetTicksNS() / 1e9; }
int F3dWindow::GetTargetFps() { return (int)mTargetFps; }
void F3dWindow::SetTargetFps(int fps) { mTargetFps = (uint32_t)fps; }
void F3dWindow::SetMaxFrameLatency(int) {}
const char* F3dWindow::GetKeyName(int scancode) { return SDL_GetScancodeName((SDL_Scancode)scancode); }
bool F3dWindow::CanDisableVsync() { return true; }
int F3dWindow::SetVsync(bool on, bool adaptive)
{
    if (!mWindow || (on && !mVsyncAvailable))
        return 0;
    int interval = 0;
    if (on && adaptive && mAdaptiveAvailable) {
        // Adaptive first; a driver that refuses it at this moment still waits for the display.
        SDL_GL_SetSwapInterval(-1);
        if (!SDL_GL_GetSwapInterval(&interval) || interval != -1)
            SDL_GL_SetSwapInterval(1);
    } else {
        SDL_GL_SetSwapInterval(on ? 1 : 0);
    }
    interval = 0;
    if (!SDL_GL_GetSwapInterval(&interval))
        interval = 0;
    mSwapInterval = interval < 0 ? -1 : interval != 0 ? 1 : 0;
    mVsyncEnabled = mSwapInterval != 0;
    return mSwapInterval == -1 ? 2 : mSwapInterval;
}
bool F3dWindow::IsRunning() { return mIsRunning; }
void F3dWindow::Destroy()
{
    if (mEventWatchAdded) {
        SDL_RemoveEventWatch(F3dWindow::EventWatch, this);
        mEventWatchAdded = false;
    }
    mLifecycleHook = nullptr;
    mLifecycleUser = nullptr;
    n64c_input_stop();
#ifdef _WIN32
    const bool unloadDriver = mVideo; // Mesa's D3D12 driver must release its device before the process ends
#else
    const bool unloadDriver = false;
#endif
    F3dReleaseDisplay(mWindow, mContext, unloadDriver);
    mContext = nullptr;
    mWindow = nullptr;
    mVideo = false;
}
bool F3dWindow::IsFullscreen() { return mFullScreen; }
} // namespace N64c
