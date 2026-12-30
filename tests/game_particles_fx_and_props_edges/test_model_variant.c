/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The model variant an instance asks for, over a recorded resource cache: a request that fails, a
 * variant past the count of the directory and the variant already held. The real request runs, the
 * cache is recorded here. */
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/OBJB.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "test_check.h"

#include <limits.h>

typedef struct StaticObject StaticObject;

extern void **Simpinst_RequestModelVariant(StaticObject *instance, s32 variant);

enum { COUNT = 3, SECTION_KEY = 77 };

char g_simpleObjectModelResourceTagData;
char g_simpModelsIndexText[1];
char g_simpModelText[1];

static s32 directory[1] = {COUNT};
static void *index_table;
static void *model;
static int fail_index, fail_directory, requests, released, chosen;

void *Cache_RequestResource(s32, u32, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    /* The first request of a lookup asks for the object index, a later one for the model itself. */
    if (requests++ == 0 && !chosen)
        return fail_index ? 0 : (void *)&index_table;
    return (void *)&model;
}

void **Cache_RequestWordCountedResource(s32 cache, void **out, s32 key, const void *tag, s32 flags) {
    (void)cache;
    (void)key;
    (void)tag;
    (void)flags;
    if (fail_directory)
        return 0;
    *out = directory;
    return &index_table;
}

s32 GetDirectoryEntry(s32 *table, s32 key, s32 index) {
    (void)table;
    (void)key;
    (void)index;
    return SECTION_KEY;
}

s32 LocatePackSection(void *table, s32 key, s32 index, s32 *size) {
    (void)table;
    (void)key;
    Test_Check(index >= 0 && index < COUNT, "the variant is one the directory holds");
    *size = 16;
    return 1000 + index;
}

void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
    ++released;
}

void Geometry_ModelKeyRegisterIndexedVariant(uint32_t key, int32_t resource_key,
                                             uint32_t variant_index) {
    (void)key;
    (void)resource_key;
    (void)variant_index;
}

void Geometry_ExpandModelWithSentinel(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    (void)argument;
    (void)loadRequest;
}

static void **request(StaticObject *instance, s32 variant) {
    requests = released = 0;
    chosen = variant == instance->animation;
    return Simpinst_RequestModelVariant(instance, variant);
}

int main(void) {
    static StaticObject instance;

    instance.animation = -1;
    fail_index = 1;
    Test_Check(request(&instance, 0) == 0 && released == 0 && instance.animation == -1,
               "no index gives no model");
    fail_index = 0;
    fail_directory = 1;
    Test_Check(request(&instance, 0) == 0 && released == 1 && instance.animation == -1,
               "no directory gives no model and drops the index");
    fail_directory = 0;

    static const s32 asked[] = {0, COUNT - 1, COUNT, COUNT + 1, INT_MAX};
    for (size_t i = 0; i < sizeof asked / sizeof asked[0]; ++i) {
        Test_Check(request(&instance, asked[i]) == &model && released == 2,
                   "a model, and both tables dropped");
        Test_Check(instance.resource == 1000 + asked[i] % COUNT && instance.animation == asked[i],
                   "a variant past the count wraps");
        Test_Check(request(&instance, asked[i]) == &model && released == 0,
                   "the held variant is not looked up again");
    }
    puts("model_variant: ok");
    return 0;
}
