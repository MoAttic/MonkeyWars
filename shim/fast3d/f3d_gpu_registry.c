/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "f3d_gpu_registry.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#define F3D_VKAPI __stdcall
#else
#include <dlfcn.h>
#define F3D_VKAPI
#endif

static const char *const renderer_names[F3D_RENDERER_COUNT] = {"auto", "opengl", "vulkan", "software"};

const char *f3d_renderer_name(F3dRenderer renderer) {
    return renderer >= 0 && renderer < F3D_RENDERER_COUNT ? renderer_names[renderer] : renderer_names[0];
}

static bool same_text(const char *a, const char *b) {
    for (; *a && *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return *a == *b;
}

F3dRenderer f3d_renderer_parse(const char *text) {
    if (!text) return F3D_RENDERER_AUTO;
    for (int i = 0; i < F3D_RENDERER_COUNT; ++i)
        if (same_text(text, renderer_names[i])) return (F3dRenderer)i;
    return F3D_RENDERER_AUTO;
}

static bool add_adapter(F3dRegistry *registry, F3dRenderer backend, const char *name, bool software) {
    if (registry->adapters >= F3D_ADAPTER_MAX || !name || !name[0]) return false;
    F3dAdapter *adapter = &registry->adapter[registry->adapters++];
    memset(adapter, 0, sizeof *adapter);
    const size_t length = strnlen(name, sizeof adapter->name - 1);
    memcpy(adapter->name, name, length);
    adapter->backend = backend;
    adapter->software = software;
    return true;
}

static void take_probe_adapters(F3dRegistry *registry, F3dRenderer backend,
                                int (*find)(void *, F3dAdapter *, int), void *context) {
    F3dAdapter found[F3D_ADAPTER_MAX];
    const int count = find ? find(context, found, F3D_ADAPTER_MAX) : 0;
    for (int i = 0; i < count && i < F3D_ADAPTER_MAX; ++i)
        add_adapter(registry, backend, found[i].name, found[i].software);
}

void f3d_registry_build(F3dRegistry *registry, const F3dGpuProbe *probe) {
    memset(registry, 0, sizeof *registry);
    registry->backend[F3D_RENDERER_SOFTWARE] = (F3dBackend){true, true};
    if (probe && probe->opengl_available && probe->opengl_available(probe->context)) {
        registry->backend[F3D_RENDERER_OPENGL] = (F3dBackend){true, true};
        take_probe_adapters(registry, F3D_RENDERER_OPENGL, probe->opengl_adapters, probe->context);
    }
    if (probe && probe->vulkan_adapters) {
        const int before = registry->adapters;
        take_probe_adapters(registry, F3D_RENDERER_VULKAN, probe->vulkan_adapters, probe->context);
        registry->backend[F3D_RENDERER_VULKAN].available = registry->adapters > before;
        registry->backend[F3D_RENDERER_VULKAN].implemented = registry->backend[F3D_RENDERER_VULKAN].available;
    }
    add_adapter(registry, F3D_RENDERER_SOFTWARE, "Software Rasterizer", true);
}

int f3d_registry_adapters_of(const F3dRegistry *registry, F3dRenderer backend, int *indexes, int max) {
    int count = 0;
    for (int i = 0; i < registry->adapters && count < max; ++i)
        if (registry->adapter[i].backend == backend) indexes[count++] = i;
    return count;
}

bool f3d_renderer_is_software(const char *name) {
    if (!name || !name[0]) return false;
    static const char *const cpu_drivers[] = {
        "llvmpipe", "softpipe", "swrast", "software",
        "swiftshader", "lavapipe", "microsoft basic render", "gdi generic"
    };
    for (size_t i = 0; i < sizeof cpu_drivers / sizeof *cpu_drivers; ++i) {
        const size_t length = strlen(cpu_drivers[i]);
        for (const char *at = name; *at; ++at) {
            size_t k = 0;
            while (k < length && at[k] && tolower((unsigned char)at[k]) == cpu_drivers[i][k]) ++k;
            if (k == length) return true;
        }
    }
    return false;
}

int f3d_registry_note_active(F3dRegistry *registry, F3dRenderer backend, const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < registry->adapters; ++i)
        if (registry->adapter[i].backend == backend && same_text(registry->adapter[i].name, name)) return i;
    if (!add_adapter(registry, backend, name, f3d_renderer_is_software(name))) return -1;
    return registry->adapters - 1;
}

static F3dRenderer fall_back(const F3dRegistry *registry, F3dRenderer wanted) {
    const F3dBackend *have = &registry->backend[wanted];
    if (have->available && have->implemented) return wanted;
    if (registry->backend[F3D_RENDERER_OPENGL].available && registry->backend[F3D_RENDERER_OPENGL].implemented)
        return F3D_RENDERER_OPENGL;
    return F3D_RENDERER_SOFTWARE;
}

void f3d_registry_resolve(const F3dRegistry *registry, const char *renderer, const char *adapter,
                          F3dSelection *selection) {
    *selection = (F3dSelection){F3D_RENDERER_SOFTWARE, -1, false, false};
    const F3dRenderer wanted = f3d_renderer_parse(renderer);
    if (wanted == F3D_RENDERER_AUTO) {
        selection->renderer = fall_back(registry, F3D_RENDERER_OPENGL);
    } else {
        selection->renderer = fall_back(registry, wanted);
        selection->renderer_fell_back = selection->renderer != wanted;
    }
    if (!adapter || !adapter[0] || same_text(adapter, "auto")) return;
    for (int i = 0; i < registry->adapters; ++i)
        if (registry->adapter[i].backend == selection->renderer && same_text(registry->adapter[i].name, adapter)) {
            selection->adapter = i;
            return;
        }
    selection->adapter_fell_back = true;
}

/* The Vulkan loader, bound at run time. Only the three structures the probe passes are declared here, laid out as the
 * Vulkan headers do, so nothing from the SDK is needed to compile. */
typedef struct {
    uint32_t type;
    const void *next;
    uint32_t flags;
    const void *application;
    uint32_t layers;
    const char *const *layer_names;
    uint32_t extensions;
    const char *const *extension_names;
} VulkanInstanceInfo;

enum { VULKAN_SUCCESS = 0, VULKAN_INSTANCE_INFO = 1, VULKAN_DEVICE_NAME_AT = 20, VULKAN_DEVICE_CPU = 4,
       VULKAN_PROPERTIES_BYTES = 1024, VULKAN_DEVICES_MAX = F3D_ADAPTER_MAX };

typedef void *(F3D_VKAPI *VulkanProcAddr)(void *instance, const char *name);
typedef int (F3D_VKAPI *VulkanCreateInstance)(const VulkanInstanceInfo *info, const void *allocator, void **instance);
typedef void (F3D_VKAPI *VulkanDestroyInstance)(void *instance, const void *allocator);
typedef int (F3D_VKAPI *VulkanEnumerate)(void *instance, uint32_t *count, void **devices);
typedef void (F3D_VKAPI *VulkanProperties)(void *device, void *properties);

static void *open_loader(void) {
#if defined(_WIN32)
    return (void *)LoadLibraryA("vulkan-1.dll");
#elif defined(__APPLE__)
    return dlopen("libvulkan.1.dylib", RTLD_NOW | RTLD_LOCAL);
#elif defined(__ANDROID__)
    return dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
#else
    void *loader = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    return loader ? loader : dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
#endif
}

static void *loader_symbol(void *loader, const char *name) {
#if defined(_WIN32)
    return (void *)GetProcAddress((HMODULE)loader, name);
#else
    return dlsym(loader, name);
#endif
}

static void close_loader(void *loader) {
#if defined(_WIN32)
    FreeLibrary((HMODULE)loader);
#else
    dlclose(loader);
#endif
}

static int vulkan_adapters(void *context, F3dAdapter *out, int max) {
    (void)context;
    void *loader = open_loader();
    if (!loader) return 0;
    int found = 0;
    VulkanProcAddr get = (VulkanProcAddr)loader_symbol(loader, "vkGetInstanceProcAddr");
    VulkanCreateInstance create = get ? (VulkanCreateInstance)get(NULL, "vkCreateInstance") : NULL;
    void *instance = NULL;
    if (create) {
        const VulkanInstanceInfo info = {.type = VULKAN_INSTANCE_INFO};
        if (create(&info, NULL, &instance) != VULKAN_SUCCESS) instance = NULL;
    }
    if (instance) {
        VulkanDestroyInstance destroy = (VulkanDestroyInstance)get(instance, "vkDestroyInstance");
        VulkanEnumerate enumerate = (VulkanEnumerate)get(instance, "vkEnumeratePhysicalDevices");
        VulkanProperties properties = (VulkanProperties)get(instance, "vkGetPhysicalDeviceProperties");
        void *devices[VULKAN_DEVICES_MAX];
        uint32_t count = VULKAN_DEVICES_MAX;
        if (enumerate && properties && enumerate(instance, &count, devices) >= VULKAN_SUCCESS) {
            for (uint32_t i = 0; i < count && found < max && i < VULKAN_DEVICES_MAX; ++i) {
                _Alignas(8) unsigned char block[VULKAN_PROPERTIES_BYTES] = {0};
                properties(devices[i], block);
                uint32_t type;
                memcpy(&type, block + 16, sizeof type);
                memset(&out[found], 0, sizeof out[found]);
                const char *device_name = (const char *)block + VULKAN_DEVICE_NAME_AT;
                memcpy(out[found].name, device_name, strnlen(device_name, sizeof out[found].name - 1));
                out[found].backend = F3D_RENDERER_VULKAN;
                out[found].software = type == VULKAN_DEVICE_CPU;
                if (out[found].name[0]) ++found;
            }
        }
        if (destroy) destroy(instance, NULL);
    }
    close_loader(loader);
    return found;
}

static bool opengl_available(void *context) {
    (void)context;
    return true;
}

static int opengl_adapters(void *context, F3dAdapter *out, int max) {
    (void)context;
    (void)out;
    (void)max;
    return 0; /* the driver's name is known once the window has a context: f3d_registry_note_active */
}

const F3dGpuProbe *f3d_gpu_system_probe(void) {
    static const F3dGpuProbe probe = {NULL, opengl_available, opengl_adapters, vulkan_adapters};
    return &probe;
}
