// SPDX-License-Identifier: GPL-3.0-or-later
// One frontend menu frame through the size math at two output sizes, with no GL: the surface the cartridge draws
// into (ColorImageSurface), the rock area (MenuRockArea), the cover fraction and the cover source. 3840x2160 is
// exactly twice 1920x1080, so every coordinate must be twice as large to within one pixel of rounding, every
// two-endpoint extent (width or height) to within two pixels, and every fraction must be equal.
#include "../fast3d/f3d_menu_theme.h"
#include "../fast3d/f3d_surface.h"
#include <cmath>
#include <cstdio>

static int failures, checks;
#define CHECK(c) do { ++checks; if (!(c)) { ++failures; std::fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); } } while (0)

struct Info {
    uint32_t orig_width, orig_height, applied_width, applied_height, native_width, native_height;
    bool resize;
};
struct Renderer {
    void UpdateFramebufferParameters(int, uint32_t, uint32_t, int, bool, bool, bool, bool) {}
};
// The pinned libultraship Interpreter::AdjustWidthHeightForScale, with the output size as mCurDimensions.
struct Interpreter {
    std::map<int, Info> mFrameBuffers;
    uint32_t out_width = 0, out_height = 0;
    int created = 0;
    void AdjustWidthHeightForScale(uint32_t& w, uint32_t& h, uint32_t nw, uint32_t nh) const
    {
        w = (uint32_t)std::round(w * (out_width / (2.0f * (nw / 2))));
        h = (uint32_t)std::round(h * (out_height / (2.0f * (nh / 2))));
        if (w == 0) w = 1;
        if (h == 0) h = 1;
    }
    int CreateFrameBuffer(uint32_t w, uint32_t h, uint32_t nw, uint32_t nh, int)
    {
        uint32_t sw = w, sh = h;
        AdjustWidthHeightForScale(sw, sh, nw, nh);
        mFrameBuffers[++created] = {w, h, sw, sh, nw, nh, true};
        return created;
    }
};

struct Frame {
    uint32_t width, height;
    float k;
    N64c::MenuArea area;
    N64c::MenuCover visible;
    N64c::PresentRect source;
};

// The frontend page: a 284x222 surface, the rock between guest rows 19 and 199 (quarter pixels).
static Frame MenuFrame(uint32_t out_width, uint32_t out_height)
{
    Interpreter gfx;
    gfx.out_width = out_width;
    gfx.out_height = out_height;
    Renderer renderer;
    std::map<uint32_t, int> surfaces;
    const int id = N64c::ColorImageSurface(gfx, renderer, surfaces, 0x500000, N64c::kMenuWidth, N64c::kMenuHeight);
    const auto& fb = gfx.mFrameBuffers.at(id);
    Frame f{};
    f.width = fb.applied_width;
    f.height = fb.applied_height;
    f.k = ((float)out_width / (float)out_height) / (4.0f / 3.0f);
    N64c::MenuBackdrop rock;
    rock.top = 19 * 4;
    rock.bottom = 199 * 4;
    f.area = N64c::MenuRockArea(rock, f.width, f.height, f.k);
    f.visible = N64c::MenuCoverFraction(f.area.width, f.area.height, f.width, f.height);
    f.source = N64c::CoverSource({0, 0, f.width, f.height}, out_width, out_height);
    return f;
}

static bool Twice(uint32_t small, uint32_t big, uint32_t slack = 1)
{
    return big + slack >= 2 * small && big <= 2 * small + slack;
}

static void Print(const char* name, const Frame& f)
{
    std::printf("%s: surface %ux%u k %.6f rock %u,%u %ux%u cover %.6f,%.6f source %u,%u %ux%u\n", name, f.width,
                f.height, f.k, f.area.x, f.area.y, f.area.width, f.area.height, f.visible.x, f.visible.y,
                f.source.x, f.source.y, f.source.width, f.source.height);
}

int main()
{
    const Frame hd = MenuFrame(1920, 1080), uhd = MenuFrame(3840, 2160);
    Print("1080p", hd);
    Print("2160p", uhd);
    CHECK(hd.width == 1920 && hd.height == 1080);
    CHECK(uhd.width == 3840 && uhd.height == 2160);
    CHECK(hd.k == uhd.k);
    CHECK(Twice(hd.area.x, uhd.area.x) && Twice(hd.area.y, uhd.area.y));
    CHECK(Twice(hd.area.width, uhd.area.width, 2) && Twice(hd.area.height, uhd.area.height, 2));
    CHECK(std::fabs(hd.visible.x - uhd.visible.x) < 0.002f && std::fabs(hd.visible.y - uhd.visible.y) < 0.002f);
    CHECK(Twice(hd.source.width, uhd.source.width) && Twice(hd.source.height, uhd.source.height));
    CHECK(Twice(hd.source.x, uhd.source.x) && Twice(hd.source.y, uhd.source.y));
    std::printf("f3d_menu_size: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
