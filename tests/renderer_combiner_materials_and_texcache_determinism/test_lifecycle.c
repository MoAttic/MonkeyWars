/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Texture registry and image cache lifecycle: hit and miss, growth, clear and reload, the table
 * handed to a stub uploader, refused textures, and image cache entries taken, failed, regrown and
 * left behind. Neither cache evicts. The image cache forgets an entry only when its picture is
 * taken. */
#include "renderer/r_draw.h"
#include "renderer/r_imagecache.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include <stdlib.h>
#include <string.h>

enum { TEXTURES = 300, UNTAKEN = 40 };
static const uint64_t KEYS = 600, BAD_KEYS = 100;

static void fill(uint8_t texels[16], uint32_t seed) {
    for (uint32_t i = 0; i < 16; ++i)
        texels[i] = (uint8_t)(seed >> (8u * (i % 4u)));
}

static void test_registry(void) {
    R_RegistryClear();
    uint8_t texels[16];
    fill(texels, 0);
    const uint64_t epoch = R_RegistryEpoch();
    Test_Check(R_TextureFromHandle(0) == NULL && R_TextureFromHandle(R_TEXTURE_NONE) == NULL,
               "an empty registry holds nothing");
    Test_Check(R_RegisterTexture(0, 2, texels) == R_TEXTURE_NONE &&
                   R_RegisterTexture(2, 0, texels) == R_TEXTURE_NONE &&
                   R_RegisterTexture(0, 0, texels) == R_TEXTURE_NONE &&
                   R_RegisterTexture(2, 2, NULL) == R_TEXTURE_NONE &&
                   R_RegisterTexture(UINT32_MAX, UINT32_MAX, texels) == R_TEXTURE_NONE &&
                   R_RegistryTextureCount() == 0,
               "malformed textures are refused");

    const R_Texture *first = NULL;
    for (uint32_t i = 0; i < TEXTURES; ++i) {
        fill(texels, i);
        const uint64_t generation = R_RegistryGeneration();
        Test_Check(R_RegisterTexture(2, 2, texels) == i && R_RegistryGeneration() == generation + 1,
                   "a miss adds one texture");
        if (i == 0)
            first = R_TextureFromHandle(0);
    }
    Test_Check(R_TextureFromHandle(0) == first, "a texture stays put while the tables grow");
    const uint64_t generation = R_RegistryGeneration();
    for (uint32_t i = 0; i < TEXTURES; ++i) {
        fill(texels, i);
        Test_Check(R_RegisterTexture(2, 2, texels) == i, "a hit answers the first handle");
        memset(texels, 0xEE, sizeof texels);
        Test_Check(R_TextureFromHandle(i)->rgba8[0] == (uint8_t)i, "the texels were copied");
    }
    Test_Check(R_RegistryGeneration() == generation && R_RegistryEpoch() == epoch,
               "hits change nothing");
    fill(texels, 0);
    Test_Check(R_RegisterTexture(4, 1, texels) == TEXTURES &&
                   R_RegisterTexture(1, 4, texels) == TEXTURES + 1,
               "the same bytes in another shape are another texture");

    R_MaterialSpec def = R_MaterialDefault(TEXTURES + 2);
    Test_Check(R_RegisterMaterial(&def) == R_MATERIAL_NONE &&
                   R_RegisterMaterial(NULL) == R_MATERIAL_NONE,
               "a material of no texture or no definition is refused");
    def.texture = 0;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    Test_Check(material == 0 && R_MaterialFromHandle(material, NULL), "a material");

    R_RegistryClear();
    Test_Check(R_RegistryEpoch() == epoch + 1 && R_RegistryTextureCount() == 0 &&
                   R_RegistryMaterialCount() == 0 && R_TextureFromHandle(0) == NULL &&
                   !R_MaterialFromHandle(material, NULL) &&
                   R_RegisterMaterial(&def) == R_MATERIAL_NONE,
               "clear drops every handle");
    for (uint32_t i = 0; i < TEXTURES; ++i) {
        fill(texels, TEXTURES - 1 - i);
        Test_Check(R_RegisterTexture(2, 2, texels) == i, "a reload numbers from zero again");
    }
    R_RegistryClear();
    R_RegistryClear();
}

/* What a backend would hold: the texel sum of every texture it was handed. */
typedef struct {
    uint32_t sums[16];
    size_t count;
    unsigned uploads;
} Uploader;

static void upload(Uploader *up, R_Build *build) {
    if (!build->table_changed)
        return;
    const R_Mesh mesh = R_BuildResources(build);
    Test_Check(R_ValidateMesh(&mesh) && mesh.texture_count <= 16 && build->first_new <= up->count,
               "the resource mesh is valid");
    for (size_t i = build->first_new; i < mesh.texture_count; ++i) {
        uint32_t sum = 0;
        for (size_t b = 0; b < (size_t)mesh.textures[i].width * mesh.textures[i].height * 4u; ++b)
            sum += mesh.textures[i].rgba8[b];
        up->sums[i] = sum;
        ++up->uploads;
    }
    up->count = mesh.texture_count;
}

static void build_frame(R_Build *build, Uploader *up) {
    R_CommandList list = {0};
    Test_Check(R_BuildPasses(&list, build, NULL, 0, 640, 480, NULL, R_TEXFILTER_HARDWARE),
               "an empty frame builds");
    upload(up, build);
    R_Free(&list);
}

static void test_upload(void) {
    R_RegistryClear();
    R_Build build = {0};
    Uploader up = {0};
    uint8_t texels[16];
    fill(texels, 1);
    build_frame(&build, &up);
    Test_Check(up.uploads == 0, "nothing to upload");
    R_RegisterTexture(2, 2, texels);
    build_frame(&build, &up);
    fill(texels, 2);
    R_RegisterTexture(2, 2, texels);
    build_frame(&build, &up);
    Test_Check(up.uploads == 2 && build.first_new == 1 && up.sums[0] == 4 && up.sums[1] == 8,
               "only the new texture uploads");
    build_frame(&build, &up);
    Test_Check(!build.table_changed && up.uploads == 2, "a steady frame uploads nothing");
    R_RegistryClear();
    fill(texels, 3);
    R_RegisterTexture(2, 2, texels);
    R_RegisterTexture(1, 4, texels);
    build_frame(&build, &up);
    Test_Check(build.first_new == 0 && up.uploads == 4 && up.count == 2 && up.sums[0] == 12,
               "after a clear the whole table uploads again, even at the old size");
    R_BuildRelease(&build);
    R_BuildRelease(&build);
    R_RegistryClear();
}

static void test_malformed_mesh_textures(void) {
    static const uint8_t texel[4] = {0};
    static const R_Vertex vertices[3] = {0};
    static const uint32_t indices[3] = {0, 1, 2};
    static const R_Material material = {.texture_index = 0};
    static const R_Batch batch = {.index_count = 3};
    static const R_Texture bad[] = {
        {0, 1, texel, 0}, {1, 0, texel, 0}, {1, 1, NULL, 0}, {UINT32_MAX, UINT32_MAX, texel, 0}};
    R_Mesh mesh = {.vertices = vertices,
                   .vertex_count = 3,
                   .indices = indices,
                   .index_count = 3,
                   .texture_count = 1,
                   .materials = &material,
                   .material_count = 1,
                   .batches = &batch,
                   .batch_count = 1};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        mesh.textures = &bad[i];
        Test_Check(!R_ValidateMesh(&mesh), "a malformed texture refuses the mesh");
        R_Pass pass;
        R_PassInit(&pass);
        pass.has_mesh = true;
        pass.mesh = mesh;
        R_CommandList list = {0};
        Test_Check(!R_SubmitPass(&list, &pass) && list.pass_count == 0, "and its pass");
        R_Free(&list);
    }
}

typedef struct {
    unsigned calls;
    Sys_Fence *gate; /* when set, a decode waits here for the signal */
} Decoder;

/* The request is a 32 bit key. A zero width or height, taken from its low bytes, is refused after
 * an allocation. */
static bool decode(void *context, const unsigned char *input, size_t size, R_DecodedImage *out) {
    Decoder *decoder = context;
    if (decoder->gate)
        Sys_FenceWait(decoder->gate, 1);
    else
        ++decoder->calls; /* inline decodes only: the workers never share the counter */
    uint32_t key = 0;
    if (size != sizeof key)
        return false;
    memcpy(&key, input, sizeof key);
    const uint32_t width = key & 7u, height = (key >> 3u) & 7u;
    out->rgba = malloc(width && height ? (size_t)width * height * 4u : 1u);
    if (!out->rgba || !width || !height)
        return false;
    memset(out->rgba, (int)(key & 0xFFu), (size_t)width * height * 4u);
    out->width = width;
    out->height = height;
    return true;
}

static R_ImageStatus ask(R_ImageCache *cache, uint32_t key, R_DecodedImage *out) {
    const R_ImagePart part = {&key, sizeof key};
    return R_ImageCacheRequest(cache, &part, 1, out);
}

static uint32_t good_key(uint32_t i) {
    return (i << 6u) | 9u;
}
static uint32_t bad_key(uint32_t i) {
    return i << 6u;
}

static void test_image_cache_churn(void) {
    for (int cycle = 0; cycle < 2; ++cycle) {
        Decoder decoder = {0};
        R_ImageCache *cache = R_ImageCacheCreate(NULL, decode, &decoder);
        Test_Check(cache != NULL, "cache");
        R_DecodedImage image;
        for (uint32_t i = 0; i < BAD_KEYS; ++i)
            Test_Check(ask(cache, bad_key(i), &image) == R_IMAGE_FAILED && !image.rgba,
                       "a zero dimension image is refused");
        for (int round = 0; round < 2; ++round)
            for (uint32_t i = 0; i < KEYS; ++i) {
                Test_Check(ask(cache, good_key(i), &image) == R_IMAGE_READY && image.width == 1 &&
                               image.height == 1 && image.rgba[0] == (uint8_t)good_key(i),
                           "a taken entry decodes again past many tombstones");
                free(image.rgba);
            }
        for (uint32_t i = 0; i < BAD_KEYS; ++i)
            Test_Check(ask(cache, bad_key(i), &image) == R_IMAGE_FAILED,
                       "a refusal survives growth and rebuilds");
        Test_Check(R_ImageCacheRequest(cache, NULL, 0, &image) == R_IMAGE_FAILED && !image.rgba,
                   "an empty request reaches the decoder and is refused");
        const R_ImageCacheStats stats = R_ImageCacheGetStats(cache);
        Test_Check(decoder.calls == BAD_KEYS + 2 * KEYS + 1 && stats.failed == BAD_KEYS + 1 &&
                       stats.decoded == 2 * KEYS && stats.handed == 2 * KEYS &&
                       stats.deferred == 0 && stats.requests == 2 * BAD_KEYS + 2 * KEYS + 1,
                   "the counters are exact and a new cache starts over");
        R_ImageCacheDestroy(cache);
    }
}

static void test_image_cache_untaken(void) {
    Sys_Jobs *jobs = Sys_JobsCreate(2, (size_t)UNTAKEN * 2);
    Test_Check(jobs != NULL, "pool");
    for (int cycle = 0; cycle < 2; ++cycle) {
        /* The gate holds every decode, so each first ask is PENDING whatever the workers do. */
        Sys_Fence gate;
        Test_Check(Sys_FenceInit(&gate, 0), "gate");
        Decoder decoder = {.gate = &gate};
        R_ImageCache *cache = R_ImageCacheCreate(jobs, decode, &decoder);
        Test_Check(cache != NULL, "cache");
        R_DecodedImage image;
        for (uint32_t i = 0; i < UNTAKEN; ++i)
            Test_Check(ask(cache, good_key(i), &image) == R_IMAGE_PENDING, "queued");
        Sys_FenceSignal(&gate, 1);
        R_ImageCacheWait(cache);
        Test_Check(R_ImageCacheGetStats(cache).decoded == UNTAKEN, "all decoded");
        Test_Check(ask(cache, good_key(0), &image) == R_IMAGE_READY, "one is taken");
        free(image.rgba);
        /* The rest stay READY: destroy frees them, which the leak checker proves. */
        R_ImageCacheDestroy(cache);
        Sys_FenceClose(&gate);
    }
    Sys_JobsDestroy(jobs);
}

int main(void) {
    test_registry();
    test_upload();
    test_malformed_mesh_textures();
    test_image_cache_churn();
    test_image_cache_untaken();
    return 0;
}
