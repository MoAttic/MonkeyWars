// SPDX-License-Identifier: GPL-3.0-or-later
// Mobile and window lifecycle state machine for Fast3D.
// Synchronous SDL_AddEventWatch notifications transition into background before
// Android tears down the EGL surface, gating GL calls, detaching the context,
// pausing audio, and clearing held input. Returning to foreground rebinds the
// GL context, refreshes viewport and drawable dimensions, and resumes cleanly.
#pragma once
#include <SDL3/SDL.h>
#include <cstdint>
#include <mutex>

namespace N64c {
struct F3dLifecycleOps {
    void (*detach_gl)(void* user) = nullptr;
    bool (*rebind_gl)(void* user) = nullptr;
    void (*on_pause)(void* user) = nullptr;
    void (*on_resume)(void* user) = nullptr;
    void (*on_terminating)(void* user) = nullptr;
};

class F3dLifecycle final {
  public:
    F3dLifecycle() = default;
    F3dLifecycle(F3dLifecycleOps ops, void* user) : mOps(ops), mUser(user) {}

    void Configure(F3dLifecycleOps ops, void* user)
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mOps = ops;
        mUser = user;
    }

    // Called synchronously from SDL_AddEventWatch on mobile lifecycle events.
    // Returns true if the event was a lifecycle event handled by this state machine.
    bool HandleEvent(Uint32 type)
    {
        switch (type) {
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
        case SDL_EVENT_DID_ENTER_BACKGROUND:
            EnterBackground();
            return true;
        case SDL_EVENT_WILL_ENTER_FOREGROUND:
            PrepareForeground();
            return true;
        case SDL_EVENT_DID_ENTER_FOREGROUND:
            MarkForegroundReady();
            return true;
        case SDL_EVENT_TERMINATING:
            EnterTerminating();
            return true;
        default:
            return false;
        }
    }

    // Complete a pending foreground transition on the window thread outside SDL's event watch lock.
    // Returns true when GL is active and ready for rendering.
    bool CompleteResume()
    {
        F3dLifecycleOps ops;
        void* user = nullptr;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            if (mTerminating || mBackgrounded)
                return false;
            if (!mGlPaused && !mResumePending)
                return true;
            ops = mOps;
            user = mUser;
        }

        const bool rebound = !ops.rebind_gl || ops.rebind_gl(user);
        if (!rebound)
            return false;

        bool fireResume = false;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            if (mTerminating || mBackgrounded)
                return false;
            mGlPaused = false;
            mResumePending = false;
            ++mEpoch;
            if (mPausedNotified) {
                mPausedNotified = false;
                ++mResumeCount;
                fireResume = true;
            }
            ops = mOps;
            user = mUser;
        }
        if (fireResume && ops.on_resume)
            ops.on_resume(user);
        return true;
    }

    // Called when SDL_GL_MakeCurrent or SDL_GL_SwapWindow fails transiently (for example, surface loss).
    void OnGlSurfaceLost()
    {
        F3dLifecycleOps ops;
        void* user = nullptr;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            mGlPaused = true;
            if (!mBackgrounded && !mTerminating)
                mResumePending = true;
            ++mEpoch;
            ops = mOps;
            user = mUser;
        }
        if (ops.detach_gl)
            ops.detach_gl(user);
    }

    bool IsBackgrounded() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mBackgrounded;
    }

    bool IsGlPaused() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mGlPaused;
    }

    bool IsPaused() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mBackgrounded || mGlPaused || mTerminating;
    }

    bool IsResumePending() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mResumePending && !mBackgrounded && !mTerminating;
    }

    bool IsTerminating() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mTerminating;
    }

    uint64_t Epoch() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mEpoch;
    }

    uint64_t PauseCount() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mPauseCount;
    }

    uint64_t ResumeCount() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mResumeCount;
    }

  private:
    void EnterBackground()
    {
        F3dLifecycleOps ops;
        void* user = nullptr;
        bool firePause = false;
        bool needDetach = false;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            needDetach = !mGlPaused;
            mBackgrounded = true;
            mGlPaused = true;
            mResumePending = false;
            if (!mPausedNotified) {
                mPausedNotified = true;
                ++mPauseCount;
                ++mEpoch;
                firePause = true;
            }
            ops = mOps;
            user = mUser;
        }
        if (needDetach && ops.detach_gl)
            ops.detach_gl(user);
        if (firePause && ops.on_pause)
            ops.on_pause(user);
    }

    void PrepareForeground()
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (mTerminating)
            return;
        mGlPaused = true;
        mResumePending = true;
    }

    void MarkForegroundReady()
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (mTerminating)
            return;
        mBackgrounded = false;
        mResumePending = true;
        ++mEpoch;
    }

    void EnterTerminating()
    {
        F3dLifecycleOps ops;
        void* user = nullptr;
        bool firePause = false;
        bool needDetach = false;
        bool fireTerminating = false;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            needDetach = !mGlPaused;
            mBackgrounded = true;
            mGlPaused = true;
            mResumePending = false;
            if (!mTerminating) {
                mTerminating = true;
                ++mEpoch;
                fireTerminating = true;
            }
            if (!mPausedNotified) {
                mPausedNotified = true;
                ++mPauseCount;
                firePause = true;
            }
            ops = mOps;
            user = mUser;
        }
        if (needDetach && ops.detach_gl)
            ops.detach_gl(user);
        if (firePause && ops.on_pause)
            ops.on_pause(user);
        if (fireTerminating && ops.on_terminating)
            ops.on_terminating(user);
    }

    mutable std::mutex mMutex;
    F3dLifecycleOps mOps{};
    void* mUser = nullptr;
    bool mBackgrounded = false;
    bool mGlPaused = false;
    bool mResumePending = false;
    bool mPausedNotified = false;
    bool mTerminating = false;
    uint64_t mEpoch = 0;
    uint64_t mPauseCount = 0;
    uint64_t mResumeCount = 0;
};
} // namespace N64c
