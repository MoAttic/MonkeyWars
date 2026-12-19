// SPDX-License-Identifier: GPL-3.0-or-later
// End-to-end release capture regression test (RAGE_DEBUG_SWITCHES=0, real frame.c + n64c_fast3d):
// proves n64c_boot_frame_capture at a chosen WxH (1280x720) sizes the offscreen capture window to WxH
// and writes the composed window picture (F3dTitleCompose graded stone + vignette, edge to edge) at that exact WxH,
// rather than the VI scanout surface from n64c_f3d_read.
extern "C" {
#include "boot/frame.h"
#ifndef _Noreturn
#define _Noreturn [[noreturn]]
#define N64C_TEST_DEFINED_NORETURN 1
#endif
#include "core/n64c_memory.h"
#ifdef N64C_TEST_DEFINED_NORETURN
#undef _Noreturn
#undef N64C_TEST_DEFINED_NORETURN
#endif
#include "fast3d/n64c_f3d.h"
#include "n64c_os.h"
#include "ui/n64c_hud.h"
#include "ui/n64c_menu.h"
}
#include "fast3d/f3d_menu_theme.h"
#include "f3d_marker_calls.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(EXIT_FAILURE);
    }
}

static constexpr uint32_t kNativeW = 284;
static constexpr uint32_t kNativeH = 222;
static constexpr uint32_t kCaptureW = 1280;
static constexpr uint32_t kCaptureH = 720;
static constexpr uint32_t kDlOffset = 0x100;
static constexpr uint32_t kFbOffset = 0x10000;

static OSThread guest_thread;
static OSMesgQueue vi_q;
static OSMesg vi_msgs[4];
static OSTask gfx_task;

static uint32_t coords(unsigned x, unsigned y) { return (x << 14) | (y << 2); }

static void guest_worker(void* arg)
{
    uint8_t* ram = static_cast<uint8_t*>(arg);
    OSViMode mode{};
    mode.comRegs.ctrl = 0x00000002u; // RGBA5551, progressive
    mode.comRegs.width = kNativeW;
    mode.comRegs.vSync = 524u; // NTSC non-interlaced
    mode.comRegs.hStart = (148u << 16) | 708u;
    mode.comRegs.xScale = 512u;
    mode.fldRegs[0].origin = 5u * kNativeW * 2u;
    mode.fldRegs[0].yScale = 1024u;
    mode.fldRegs[0].vStart = (54u << 16) | 454u;
    mode.fldRegs[1] = mode.fldRegs[0];
    n64c_vi_set_mode(&mode);
    n64c_vi_black(0);
    n64c_vi_set_event(&vi_q, OSMesg{.data32 = 1}, 1);

    std::vector<uint32_t> cmds;
    const auto push = [&](uint32_t w0, uint32_t w1) {
        cmds.push_back(w0);
        cmds.push_back(w1);
    };
    push(0xed000000u, coords(kNativeW - 1, kNativeH - 1));
    push(0xff100000u | (kNativeW - 1), kFbOffset);
    push(0xed000000u, coords(kNativeW - 1, kNativeH - 1));
    // Clear framebuffer to black (G_CYC_FILL).
    push(0xef300000u, 0u);
    push(0xf7000000u, 0x00010001u);
    push(0xf6000000u | coords(kNativeW - 1, kNativeH - 1), 0u);
    const size_t menu_begin_bytes = cmds.size() * 4;
    // Tagged clean rock (rows 18..201) filled with bright red (R=255, G=0, B=0).
    const size_t rock_begin_bytes = cmds.size() * 4;
    push(0xef300000u, 0u);
    push(0xf7000000u, 0xf801f801u);
    push(0xf6000000u | coords(kNativeW - 1, 200), coords(0, 18));
    const size_t rock_end_bytes = cmds.size() * 4;
    // Title foreground art over the rock.
    push(0xef300000u, 0u);
    push(0xf7000000u, 0xf801f801u);
    push(0xf6000000u | coords(kNativeW - 1, 200), coords(0, 18));
    const size_t menu_end_bytes = cmds.size() * 4;
    push(0xdf000000u, 0u); // G_ENDDL

    const uint32_t dl_bytes = static_cast<uint32_t>(cmds.size() * sizeof(uint32_t));
    std::memcpy(ram + kDlOffset, cmds.data(), dl_bytes);
    const uint8_t* root = ram + kDlOffset;

    for (;;) {
        OSMesg msg{};
        osRecvMesg(&vi_q, &msg, OS_MESG_BLOCK);
        n64c_menu_context_with_owner(N64C_MENU_MAIN, 24, 24, 24);
        n64c_f3d_menu_section(root, root + menu_begin_bytes, 1);
        n64c_f3d_menu_art(root + rock_begin_bytes, root + rock_end_bytes, N64C_MENU_ART_ROCK_IMAGE, 18, 201, 0,
                          kNativeW, 255);
        n64c_f3d_menu_section(root, root + menu_end_bytes, 0);
        gfx_task.type = M_GFXTASK;
        gfx_task.data_ptr = reinterpret_cast<u64*>(ram + kDlOffset);
        gfx_task.data_size = dl_bytes;
        osSpTaskStartGo(&gfx_task);
        n64c_vi_swap_buffer(ram + kFbOffset);
    }
}

int main(int argc, char** argv)
{
    check(argc == 2, "usage: test_capture_composed WORK_PREFIX");
    const std::string prefix = argv[1];
    const std::string rom_path = prefix + ".rom.bin";
    const std::string settings_path = prefix + ".settings.json";
    const std::string ppm_path = prefix + ".capture.ppm";
    std::remove(ppm_path.c_str());

    FILE* rom = std::fopen(rom_path.c_str(), "wb");
    check(rom != nullptr, "create dummy ROM fixture");
    std::vector<unsigned char> zeros(4096, 0);
    check(std::fwrite(zeros.data(), 1, zeros.size(), rom) == zeros.size(), "write dummy ROM fixture");
    std::fclose(rom);

    N64cConfig cfg{};
    cfg.rom_path = rom_path.c_str();
    n64c_init(&cfg);
    N64cMemoryConfig mem_cfg{};
    mem_cfg.rdram_bytes = 0x400000u;
    mem_cfg.rom_bytes = 4096u;
    mem_cfg.video_clock_hz = 48681812u;
    check(n64c_memory_open(&mem_cfg) != 0, "open N64 memory arena");
    const u32 ram_bytes = n64c_memory_ram_size();
    uint8_t* ram = static_cast<uint8_t*>(n64c_memory_ram(0, ram_bytes));
    check(ram != nullptr && ram_bytes >= 0x20000u, "map N64 RDRAM");

    n64c_boot_frame_host(nullptr, settings_path.c_str(), 1);
    N64cOptions options{};
    n64c_options_default(&options);
    options.display.width = kCaptureW;
    options.display.height = kCaptureH;
    options.display.fullscreen = N64C_WIN_WINDOWED;
    options.display.aspect_ratio = N64C_ASPECT_AUTO;
    options.display.render_scale = 100;
    options.enhanced_menus = 1;
    options.remastered_look = 1;

    check(n64c_boot_frame_start(kNativeW, kNativeH, ram_bytes, options.display.width, options.display.height) != 0,
          "start offscreen capture window at requested WxH");
    n64c_boot_frame_options(&options);
    n64c_host_record(&gfx_task);

    osCreateMesgQueue(&vi_q, vi_msgs, 4);
    osCreateThread(&guest_thread, 1, guest_worker, ram, nullptr, 10);
    osStartThread(&guest_thread);
    n64c_run_idle();

    check(n64c_boot_frame_capture(ppm_path.c_str(), 2, kCaptureW, kCaptureH) != 0,
          "capture composed window picture at retrace 2");

    FILE* input = std::fopen(ppm_path.c_str(), "rb");
    unsigned w = 0, h = 0;
    check(input && std::fscanf(input, "P6\n%u %u\n255", &w, &h) == 2 && std::fgetc(input) == '\n',
          "read binary PPM header");
    check(w == kCaptureW && h == kCaptureH, "capture PPM dimensions match requested WxH");
    std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 3);
    check(std::fread(pixels.data(), 1, pixels.size(), input) == pixels.size(), "read full capture PPM pixels");
    check(std::fgetc(input) == EOF, "capture PPM has no trailing bytes");
    std::fclose(input);

    const auto red_at = [&](uint32_t x, uint32_t y) -> int {
        return static_cast<int>(pixels[(static_cast<size_t>(y) * w + x) * 3]);
    };
    const float stone = 255.0f * N64c::TitleGradeColor(1.0f, 0.0f, 0.0f, N64c::kTitleRockGrade)[0];
    const auto lit = [&](uint32_t x, uint32_t y) -> int {
        const float shade = N64c::TitleVignetteShade((x + 0.5f) / w, (y + 0.5f) / h, w, h);
        return static_cast<int>(std::lround(stone * shade));
    };
    const auto near_lit = [&](int got, uint32_t x, uint32_t y) { return std::abs(got - lit(x, y)) <= 3; };

    const uint32_t upper = h * 3 / 10;
    const int c_tl = red_at(8, 8);
    const int c_br = red_at(w - 9, h - 9);
    const int c_left = red_at(8, h / 2);
    const int c_right = red_at(w - 9, h / 2);
    const int c_top = red_at(w / 2, upper);
    const int c_center = red_at(w / 2, h / 2);
    std::printf("capture_composed: %ux%u center=%d (want %d) left=%d (want %d) right=%d (want %d) tl=%d br=%d\n",
                w, h, c_center, lit(w / 2, h / 2), c_left, lit(8, h / 2), c_right, lit(w - 9, h / 2), c_tl, c_br);
    check(near_lit(c_center, w / 2, h / 2), "center matches F3dTitleCompose graded stone");
    check(near_lit(c_left, 8, h / 2) && near_lit(c_right, w - 9, h / 2),
          "left and right edges contain F3dTitleCompose rock with no VI pillarbox margins");
    check(near_lit(c_top, w / 2, upper), "upper region matches F3dTitleCompose vignette");
    check(c_tl > 0 && c_br > 0 && c_tl < c_center / 3 && c_br < c_center / 3,
          "corners are non-black and dimmed by the F3dTitleCompose vignette");

    // Existing capture file must never be overwritten.
    check(n64c_boot_frame_capture(ppm_path.c_str(), 3, kCaptureW, kCaptureH) == 0,
          "capture refuses to overwrite an existing output file");

    n64c_boot_frame_close();
    n64c_host_record_release(&gfx_task);
    n64c_shutdown();
    n64c_memory_close();
    std::remove(ppm_path.c_str());
    std::remove(rom_path.c_str());
    std::remove(settings_path.c_str());
    std::printf("capture_composed: ok\n");
    return 0;
}
