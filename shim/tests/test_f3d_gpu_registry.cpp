// SPDX-License-Identifier: GPL-3.0-or-later
// The renderer and adapter registry: what a probe reports becomes the list of backends and adapters, the cvars resolve
// against it, and every refusal ends at the software rasterizer. The real probe runs last: it must never crash on a
// machine with no Vulkan loader, and whatever it finds is listed.
#include "f3d_gpu_registry.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(EXIT_FAILURE);
    }
}

struct FakeMachine {
    bool opengl = false;
    int vulkan = 0;
};

static bool fake_opengl(void* context) { return static_cast<FakeMachine*>(context)->opengl; }
static int fake_opengl_adapters(void*, F3dAdapter*, int) { return 0; }
static int fake_vulkan(void* context, F3dAdapter* out, int max)
{
    const int count = static_cast<FakeMachine*>(context)->vulkan;
    static const char* const names[] = {"Discrete GPU 9000", "Integrated Graphics 7", "CPU Reference Device"};
    int made = 0;
    for (int i = 0; i < count && i < max && i < 3; ++i) {
        std::memset(&out[made], 0, sizeof out[made]);
        std::snprintf(out[made].name, sizeof out[made].name, "%s", names[i]);
        out[made].backend = F3D_RENDERER_VULKAN;
        out[made].software = i == 2;
        ++made;
    }
    return made;
}

static F3dGpuProbe probe_of(FakeMachine& machine)
{
    return F3dGpuProbe{&machine, fake_opengl, fake_opengl_adapters, fake_vulkan};
}

static void software_is_always_there()
{
    FakeMachine bare;
    const F3dGpuProbe probe = probe_of(bare);
    F3dRegistry registry;
    f3d_registry_build(&registry, &probe);
    check(registry.backend[F3D_RENDERER_SOFTWARE].available && registry.backend[F3D_RENDERER_SOFTWARE].implemented,
          "software is available on a machine with nothing else");
    check(!registry.backend[F3D_RENDERER_OPENGL].available && !registry.backend[F3D_RENDERER_VULKAN].available,
          "a bare machine offers neither OpenGL nor Vulkan");
    check(registry.adapters == 1 && registry.adapter[0].software && registry.adapter[0].backend == F3D_RENDERER_SOFTWARE,
          "the software rasterizer is the one adapter");

    F3dRegistry none;
    f3d_registry_build(&none, nullptr);
    check(none.backend[F3D_RENDERER_SOFTWARE].available, "no probe at all still offers software");

    F3dSelection selection;
    f3d_registry_resolve(&registry, "auto", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_SOFTWARE && !selection.renderer_fell_back, "auto picks software when it is all there is");
    f3d_registry_resolve(&registry, "vulkan", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_SOFTWARE && selection.renderer_fell_back, "an absent Vulkan falls back to software");
    f3d_registry_resolve(&registry, "opengl", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_SOFTWARE && selection.renderer_fell_back, "an absent OpenGL falls back to software");
}

static void backends_and_adapters_are_listed()
{
    FakeMachine machine;
    machine.opengl = true;
    machine.vulkan = 3;
    const F3dGpuProbe probe = probe_of(machine);
    F3dRegistry registry;
    f3d_registry_build(&registry, &probe);
    check(registry.backend[F3D_RENDERER_OPENGL].available && registry.backend[F3D_RENDERER_OPENGL].implemented, "OpenGL is offered");
    check(registry.backend[F3D_RENDERER_VULKAN].available, "Vulkan is offered when devices are listed");
    int indexes[F3D_ADAPTER_MAX];
    check(f3d_registry_adapters_of(&registry, F3D_RENDERER_VULKAN, indexes, F3D_ADAPTER_MAX) == 3, "three Vulkan adapters are listed");
    check(registry.adapter[indexes[2]].software, "a CPU device is marked software");

    const int active = f3d_registry_note_active(&registry, F3D_RENDERER_OPENGL, "llvmpipe (LLVM 17, 256 bits)");
    check(active >= 0 && registry.adapter[active].software, "the active OpenGL adapter is recorded, and a CPU driver is marked software");
    check(f3d_registry_note_active(&registry, F3D_RENDERER_OPENGL, "LLVMPIPE (LLVM 17, 256 bits)") == active, "noting the same adapter twice keeps one entry");
    check(f3d_registry_note_active(&registry, F3D_RENDERER_OPENGL, "") == -1, "an empty adapter name is refused");
    check(f3d_renderer_is_software("llvmpipe (LLVM 19.1.7, 256 bits)"), "llvmpipe is detected as software");
    check(f3d_renderer_is_software("Google SwiftShader"), "SwiftShader is detected as software");
    check(f3d_renderer_is_software("lavapipe (LLVM 18)"), "lavapipe is detected as software");
    check(f3d_renderer_is_software("D3D12 (Microsoft Basic Render Driver)"), "Microsoft Basic Render Driver is detected as software");
    check(f3d_renderer_is_software("GDI Generic"), "GDI Generic is detected as software");
    check(!f3d_renderer_is_software("NVIDIA GeForce RTX 4090/PCIe/SSE2"), "discrete GPU is not marked software");
    check(!f3d_renderer_is_software("V3D 4.2"), "embedded GPU is not marked software");
    check(!f3d_renderer_is_software(nullptr) && !f3d_renderer_is_software(""), "null and empty names are not software");
}

static void cvars_resolve_with_fallback()
{
    FakeMachine machine;
    machine.opengl = true;
    machine.vulkan = 2;
    const F3dGpuProbe probe = probe_of(machine);
    F3dRegistry registry;
    f3d_registry_build(&registry, &probe);
    F3dSelection selection;

    f3d_registry_resolve(&registry, "auto", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_OPENGL && selection.adapter == -1, "auto prefers OpenGL with the default adapter");
    f3d_registry_resolve(&registry, "software", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_SOFTWARE && !selection.renderer_fell_back, "software is honoured");
    f3d_registry_resolve(&registry, "SOFTWARE", "software rasterizer", &selection);
    check(selection.renderer == F3D_RENDERER_SOFTWARE && selection.adapter >= 0 && !selection.adapter_fell_back,
          "text is matched ignoring case and a named adapter is found");
    f3d_registry_resolve(&registry, "vulkan", "integrated graphics 7", &selection);
    check(selection.renderer == F3D_RENDERER_VULKAN && selection.adapter >= 0 &&
              std::strcmp(registry.adapter[selection.adapter].name, "Integrated Graphics 7") == 0,
          "a Vulkan request names its adapter");
    f3d_registry_resolve(&registry, "vulkan", "Unplugged GPU", &selection);
    check(selection.renderer == F3D_RENDERER_VULKAN && selection.adapter == -1 && selection.adapter_fell_back,
          "an adapter that is gone falls back to the backend's default");
    f3d_registry_resolve(&registry, "opengl", "Integrated Graphics 7", &selection);
    check(selection.adapter == -1 && selection.adapter_fell_back, "an adapter of another backend is not taken");
    f3d_registry_resolve(&registry, "banana", nullptr, &selection);
    check(selection.renderer == F3D_RENDERER_OPENGL, "unknown renderer text reads as auto");

    check(f3d_renderer_parse("Vulkan") == F3D_RENDERER_VULKAN && f3d_renderer_parse(nullptr) == F3D_RENDERER_AUTO, "parse reads case and null");
    check(std::strcmp(f3d_renderer_name(F3D_RENDERER_SOFTWARE), "software") == 0 &&
              std::strcmp(f3d_renderer_name(F3D_RENDERER_COUNT), "auto") == 0,
          "names round trip and out of range reads as auto");

    machine.vulkan = 0; // the loader is present but lists no device: Vulkan is not offered, a request falls back to OpenGL
    f3d_registry_build(&registry, &probe);
    f3d_registry_resolve(&registry, "vulkan", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_OPENGL && selection.renderer_fell_back, "Vulkan without devices falls back to OpenGL");
}

static void unimplemented_backend_is_not_drawn()
{
    FakeMachine machine;
    machine.opengl = true;
    machine.vulkan = 1;
    const F3dGpuProbe probe = probe_of(machine);
    F3dRegistry registry;
    f3d_registry_build(&registry, &probe);
    registry.backend[F3D_RENDERER_VULKAN].implemented = false;
    F3dSelection selection;
    f3d_registry_resolve(&registry, "vulkan", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_OPENGL && selection.renderer_fell_back, "a backend the window cannot draw yet falls back");
    registry.backend[F3D_RENDERER_OPENGL].implemented = false;
    f3d_registry_resolve(&registry, "vulkan", "auto", &selection);
    check(selection.renderer == F3D_RENDERER_SOFTWARE, "with nothing else drawable the fallback ends at software");
}

static void system_probe_is_safe()
{
    const F3dGpuProbe* probe = f3d_gpu_system_probe();
    check(probe && probe->vulkan_adapters, "the system probe has a Vulkan step");
    F3dRegistry registry;
    f3d_registry_build(&registry, probe);
    check(registry.backend[F3D_RENDERER_SOFTWARE].available, "the system registry always offers software");
    check(registry.adapters >= 1 && registry.adapters <= F3D_ADAPTER_MAX, "the system registry lists its adapters within bounds");
    F3dSelection selection;
    f3d_registry_resolve(&registry, "vulkan", "auto", &selection);
    check(selection.renderer != F3D_RENDERER_AUTO, "the system registry resolves to a real backend");
}

int main()
{
    software_is_always_there();
    backends_and_adapters_are_listed();
    cvars_resolve_with_fallback();
    unimplemented_backend_is_not_drawn();
    system_probe_is_safe();
    std::puts("f3d_gpu_registry ok");
    return 0;
}
