// SPDX-License-Identifier: GPL-3.0-or-later
// The two flickers of the Galaxy S21 Ultra report (Android GLES 3.0, 20:9, triple buffered swapchain), as models with
// no GL:
//   1. The fade in of the intro screens. The game queues the transition fade once per game frame and the queue served
//      the first present only (f3d_overlay_hold.h): a retrace that showed the frame again showed it unfaded. The hold
//      gives the fade to every present of the frame and drops it on the frame that queues none. The Title's lift
//      shows its sprites by TitleSpriteGain, which is zero below the lift floor, whole from the full level, and rises
//      by a smoothstep with no step between.
//   2. The live Display Aspect Ratio swap. A surface of the VI ring was drawn under one mode and is shown under it
//      until the game draws it again (PresentAspectMode), so no present pairs a surface with another mode's shape.
#include "../fast3d/f3d_menu_theme.h"
#include "../fast3d/f3d_overlay_hold.h"
#include "../fast3d/f3d_present_policy.h"
#include "../fast3d/f3d_widescreen.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
int failures = 0;
std::string g_shim_dir; // the shim source directory, the test's first argument
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}

struct Fade {
    int alpha;
};

// Frames the game draws: 1 means it queued a fade of that alpha for the frame, 0 means it queued none. The game runs at
// half the VI rate (two retraces a frame) and a triple buffered swapchain shows each frame on both.
void check_overlay_hold()
{
    N64c::OverlayHold<Fade> hold;
    const int queued[] = {10, 40, 90, 160, 0, 0, 0};
    int unfaded_presents = 0, presents = 0;
    std::vector<int> shown;
    for (const int alpha : queued) {
        hold.FrameBegan(alpha != 0);
        for (int retrace = 0; retrace < 2; ++retrace) {
            std::vector<Fade> taken;
            if (retrace == 0 && alpha != 0)
                taken.push_back({alpha}); // the queue serves the first present of the frame only
            const auto& drawn = hold.Present(std::move(taken));
            ++presents;
            shown.push_back(drawn.empty() ? 0 : drawn.back().alpha);
            if (alpha != 0 && (drawn.empty() || drawn.back().alpha != alpha))
                ++unfaded_presents;
        }
    }
    check(presents == 14, "every retrace of every frame presents");
    check(unfaded_presents == 0, "every present of a faded frame carries its fade");
    check(shown[0] == 10 && shown[1] == 10 && shown[2] == 40 && shown[3] == 40 && shown[6] == 160 && shown[7] == 160,
          "a retrace that shows a frame again shows its fade, not the one before it");
    check(shown[8] == 0 && shown[9] == 0 && shown[12] == 0 && shown[13] == 0,
          "a frame that queues no fade ends it on both of its retraces");
    // Without the hold the second retrace of each faded frame is unfaded: the flicker.
    int without = 0;
    for (const int alpha : queued)
        without += alpha != 0 ? 1 : 0;
    check(without == 4, "the model has a retrace per faded frame the queue alone would leave unfaded");
}

void check_overlay_hold_replaces_and_clears()
{
    N64c::OverlayHold<Fade> hold;
    const auto queue = [](std::initializer_list<int> alphas) {
        std::vector<Fade> out;
        for (const int alpha : alphas)
            out.push_back({alpha});
        return out;
    };
    check(hold.Present(queue({})).empty(), "an empty queue with nothing held draws nothing");
    check(hold.Present(queue({5, 6})).size() == 2, "a queue is drawn whole, in order");
    check(hold.Present(queue({})).size() == 2, "the same two overlays stand for the next present");
    check(hold.Present(queue({7})).size() == 1 && hold.Held()[0].alpha == 7, "a newer queue replaces the held overlays");
    hold.FrameBegan(true);
    check(hold.Held().size() == 1, "a frame whose overlays are queued keeps the held ones until the present");
    hold.FrameBegan(false);
    check(hold.Held().empty(), "a frame that queued none drops them");
    hold.Present(queue({9}));
    hold.Clear();
    check(hold.Held().empty(), "Clear drops them");
}

void check_sprite_gain()
{
    check(N64c::TitleSpriteGain(0.0f) == 0.0f, "no sprites at zero fade");
    check(N64c::TitleSpriteGain(N64c::kTitleLiftFloor) == 0.0f, "no sprites at the lift floor");
    check(N64c::TitleSpriteGain(N64c::kTitleLiftFloor * 0.5f) == 0.0f, "no sprites below the lift floor");
    check(N64c::TitleSpriteGain(N64c::kTitleLiftFull) == 1.0f, "whole sprites at the full level");
    check(N64c::TitleSpriteGain(1.0f) == 1.0f, "whole sprites at full light");
    check(N64c::TitleSpriteGain(2.0f) == 1.0f, "a multiplier past one stays whole");
    float previous = 0.0f, worst_step = 0.0f;
    for (int i = 1; i <= 255; ++i) {
        // One step of an 8-bit fade multiplier.
        const float gain = N64c::TitleSpriteGain(i / 255.0f);
        check(gain >= previous, "the gain never falls as the fade rises");
        worst_step = std::fmax(worst_step, gain - previous);
        previous = gain;
    }
    std::printf("  sprite gain: worst step per 1/255 of fade %.4f\n", worst_step);
    check(worst_step < 0.05f, "no 8-bit step of the fade moves the sprites by more than a few percent");
    check(N64c::kTitleLiftFloor * 255.0f >= 8.0f,
          "the floor is at least eight steps of 8-bit: below it the lift would decide coverage from a few steps");
}

// A VI ring of three surfaces shown in turn, each redrawn by the game two presents after a swap.
struct Surface {
    int mode;
};

void check_aspect_latch()
{
    using namespace N64c;
    check(PresentAspectMode(kAspect4x3, kAspectAuto) == kAspect4x3, "a surface drawn at 4:3 is shown at 4:3 after a swap to auto");
    check(PresentAspectMode(kAspectAuto, kAspect4x3) == kAspectAuto, "a surface drawn at auto is shown at auto after a swap to 4:3");
    check(PresentAspectMode(-1, kAspect16x9) == kAspect16x9, "a surface no draw latched follows the live mode");
    check(PresentAspectMode(99, kAspect16x10) == kAspect16x10, "a latch out of range follows the live mode");
    for (int mode = kAspectAuto; mode <= kAspect21x9; ++mode)
        check(PresentAspectMode(mode, mode) == mode, "a surface drawn under the live mode is shown under it");

    constexpr uint32_t kW = 2400, kH = 1080; // the phone's 20:9 window
    Surface ring[3] = {{kAspect4x3}, {kAspect4x3}, {kAspect4x3}};
    int live = kAspect4x3, swapped_at = -100;
    int stale_presents = 0, hybrid_old = 0, hybrid_new = 0;
    const struct {
        int present, mode;
    } swaps[] = {{4, kAspectAuto}, {10, kAspect4x3}, {16, kAspect16x9}, {22, kAspectAuto}};
    for (int present = 0; present < 30; ++present) {
        for (const auto& swap : swaps)
            if (present == swap.present) {
                live = swap.mode;
                swapped_at = present;
            }
        Surface& surface = ring[present % 3];
        if (present >= swapped_at + 2)
            surface.mode = live;
        const int shape = PresentAspectMode(surface.mode, live);
        const PresentRect dest = FitAspectRect(kW, kH, shape);
        const PresentRect drawn_for = FitAspectRect(kW, kH, surface.mode);
        stale_presents += surface.mode != live;
        // The shape the picture was drawn for must be the shape it is shown in.
        if (dest.x != drawn_for.x || dest.width != drawn_for.width || dest.height != drawn_for.height)
            ++hybrid_new;
        // The live mode's shape for the same surface (the old behaviour) differs from it on every stale present.
        const PresentRect live_dest = FitAspectRect(kW, kH, live);
        if (surface.mode != live && live_dest.width != drawn_for.width)
            ++hybrid_old;
    }
    std::printf("  aspect latch: %d stale presents, %d would pair an old picture with the live shape before the fix\n",
                stale_presents, hybrid_old);
    check(stale_presents >= 6, "the swap sequence presents stale surfaces");
    check(hybrid_old >= 6, "showing a stale surface under the live mode pairs it with the wrong shape");
    check(hybrid_new == 0, "no present pairs a surface with a shape it was not drawn for");
    // A swap to the same mode is not a swap and every present agrees.
    check(PresentAspectMode(kAspect16x9, kAspect16x9) == kAspect16x9, "an unchanged mode shows as it is");
    check(kAspectSwapClearPresents >= 4, "every image of a triple buffered swapchain and the one on screen is cleared");
}
// The boot fade at 4:3 is a fill in the guest list, in the colour image's own coordinates (320x240, or 480x360 on the high
// resolution boot screens). It is whole when it reaches that image's edges, whatever the image's size.
void check_fill_reference()
{
    using namespace N64c;
    check(NativeFillReference(320, 320) == 320 && NativeFillReference(240, 240) == 240, "a 320x240 image keeps 320x240");
    check(NativeFillReference(480, 320) == 480 && NativeFillReference(360, 240) == 360,
          "a 480x360 boot image lays its fill out against 480x360, not 320x240");
    check(NativeFillReference(0, 320) == 320, "an image that reports no size falls back");
    check(NativeFillReference(1u << 31, 240) == 240, "an absurd size falls back");
    const auto whole = [](int32_t l, int32_t t, int32_t r, int32_t b, int32_t rw, int32_t rh) {
        return l <= 0 && t <= 0 && r >= rw && b >= rh;
    };
    check(whole(0, 0, 480, 360, NativeFillReference(480, 320), NativeFillReference(360, 240)),
          "a 480x360 boot fade is a whole picture fill");
    check(!whole(0, 0, 320, 240, NativeFillReference(480, 320), NativeFillReference(360, 240)),
          "a 320x240 fill on a 480x360 image is not a whole picture fill");
    check(whole(0, 0, 320, 240, NativeFillReference(320, 320), NativeFillReference(240, 240)),
          "a 320x240 fill on a 320x240 image is whole");
}

// Every aspect mode and every window shape at 60 and 120 Hz, a game frame shown on 1, 2 or 4 retraces, a VI ring of 2 or
// 3 surfaces. A boot fade carries its overlay on every retrace of the frame (no part of the picture is unfaded on the
// retraces after the first), and a live swap from any mode to any other shows each surface whole in the shape it was
// drawn for and every surface in the live shape once the game has drawn it again.
void check_matrix()
{
    using namespace N64c;
    const uint32_t windows[][2] = {{640, 480},   {1440, 1080}, {1280, 800},  {1920, 1080},
                                   {2400, 1080}, {2560, 1080}, {1080, 1080}, {1080, 2400}};
    const int modes[] = {kAspectAuto, kAspect4x3, kAspect16x9, kAspect16x10, kAspect21x9};
    int cases = 0, bad_fade = 0, bad_shape = 0, not_converged = 0, outside = 0;
    for (const int per_frame : {1, 2, 4}) { // retraces per game frame: 60 Hz at 60 fps, 60 Hz at 30 fps, 120 Hz at 30 fps
        OverlayHold<Fade> hold;
        for (int frame = 1; frame <= 8; ++frame) {
            const int alpha = frame * 20;
            hold.FrameBegan(true);
            for (int retrace = 0; retrace < per_frame; ++retrace) {
                std::vector<Fade> taken;
                if (retrace == 0)
                    taken.push_back({alpha});
                const auto& drawn = hold.Present(std::move(taken));
                bad_fade += drawn.size() != 1 || drawn[0].alpha != alpha;
            }
        }
        hold.FrameBegan(false);
        bad_fade += !hold.Present({}).empty();
    }
    for (const auto& window : windows)
        for (const int from : modes)
            for (const int to : modes)
                for (const int ring_size : {2, 3})
                    for (const int per_frame : {1, 2, 4}) {
                        ++cases;
                        int ring[3] = {from, from, from};
                        const int swap_at = 3, lag = 2 * per_frame; // the game draws a surface lag presents after
                        const int presents = swap_at + lag + 4 * ring_size * per_frame;
                        for (int present = 0; present < presents; ++present) {
                            const int live = present < swap_at ? from : to;
                            const int s = (present / per_frame) % ring_size;
                            if (present >= swap_at + lag)
                                ring[s] = live;
                            const int shape = PresentAspectMode(ring[s], live);
                            const PresentRect dest = FitAspectRect(window[0], window[1], shape);
                            const PresentRect drawn = FitAspectRect(window[0], window[1], ring[s]);
                            bad_shape += dest.x != drawn.x || dest.y != drawn.y || dest.width != drawn.width ||
                                         dest.height != drawn.height;
                            outside += dest.x + dest.width > window[0] || dest.y + dest.height > window[1] ||
                                       !dest.width || !dest.height;
                        }
                        for (int s = 0; s < ring_size; ++s)
                            not_converged += PresentAspectMode(ring[s], to) != to;
                    }
    std::printf("  matrix: %d swap cases (5x5 modes, 8 windows, ring 2 and 3, 1 2 and 4 retraces a frame)\n", cases);
    check(bad_fade == 0, "every retrace of every frame at 60 and 120 Hz carries its fade, and the last frame ends it");
    check(bad_shape == 0, "no swap in the matrix shows a surface in a shape it was not drawn for");
    check(outside == 0, "every shape lies inside its window");
    check(not_converged == 0, "every surface of the ring shows the live shape after the game draws it");
}

// A tile GPU hands back stale tile memory for a pixel an invalidated target's pass never wrote: only a pass that writes
// every pixel may invalidate, and the present clears an OpenGL ES window whatever the picture covers.
void check_tile_gpu_rules()
{
    using namespace N64c;
    check(SealDiscardInvalidates(true, false), "a seal that writes every pixel invalidates its image");
    check(!SealDiscardInvalidates(true, true), "a seal that leaves clean pixels unwritten clears, never invalidates");
    check(!SealDiscardInvalidates(false, false), "no invalidate entry point means a clear");
    check(!SealDiscardInvalidates(false, true), "no invalidate entry point and a partial seal means a clear");
    static_assert(kPresentClearsWindow, "every present clears the window on every platform");
    check(kPresentClearsWindow, "a present clears the swapchain image on OpenGL ES and desktop OpenGL alike");
}

// A metallic console page on a widescreen window: the rock cover reaches the window edges and the side assets feather
// the frame's edge into it, so no hard 4:3 pillarbox shows (c2a369fef had switched both off).
void check_console_menu_framing()
{
    using namespace N64c;
    check(MenuTakesRockCover(N64C_MENU_MAIN), "a frontend page takes the window wide rock cover");
    check(!MenuTakesRockCover(N64C_MENU_PAUSE), "a pause page keeps the live world and black outside its frame");
    check(MenuExtendsFrameSides(true, false, true, true, false), "a metallic console page on a wide window gets its sides");
    check(!MenuExtendsFrameSides(true, false, false, true, false), "a 4:3 window needs no sides");
    check(!MenuExtendsFrameSides(true, false, true, false, false), "a frameless page has no sides");
    check(!MenuExtendsFrameSides(true, true, true, true, false), "a world candidate draws no menu sides");
    MenuFrameEdges edges;
    edges.Note(false, 20);
    edges.Note(true, 300);
    struct Window {
        uint32_t w, h;
    };
    for (const Window win : {Window{3200, 1440}, Window{2400, 1080}, Window{1920, 1080}, Window{2560, 1080},
                             Window{1280, 800}}) {
        const float k = WideScaleX(win.w, win.h);
        const WideSpan frame = WideFrameSpan(0.0f, (float)win.w, (float)win.w, k);
        for (const int owner : {0, 1, 2, 3}) {
            const MenuFrameSides sides = MenuFrameSidesFor(edges, win.w, win.h, k, owner);
            check(bool(sides.left) && bool(sides.right), "both bars of a console get an asset on a wide window");
            // Left: the plain darkening fills from the window edge to the asset, the asset runs into the frame.
            check(sides.left.fill_x == 0 && (int)sides.left.fill_w == std::max(sides.left.x, 0),
                  "the left darkening runs from the window edge to the asset with no gap");
            check(sides.left.x + sides.left.w > (int)std::lround(frame.x), "the left asset reaches over the frame edge");
            // Right: the asset starts inside the frame, the darkening runs on to the window edge.
            check(sides.right.x < (int)std::lround(frame.x + frame.w), "the right asset starts inside the frame");
            check(sides.right.fill_x + sides.right.fill_w == win.w,
                  "the right darkening reaches the window edge with no gap");
            check(sides.right.fill_x == (uint32_t)std::clamp(sides.right.x + sides.right.w, 0, (int)win.w),
                  "the right darkening starts where the asset ends");
        }
    }
    check(!MenuFrameSidesFor(edges, 1440, 1080, WideScaleX(1440, 1080), 0), "4:3 draws no side assets");
}

// The Mali-G78 of the S21 refused the world seal fragment shader (S0022 Symbol 'k' redeclared): edge_cleared declared a
// loop counter k and then a local k in the same function. The seal program never built on the device. No shader
// function may declare a name twice in one body, loop counters included.
void check_seal_shader_declares_each_name_once()
{
    std::ifstream in(g_shim_dir + "/fast3d/f3d_world_target.h");
    check(bool(in), "the world target source opens");
    std::stringstream text;
    text << in.rdbuf();
    const std::string source = text.str();
    const size_t begin = source.find("bool edge_cleared(");
    const size_t end = source.find("void main()", begin);
    check(begin != std::string::npos && end != std::string::npos, "the edge_cleared function is found");
    if (begin == std::string::npos || end == std::string::npos)
        return;
    const std::string body = source.substr(begin, end - begin);
    check(body.find("for (int k ") == std::string::npos, "edge_cleared's loop counter is not named like its local k");
    size_t declared = 0;
    for (size_t at = body.find("int k "); at != std::string::npos; at = body.find("int k ", at + 1))
        ++declared;
    check(declared == 1, "edge_cleared declares k once");
}

// The backend starts with its scissor state unknown (-1). The tracked state the cover reads must not read unknown as
// off while the test is on: the patch of GetTrackedGlState settles it from the GL once, and the cover disables the
// scissor test unconditionally before its blit (a scissor clips glBlitFramebuffer).
void check_scissor_state_settles()
{
    const std::string dir = g_shim_dir;
    std::ifstream patch(dir + "/cmake/fast3d.cmake");
    std::stringstream patch_text;
    patch_text << patch.rdbuf();
    check(patch_text.str().find("mLastScissorEnabled = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE ? 1 : 0;") !=
              std::string::npos,
          "the backend reads the scissor state from the GL once at init");
    check(patch_text.str().find("s.scissor_enabled = mLastScissorEnabled == 1;") != std::string::npos,
          "the tracked scissor flag is the tracked value, which Init has set to 0 or 1");
    std::ifstream cover(dir + "/fast3d/f3d_menu_cover.h");
    std::stringstream cover_text;
    cover_text << cover.rdbuf();
    const std::string body = cover_text.str();
    check(body.find("if (clipped || !tracked_state)\n        glDisable(GL_SCISSOR_TEST);") == std::string::npos,
          "the cover no longer trusts the tracked scissor flag to turn the test off");
    check(body.find("glDisable(GL_SCISSOR_TEST);\n\n    // A blit") != std::string::npos,
          "the cover turns the scissor test off before its blit");
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::printf("FAIL the shim source directory is the test's argument\n");
        return 1;
    }
    g_shim_dir = argv[1];
    check_seal_shader_declares_each_name_once();
    check_scissor_state_settles();
    check_tile_gpu_rules();
    check_console_menu_framing();
    check_fill_reference();
    check_matrix();
    check_overlay_hold();
    check_overlay_hold_replaces_and_clears();
    check_sprite_gain();
    check_aspect_latch();
    if (failures)
        return 1;
    std::printf("PASS f3d_s21_flicker\n");
    return 0;
}
