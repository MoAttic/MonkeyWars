// SPDX-License-Identifier: GPL-3.0-or-later
#include "../fast3d/f3d_mesa_bundle.h"
#include <assert.h>

static char probed[1024];
static bool has_dxil(const char *path)
{
    snprintf(probed, sizeof probed, "%s", path);
    return !strcmp(path, "C:\\game\\dxil.dll");
}
static bool has_nothing(const char *path)
{
    snprintf(probed, sizeof probed, "%s", path);
    return false;
}

static const char *present[4];
static bool has_present(const char *path)
{
    snprintf(probed, sizeof probed, "%s", path);
    for (size_t i = 0; i < sizeof present / sizeof *present; i++)
        if (present[i] && !strcmp(present[i], path))
            return true;
    return false;
}

// The D3D12 driver's siblings: dxil.dll beside libgallium_wgl.dll.
static void d3d12_cases(void)
{
    assert(!f3d_mesa_missing_dll("C:\\game\\libgallium_wgl.dll", has_dxil));
    assert(!strcmp(probed, "C:\\game\\dxil.dll"));
    const char *missing = f3d_mesa_missing_dll("C:\\game\\libgallium_wgl.dll", has_nothing);
    assert(missing && !strcmp(missing, "dxil.dll"));
    assert(f3d_mesa_missing_dll("/opt/x/libgallium_wgl.dll", has_nothing) && !strcmp(probed, "/opt/x/dxil.dll"));
    assert(f3d_mesa_missing_dll("libgallium_wgl.dll", has_nothing) && !strcmp(probed, "dxil.dll"));

    // Only the D3D12 driver loads dxil.dll: llvmpipe from the same libgallium_wgl.dll runs without it.
    assert(f3d_mesa_is_d3d12("D3D12 (Microsoft Basic Render Driver)"));
    assert(f3d_mesa_is_d3d12("D3D12 (NVIDIA GeForce RTX 4070)"));
    assert(!f3d_mesa_is_d3d12("llvmpipe (LLVM 21.1.0, 256 bits)"));
    assert(!f3d_mesa_is_d3d12("GDI Generic"));
    assert(!f3d_mesa_is_d3d12(NULL));
}

// The bundled software OpenGL sits in the software folder beside the game, never beside it: a system opengl32.dll is
// found by name first only when nothing named opengl32.dll lies in the game's own folder.
static void software_cases(void)
{
    char path[256];
    assert(!strcmp(F3D_MESA_SOFTWARE_DIR, "software"));
    assert(f3d_mesa_software_path("C:\\Games\\MonkeyWars\\", "opengl32.dll", path, sizeof path));
    assert(!strcmp(path, "C:\\Games\\MonkeyWars\\software\\opengl32.dll"));
    assert(f3d_mesa_software_path("C:\\Games\\MonkeyWars", "opengl32.dll", path, sizeof path));
    assert(!strcmp(path, "C:\\Games\\MonkeyWars\\software\\opengl32.dll"));
    assert(f3d_mesa_software_path("/opt/mw/", "libgallium_wgl.dll", path, sizeof path));
    assert(!strcmp(path, "/opt/mw/software/libgallium_wgl.dll"));
    assert(f3d_mesa_software_path("", "opengl32.dll", path, sizeof path));
    assert(!strcmp(path, "software\\opengl32.dll"));
    char small[16];
    assert(!f3d_mesa_software_path("C:\\Games\\MonkeyWars\\", "opengl32.dll", small, sizeof small));
    assert(!f3d_mesa_software_path(NULL, "opengl32.dll", path, sizeof path));

    // The bundle is the OpenGL entry DLL and the gallium driver it imports; llvmpipe needs nothing else.
    size_t count = sizeof f3d_mesa_software_dlls / sizeof *f3d_mesa_software_dlls;
    assert(count == 2);
    assert(!strcmp(f3d_mesa_software_dlls[0], "opengl32.dll"));
    assert(!strcmp(f3d_mesa_software_dlls[1], "libgallium_wgl.dll"));

    const char *missing = f3d_mesa_software_missing("C:\\MW\\", has_nothing);
    assert(missing && !strcmp(missing, "opengl32.dll"));
    present[0] = "C:\\MW\\software\\opengl32.dll";
    missing = f3d_mesa_software_missing("C:\\MW\\", has_present);
    assert(missing && !strcmp(missing, "libgallium_wgl.dll"));
    assert(!strcmp(probed, "C:\\MW\\software\\libgallium_wgl.dll"));
    present[1] = "C:\\MW\\software\\libgallium_wgl.dll";
    assert(!f3d_mesa_software_missing("C:\\MW\\", has_present));
    // A base that does not fit reads as a missing bundle.
    char long_base[1100];
    memset(long_base, 'a', sizeof long_base - 1);
    long_base[sizeof long_base - 1] = '\0';
    assert(f3d_mesa_software_missing(long_base, has_present));
}

int main(void)
{
    d3d12_cases();
    software_cases();
    return 0;
}
