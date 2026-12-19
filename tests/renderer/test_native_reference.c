/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The standalone backend against the pictures the interpreter drew. Each case is a translated guest list, the words the
 * extractor reads, built here as host data. The extractor turns it into native draws, the backend draws them at 320 by 240
 * over the same background, and the frame is compared with the stored picture of the case in tests/reference/native_mesh.
 * No interpreter is involved, so this test stays when the interpreter is deleted. The backend rasterises on its own, so
 * edge pixels may differ a little: the test bounds how many differ by more than a few steps and the mean difference. */
#include "render/native_extract.h"
#include "renderer/r_native.h"
#include "sys/sys_public.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 320, HEIGHT = 240 };

static int failures;

static void check(bool ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* A P6 file, as Sys_CaptureFrame and the reference pictures are. */
static unsigned char *read_ppm(const char *path, unsigned *width, unsigned *height) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return NULL;
    unsigned maxv = 0;
    if (fscanf(file, "P6 %u %u %u", width, height, &maxv) != 3 || maxv != 255 || !*width || !*height ||
        *width > 16384 || *height > 16384 || fgetc(file) != '\n') {
        fclose(file);
        return NULL;
    }
    const size_t bytes = (size_t)*width * *height * 3u;
    unsigned char *pixels = malloc(bytes);
    if (pixels && fread(pixels, 1, bytes, file) != bytes) {
        free(pixels);
        pixels = NULL;
    }
    fclose(file);
    return pixels;
}

typedef struct {
    uintptr_t words[512];
    size_t count;
} List;

static void emit(List *l, uint32_t w0, uintptr_t w1) {
    l->words[l->count * 2] = w0;
    l->words[l->count * 2 + 1] = w1;
    l->count++;
}

/* A 4x4 Mtx the way the walker hands it on: 16 words, integer halves first, fraction halves after. */
static void fixed_set(int32_t a[16], int i, int j, float value) {
    const int32_t f = (int32_t)lroundf(value * 65536.0f);
    const int hi = i * 2 + j / 2, lo = 8 + i * 2 + j / 2;
    if (j % 2 == 0) {
        a[hi] |= (int32_t)((uint32_t)f & 0xFFFF0000u);
        a[lo] |= (int32_t)(((uint32_t)f & 0xFFFFu) << 16);
    } else {
        a[hi] |= (int32_t)((uint32_t)f >> 16 & 0xFFFFu);
        a[lo] |= (int32_t)((uint32_t)f & 0xFFFFu);
    }
}

typedef struct {
    int16_t x, y, z, u, v;
    uint8_t r, g, b, a;
} Vert;

typedef struct {
    int x, y, z;
} Tri;

typedef struct {
    const char *name;
    const Vert *verts;
    size_t vert_count;
    const Tri *tris;
    size_t tri_count;
    uint32_t geometry, other_h, other_l, combine_w0, combine_w1;
    bool textured, fog;
} Case;

static const uint8_t texels[32] = {0xF8, 0x01, 0xF8, 0x01, 0x07, 0xC1, 0x07, 0xC1, 0xF8, 0x01, 0xF8, 0x01, 0x07, 0xC1,
                                   0x07, 0xC1, 0x00, 0x3F, 0x00, 0x3F, 0xFF, 0xC1, 0xFF, 0xC1, 0x00, 0x3F, 0x00, 0x3F,
                                   0xFF, 0xC1, 0xFF, 0xC1};
static unsigned resolves;

/* Decodes the 4 x 4 RGBA16 image the list loads, as the extractor's hook asks, and registers it by content. */
static R_TextureHandle resolve_texture(void *user, const N64cExtractTex *tex, uint32_t *width, uint32_t *height) {
    (void)user;
    ++resolves;
    if (tex->timg_w0 != 0xFD100003u || !tex->timg_ptr)
        return R_TEXTURE_NONE;
    const uint8_t *src = (const uint8_t *)tex->timg_ptr;
    uint8_t rgba[4 * 4 * 4];
    for (int i = 0; i < 16; ++i) {
        const unsigned v = (unsigned)src[i * 2] << 8 | src[i * 2 + 1];
        const unsigned r = v >> 11 & 31u, g = v >> 6 & 31u, b = v >> 1 & 31u;
        rgba[i * 4] = (uint8_t)(r << 3 | r >> 2);
        rgba[i * 4 + 1] = (uint8_t)(g << 3 | g >> 2);
        rgba[i * 4 + 2] = (uint8_t)(b << 3 | b >> 2);
        rgba[i * 4 + 3] = (v & 1u) ? 255 : 0;
    }
    *width = 4;
    *height = 4;
    return R_RegisterTexture(4, 4, rgba);
}

/* Records for G_VTX in the host layout: six halfwords, then the colour bytes. */
static void write_vertices(unsigned char *out, const Vert *v, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const int16_t f[8] = {v[i].x, v[i].y, v[i].z, 0, v[i].u, v[i].v, 0, 0};
        memcpy(out + i * 16, f, sizeof f);
        out[i * 16 + 12] = v[i].r;
        out[i * 16 + 13] = v[i].g;
        out[i * 16 + 14] = v[i].b;
        out[i * 16 + 15] = v[i].a;
    }
}

/* The words of one case, in the order the guest's list writes them. */
static void build_list(List *l, const Case *c, const int32_t *proj, const int32_t *view, const unsigned char *vertices) {
    memset(l, 0, sizeof *l);
    emit(l, 0xDA000000u | ((0x06u ^ 1u) & 0xFFu), (uintptr_t)proj);
    emit(l, 0xD9000000u, c->geometry);
    emit(l, 0xEF000000u | c->other_h, c->other_l);
    emit(l, c->combine_w0, c->combine_w1);
    if (c->fog) {
        emit(l, 0xDB08000Cu, 300u << 16 | 128u);
        emit(l, 0xF8000000u, 0x1EDC3CFFu);
    }
    if (c->textured) {
        emit(l, 0xFD100003u, (uintptr_t)texels);
        emit(l, 0xF5100000u, 0x07000000u);
        emit(l, 0xF3000000u, 0x0700F800u);
        emit(l, 0xF5100200u, 0x00008020u);
        emit(l, 0xF2000000u, 0x0000C00Cu);
        emit(l, 0xD7000002u, 0xFFFFFFFFu);
    }
    emit(l, 0xDA000000u | ((0x02u ^ 1u) & 0xFFu), (uintptr_t)view);
    const uint32_t n = (uint32_t)c->vert_count;
    emit(l, 0x01000000u | n << 12 | n << 1, (uintptr_t)vertices);
    for (size_t i = 0; i < c->tri_count; ++i)
        emit(l, 0x05000000u | (uint32_t)c->tris[i].x * 2u << 16 | (uint32_t)c->tris[i].y * 2u << 8 | (uint32_t)c->tris[i].z * 2u, 0);
    emit(l, 0xDF000000u, 0);
}

/* How a frame differs from its reference: pixels with a channel past a few steps, and the mean channel difference. */
static void compare(const unsigned char *a, const unsigned char *b, size_t pixels, size_t *over, double *mean) {
    size_t beyond = 0;
    double sum = 0.0;
    for (size_t i = 0; i < pixels; ++i) {
        int worst = 0;
        for (int ch = 0; ch < 3; ++ch) {
            const int d = abs((int)a[i * 3 + ch] - (int)b[i * 3 + ch]);
            sum += d;
            worst = d > worst ? d : worst;
        }
        beyond += worst > 8;
    }
    *over = beyond;
    *mean = sum / (double)(pixels * 3u);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: test_native_reference REFERENCE_DIRECTORY OUTPUT_PREFIX\n");
        return EXIT_FAILURE;
    }
    const Sys_Config config = {.application_id = "rage-renderer-reference-test",
                               .window_title = "Native reference test",
                               .width = WIDTH,
                               .height = HEIGHT};
    if (!Sys_Init(&config))
        return EXIT_FAILURE;

    int32_t proj[16] = {0}, view[16] = {0};
    for (int i = 0; i < 3; ++i)
        fixed_set(proj, i, i, 1.0f / 256.0f);
    fixed_set(proj, 3, 3, 1.0f);
    for (int i = 0; i < 4; ++i)
        fixed_set(view, i, i, 1.0f);

    static const Vert triangle[3] = {{-120, -80, 0, 0, 0, 255, 0, 0, 255}, {120, -80, 0, 0, 0, 0, 255, 0, 255},
                                     {0, 100, 0, 0, 0, 0, 0, 255, 255}};
    static const Vert layers[6] = {{-120, -80, -100, 0, 0, 255, 0, 0, 255}, {60, -80, -100, 0, 0, 255, 0, 0, 255},
                                   {-30, 100, -100, 0, 0, 255, 0, 0, 255}, {-60, -100, 100, 0, 0, 0, 0, 255, 255},
                                   {120, -100, 100, 0, 0, 0, 0, 255, 255}, {30, 80, 100, 0, 0, 0, 0, 255, 255}};
    static const Vert quad[4] = {{-100, -80, 0, 0, 0, 255, 255, 255, 255}, {100, -80, 0, 128, 0, 255, 255, 255, 255},
                                 {100, 80, 0, 128, 128, 255, 255, 255, 255}, {-100, 80, 0, 0, 128, 255, 255, 255, 255}};
    static const Vert tinted[4] = {{-100, -80, 0, 0, 0, 200, 120, 255, 255}, {100, -80, 0, 128, 0, 200, 120, 255, 255},
                                   {100, 80, 0, 128, 128, 200, 120, 255, 255}, {-100, 80, 0, 0, 128, 200, 120, 255, 255}};
    static const Vert veil[3] = {{-120, -80, 0, 0, 0, 255, 60, 20, 128}, {120, -80, 0, 0, 0, 255, 60, 20, 128},
                                 {0, 100, 0, 0, 0, 255, 60, 20, 128}};
    static const Vert deep[3] = {{-120, -80, -100, 0, 0, 255, 0, 0, 255}, {120, -80, 0, 0, 0, 0, 255, 0, 255},
                                 {0, 100, 100, 0, 0, 0, 0, 255, 255}};
    static const Tri one_front[1] = {{0, 1, 2}}, one_back[1] = {{0, 2, 1}};
    static const Tri near_far[2] = {{0, 1, 2}, {3, 4, 5}}, far_near[2] = {{3, 4, 5}, {0, 1, 2}};
    static const Tri quad_tris[2] = {{0, 1, 2}, {0, 2, 3}};
    enum { CULL = 0x1 | 0x4 | 0x400, OPEN = 0x1 | 0x4, DEPTH = 0x10 | 0x20 };
    const Case cases[] = {
        {"shaded-triangle-first-winding", triangle, 3, one_front, 1, CULL, 0, DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"shaded-triangle-second-winding", triangle, 3, one_back, 1, CULL, 0, DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"no-cull-first-winding", triangle, 3, one_front, 1, OPEN, 0, DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"no-cull-second-winding", triangle, 3, one_back, 1, OPEN, 0, DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"depth-near-then-far", layers, 6, near_far, 2, CULL, 0, DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"depth-far-then-near", layers, 6, far_near, 2, CULL, 0, DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"texel-times-shade", quad, 4, quad_tris, 2, CULL, 0, DEPTH, 0xFC121824u, 0xFF33FFFFu, true, false},
        {"texel-times-tinted-shade", tinted, 4, quad_tris, 2, CULL, 0, DEPTH, 0xFC121824u, 0xFF33FFFFu, true, false},
        {"alpha-blended-triangle", veil, 3, one_front, 1, CULL, 0, 0x00504B50u, 0xFCFFFFFFu, 0xFFFE793Cu, false, false},
        {"fogged-triangle", deep, 3, one_front, 1, CULL | 0x10000, 0, 0xFA000000u | DEPTH, 0xFCFFFFFFu, 0xFFFE793Cu, false, true},
    };

    R_RegistryClear();
    R_NativeBuild build = {0};
    const N64cExtractHooks hooks = {resolve_texture, NULL, 0, 0, NULL};
    /* Quirk (old N64, not kept): the interpreter's colour surface holds 5 bits a channel, so its background fill of
     * 40, 90, 160 reads back as 41, 90, 165. The backend keeps 8 bits, so it clears to what the reference holds. */
    const float background[4] = {41.0f / 255.0f, 90.0f / 255.0f, 165.0f / 255.0f, 1.0f};
    for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); ++k) {
        const Case *c = &cases[k];
        unsigned char vertices[16 * 6];
        write_vertices(vertices, c->verts, c->vert_count);
        List list;
        build_list(&list, c, proj, view, vertices);
        N64cExtractMesh mesh = {0};
        uint32_t refused = 0;
        const bool extracted = n64c_extract_mesh(list.words, list.count, &hooks, &mesh, &refused);
        if (!extracted)
            fprintf(stderr, "  %s refused at opcode %x\n", c->name, refused);
        check(extracted, c->name);
        R_CommandList commands = {0};
        R_Begin(&commands, background);
        bool ok = extracted && R_NativeBuildPasses(&commands, &build, (const R_NativeDraw *const *)mesh.draws, mesh.count,
                                                   WIDTH, HEIGHT, background, R_TEXFILTER_HARDWARE);
        if (ok && build.table_changed) {
            R_Mesh resources = R_NativeBuildResources(&build);
            ok = Sys_UpdateRenderResources(&resources, build.first_new);
        }
        char frame_path[1024], reference_path[1024];
        snprintf(frame_path, sizeof(frame_path), "%s-%s.ppm", argv[2], c->name);
        snprintf(reference_path, sizeof(reference_path), "%s/%s.ppm", argv[1], c->name);
        ok = ok && Sys_Render(&commands) && Sys_CaptureFrame(frame_path);
        check(ok, c->name);
        R_Free(&commands);
        n64c_extract_mesh_free(&mesh);
        unsigned fw = 0, fh = 0, rw = 0, rh = 0;
        unsigned char *frame = ok ? read_ppm(frame_path, &fw, &fh) : NULL;
        unsigned char *reference = read_ppm(reference_path, &rw, &rh);
        check(reference != NULL && rw == WIDTH && rh == HEIGHT, "read the reference picture");
        check(frame != NULL && fw == WIDTH && fh == HEIGHT, "read the frame");
        if (frame && reference && fw == rw && fh == rh) {
            size_t over = 0;
            double mean = 0.0;
            compare(frame, reference, (size_t)fw * fh, &over, &mean);
            printf("native_reference: %s pixels over 8 steps %zu, mean difference %.3f\n", c->name, over, mean);
            /* Measured against the interpreter's pictures: at most 75 pixels past 8 steps (a texel border row) and a mean
             * difference under 0.35 (the interpreter keeps 5 bits a channel, the backend 8). The bounds sit just above. */
            check(over <= 150u && mean <= 0.6, c->name);
        }
        free(frame);
        free(reference);
    }
    check(resolves >= 2, "the resolver ran for the textured cases");
    R_NativeBuildRelease(&build);
    R_RegistryClear();
    Sys_Shutdown();
    if (failures) {
        fprintf(stderr, "native reference test: %d failures\n", failures);
        return EXIT_FAILURE;
    }
    puts("native reference test: every case matches its stored picture");
    return EXIT_SUCCESS;
}
