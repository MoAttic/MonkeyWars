// SPDX-License-Identifier: GPL-3.0-or-later
// The port's window for the Fast3D renderer: one SDL3 window with an OpenGL context.
// It replaces LUS's SDL backend and Fast3dWindow, which wire in LUS's GUI and debugger windows;
// the port drives the interpreter itself and has no GUI layer. Input stays with the port's own
// controller code, so the keyboard and mouse hooks are inert.
#pragma once
#include "fast/backends/gfx_window_manager_api.h"
#include "f3d_context.h"
#include "f3d_lifecycle.h"
#include "f3d_frame_layer.h"
#include "f3d_display.h"
#include "f3d_gpu_registry.h"
#include <SDL3/SDL.h>
#include <string>

namespace N64c {
class F3dWindow final : public Fast::GfxWindowBackend {
  public:
    ~F3dWindow() override;
    F3dContextScope UseContext() const { return F3dContextScope(mWindow, mContext); }
    F3dContextScope TryUseContext();
    using LifecycleHook = void (*)(void*, int);
    void SetLifecycleHook(LifecycleHook hook, void* user);
    bool IsPaused() const { return mLifecycle.IsPaused(); }
    uint64_t LifecycleEpoch() const { return mLifecycle.Epoch(); }
    void BindContext(bool bind)
    {
        if (!mWindow || !mContext || (bind && IsPaused()))
            return;
        if (!bind && SDL_GL_GetCurrentContext() != mContext)
            return;
        SDL_Window* target_window = bind ? mWindow : nullptr;
        SDL_GLContext target_context = bind ? mContext : nullptr;
        if (SDL_GL_GetCurrentWindow() != target_window || SDL_GL_GetCurrentContext() != target_context) {
            if (!SDL_GL_MakeCurrent(target_window, target_context)) {
                std::fprintf(stderr, "f3d context: %s\n", SDL_GetError());
                OnContextBindFailure(this);
            }
        }
    }
    // The host made the window with no display: no live input devices (n64c_input_start).
    void SetHeadless(bool headless) { mHeadless = headless; }
    void Init(const char* gameName, const char* apiName, bool startFullScreen, uint32_t width, uint32_t height,
              int32_t posX, int32_t posY) override;
    void Close() override;
    void SetKeyboardCallbacks(bool (*onKeyDown)(int), bool (*onKeyUp)(int), void (*onAllKeysUp)()) override;
    void SetMouseCallbacks(bool (*onMouseButtonDown)(int), bool (*onMouseButtonUp)(int)) override;
    void SetFullscreenChangedCallback(void (*onFullscreenChanged)(bool)) override;
    void SetFullscreen(bool fullscreen) override;
    void GetActiveWindowRefreshRate(uint32_t* refreshRate) override;
    void SetCursorVisibility(bool visible) override;
    void SetMousePos(int32_t posX, int32_t posY) override;
    void GetMousePos(int32_t* x, int32_t* y) override;
    void GetMouseDelta(int32_t* x, int32_t* y) override;
    void GetMouseWheel(float* x, float* y) override;
    bool GetMouseState(uint32_t btn) override;
    void SetMouseCapture(bool capture) override;
    bool IsMouseCaptured() override;
    void GetDimensions(uint32_t* width, uint32_t* height, int32_t* posX, int32_t* posY) override;
    void SetDimensions(uint32_t width, uint32_t height, int32_t posX, int32_t posY) override;
    Ship::WindowRect GetPrimaryMonitorRect() override;
    void HandleEvents() override;
    bool IsFrameReady() override;
    void SwapBuffersBegin() override;
    void SwapBuffersEnd() override;
    double GetTime() override;
    int GetTargetFps() override;
    void SetTargetFps(int fps) override;
    void SetMaxFrameLatency(int latency) override;
    const char* GetKeyName(int scancode) override;
    bool CanDisableVsync() override;
    bool IsRunning() override;
    void Destroy() override;
    bool IsFullscreen() override;
    // The options screen: N64C_WIN_* (n64c_menu.h), the render scale in percent.
    // The setters return false with the reason in error and leave the window as it was.
    bool SetMode(int mode, uint32_t width, uint32_t height, std::string& error);
    bool SetRenderScale(int percent, std::string& error);
    // Mode and scale together: both take, or the window is back at its prior mode, size and scale.
    bool SetDisplay(int mode, uint32_t width, uint32_t height, int percent, std::string& error);
    int RenderScale() const { return mRenderScale; }
    void SetAspectRatio(int mode) { mAspectRatio = mode; }
    int AspectRatio() const { return mAspectRatio; }
    // r_display: the monitor Fullscreen and Borderless Window cover. Windowed mode ignores it, so the window stays
    // wherever the user dragged it. A monitor that is not connected falls back to the primary. Switching while in
    // Fullscreen or Borderless Window moves the window onto the monitor and reads its modes again.
    bool SetMonitor(int index, std::string& error);
    int Monitor() const { return mMonitor; }
    const F3dDisplayList& Displays() const { return mDisplays; }
    const F3dModeList& Modes() const { return mModes; }
    // r_renderer and r_adapter, read once in Init: set before the window opens.
    void SetBackendChoice(const std::string& renderer, const std::string& adapter)
    {
        mRendererChoice = renderer;
        mAdapterChoice = adapter;
    }
    const F3dRegistry& Registry() const { return mRegistry; }
    const F3dSelection& Selection() const { return mSelection; }
    // The selected world scale, stored separately from drawable dimensions.
    int EffectiveRenderScale() const;
    // The buffer swap waits for the display (on) or not, adaptively when asked and the driver has it (interval -1, else
    // 1). Returns the mode the context really has afterwards: 0 off, 1 vsync, 2 adaptive.
    int SetVsync(bool on, bool adaptive);
    // The driver offers adaptive vsync (a variable refresh display's swap): learned once in Init.
    bool AdaptiveAvailable() const { return mAdaptiveAvailable; }
    // The driver can make the swap wait for the display: learned once in Init, never by changing the interval again.
    bool VsyncAvailable() const { return mVsyncAvailable; }
    void GetOutputDimensions(uint32_t* width, uint32_t* height) const; // the window's own pixels, whatever the scale
    bool SealsWindowAlpha() const { return mSealWindowAlpha; }
    void SetPresentedAlphaOpaque(bool opaque) { mPresentedAlphaOpaque = opaque; }

  private:
    static bool SDLCALL EventWatch(void* userdata, SDL_Event* event);
    static void DetachGl(void* user);
    static bool RebindGl(void* user);
    static void OnLifecyclePause(void* user);
    static void OnLifecycleResume(void* user);
    static void OnLifecycleTerminating(void* user);
    static void OnContextBindFailure(void* user);
    bool ApplyMode(int mode, int width, int height, SDL_DisplayID display,
                   int x, int y, bool leaving_fullscreen, std::string& error);
    bool Resize(int width, int height, std::string& error);
    void Place(int x, int y);
    void FollowDisplay(SDL_DisplayID display);
    void PublishDrawable();
    void RefreshDisplays();
    SDL_DisplayID TargetDisplay(int mode, SDL_DisplayID current);
    F3dLifecycle mLifecycle{};
    LifecycleHook mLifecycleHook = nullptr;
    void* mLifecycleUser = nullptr;
    bool mEventWatchAdded = false;
    int mMonitor = 0;                             // r_display
    F3dDisplayList mDisplays{};
    F3dModeList mModes{};                         // the modes of the monitor the window covers
    std::string mRendererChoice = "auto", mAdapterChoice = "auto";
    F3dRegistry mRegistry{};
    F3dSelection mSelection{};
    int mRenderScale = 100;
    int mAspectRatio = 0;                         // N64C_ASPECT_* in force
    int mMode = 0;                                // N64C_WIN_* in force
    SDL_Window* mWindow = nullptr;
    SDL_GLContext mContext = nullptr;
    bool mHeadless = false;
    bool mVideo = false;                          // Init started SDL's video subsystem
    bool mAdaptiveAvailable = false;              // the driver took swap interval -1 and read it back in Init
    int mSwapInterval = 0;                        // the interval the context has: 0, 1 or -1
    bool mVsyncAvailable = false;                // the driver can wait for the display (read back in Init)
    bool mSealWindowAlpha = false;                // true on composited RGBA surfaces (GLES / transparent window)
    bool mPresentedAlphaOpaque = false;           // true when the frame's scanout already wrote alpha 1 across FBO 0
    uint32_t mWidth = 0, mHeight = 0;
    uint32_t mDrawableWidth = 0, mDrawableHeight = 0;
    int mWindowedWidth = 0, mWindowedHeight = 0;
};
} // namespace N64c
