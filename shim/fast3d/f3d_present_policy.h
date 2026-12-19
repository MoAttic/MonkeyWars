// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace N64c {
// What a tile based GPU (Adreno, Mali, PowerVR, Apple) does with a render target decides which pictures flicker, and the
// rules below are API rules, not device rules: they hold on every OpenGL and OpenGL ES driver.

// A pass that leaves some pixels of its target unwritten (the seal that discards the clean pixels of a tiled image)
// must not invalidate the target first. glInvalidateFramebuffer tells the driver the old contents are dead, so a tile
// GPU hands back whatever its tile memory held for the pixels the pass skipped: stale or garbage pixels that change
// from one present to the next. A glClear gives those pixels a defined value and costs a tile GPU nothing, because a
// clear at the start of a pass is also a "no load". Only a pass that writes every pixel invalidates.
constexpr bool SealDiscardInvalidates(bool invalidate_available, bool leaves_pixels_unwritten)
{
    return invalidate_available && !leaves_pixels_unwritten;
}

// Present clears the window before it draws the picture, on every platform. After a swap the default framebuffer holds
// nothing defined: a swapchain image comes back holding an older picture, not the last one (an EGL surface with
// EGL_BUFFER_DESTROYED, a desktop flip model chain of three). A present that skips the clear because its picture
// covers the window still leaves any pixel its blit blends or skips at that stale value. The clear costs a tile GPU
// nothing and a desktop GPU one fast clear, so there is no case to skip it.
inline constexpr bool kPresentClearsWindow = true;
} // namespace N64c
