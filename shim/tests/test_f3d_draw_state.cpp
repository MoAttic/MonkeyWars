// SPDX-License-Identifier: GPL-3.0-or-later
// The draw state the patched Fast3D reads for one call is put back on every way out, and the VI copy picks its blit from
// the scale it applies. No renderer or display required.
#include "../fast3d/f3d_scanout_blit.h"
#include "../fast3d/f3d_scoped_setting.h"
#include <cstdio>
#include <stdexcept>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static bool Early(bool& flag, bool leave_early)
{
    const N64c::ScopedSetting held(flag, true);
    if (leave_early) return flag;
    return flag;
}

static void SettingIsPutBackOnEveryWayOut()
{
    bool flag = false;
    CHECK(Early(flag, true) && !flag);  // an early return
    CHECK(Early(flag, false) && !flag); // the normal end
    try {
        const N64c::ScopedSetting held(flag, true);
        CHECK(flag);
        throw std::runtime_error("draw failed");
    } catch (const std::exception&) {
        CHECK(!flag); // an exception
    }
    // A nested use gives back what the outer one set, not a blanket false.
    {
        const N64c::ScopedSetting outer(flag, true);
        {
            const N64c::ScopedSetting inner(flag, false);
            CHECK(!flag);
        }
        CHECK(flag);
    }
    CHECK(!flag);
    float zoom = 1.0f;
    {
        const N64c::ScopedSetting held(zoom, 1.5f);
        CHECK(zoom == 1.5f);
    }
    CHECK(zoom == 1.0f);
}

static void BlitFollowsTheScaleItApplies()
{
    using namespace N64c;
    // A bilinear read covers at most two source texels on each axis.
    CHECK(!NeedsAreaAverage(640, 480, 640, 480));
    CHECK(!NeedsAreaAverage(1280, 960, 640, 480));  // exactly two to one
    CHECK(NeedsAreaAverage(1281, 960, 640, 480));   // wider than the filter reads, on width alone
    CHECK(NeedsAreaAverage(1280, 961, 640, 480));   // and on height alone
    CHECK(!NeedsAreaAverage(320, 240, 1920, 1080)); // magnified: sampling is exact
    // A plain copy keeps the raster's integer pixels. Resizing either axis interpolates.
    CHECK(!InterpolatesVi(640, 480, 640, 480));
    CHECK(InterpolatesVi(640, 480, 640, 481));
    CHECK(InterpolatesVi(640, 480, 800, 480));
}

int main()
{
    SettingIsPutBackOnEveryWayOut();
    BlitFollowsTheScaleItApplies();
    std::printf("f3d_draw_state: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
