/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Renderer and adapter registry of the Fast3D window: which backends the operating system offers (OpenGL, Vulkan,
 * the software rasterizer), which adapters each one lists, and how the r_renderer and r_adapter cvars resolve against
 * them with a safe fallback that always ends at software. Pure functions over a probe the host supplies, so every rule
 * is a unit test. The real probe loads the Vulkan loader at run time (dlopen or LoadLibrary), so no Vulkan SDK is
 * needed to compile. */
#ifndef F3D_GPU_REGISTRY_H
#define F3D_GPU_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    F3D_RENDERER_AUTO,
    F3D_RENDERER_OPENGL,
    F3D_RENDERER_VULKAN,
    F3D_RENDERER_SOFTWARE,
    F3D_RENDERER_COUNT
} F3dRenderer;

enum { F3D_ADAPTER_MAX = 8, F3D_ADAPTER_NAME = 128 };

typedef struct {
    char name[F3D_ADAPTER_NAME];
    F3dRenderer backend;
    bool software; /* a CPU rasterizer, not a GPU */
} F3dAdapter;

typedef struct {
    bool available;   /* the operating system offers it */
    bool implemented; /* the window can draw with it now */
} F3dBackend;

typedef struct {
    F3dBackend backend[F3D_RENDERER_COUNT];
    F3dAdapter adapter[F3D_ADAPTER_MAX];
    int adapters;
} F3dRegistry;

/* What the host can tell: each call fills at most max adapters and returns the number it found. */
typedef struct {
    void *context;
    bool (*opengl_available)(void *context);
    int (*opengl_adapters)(void *context, F3dAdapter *out, int max);
    int (*vulkan_adapters)(void *context, F3dAdapter *out, int max); /* 0 when the loader is absent */
} F3dGpuProbe;

/* The probe that reads this machine: OpenGL is offered where the window can make a context, Vulkan where the loader
 * library is present and vkEnumeratePhysicalDevices lists a device. */
const F3dGpuProbe *f3d_gpu_system_probe(void);

/* Builds the registry from a probe. Software is always available and always implemented. Vulkan is listed with the
 * devices the loader reports, and is drawn through OpenGL until a Vulkan Fast3D backend is in the window. */
void f3d_registry_build(F3dRegistry *registry, const F3dGpuProbe *probe);

typedef struct {
    F3dRenderer renderer; /* the backend the window opens, never AUTO */
    int adapter;          /* index into registry->adapter, or -1 for the backend's default */
    bool renderer_fell_back;
    bool adapter_fell_back;
} F3dSelection;

/* Names of the r_renderer cvar. Unknown text reads as auto. */
const char *f3d_renderer_name(F3dRenderer renderer);
F3dRenderer f3d_renderer_parse(const char *text);

/* Resolves the cvars: r_renderer is auto, opengl, vulkan or software, r_adapter is auto or an adapter's name (case
 * ignored). A backend that is absent or not yet drawable falls back to OpenGL, then to software. An adapter that is not
 * listed for the chosen backend falls back to the backend's default. */
void f3d_registry_resolve(const F3dRegistry *registry, const char *renderer, const char *adapter,
                          F3dSelection *selection);

/* True when a GL/Vulkan renderer string names a CPU software rasterizer (llvmpipe, SwiftShader, lavapipe, WARP, etc.). */
bool f3d_renderer_is_software(const char *name);

/* Records the adapter a context is really using (the OpenGL driver's renderer string, say), adding it to the registry
 * when it is not listed. Returns its index, or -1 when the list is full. A name of a CPU rasterizer is marked software. */
int f3d_registry_note_active(F3dRegistry *registry, F3dRenderer backend, const char *name);

/* The adapters of one backend, in listing order: fills indexes (into registry->adapter) and returns the count. */
int f3d_registry_adapters_of(const F3dRegistry *registry, F3dRenderer backend, int *indexes, int max);

#ifdef __cplusplus
}
#endif
#endif
