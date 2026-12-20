/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A 3D mesh through the standalone present reaches the backend whole, frame after frame. The present keeps its draw memory,
 * its pass array and its normal blocks from frame to frame, so this checks what the backend is handed on the second, third
 * and later frames, when that memory is reused: each mesh pass holds the stored mesh's own vertices, indices, normals,
 * texture and draw state, in the order the list gave. The backend here is a fake that reads the passes at the moment a
 * real one would encode them. */
#include "gfx/n64c_dl.h"
#include "render/native_list.h"
#include "render/native_present.h"
#include "render/native_render.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

enum { OP_ENDDL = 0xDF, MESHES = 3, TRIS = 40, VERTS = TRIS * 3 };

typedef struct {
    R_Vertex vertices[VERTS];
    uint32_t indices[VERTS];
    float normals[VERTS][3];
} Mesh;

static Mesh meshes[MESHES];
static R_TextureHandle mesh_texture[MESHES];
static bool lit[MESHES];
static size_t mesh_passes, bad_passes;
static float expect_projection[16];

static bool fake_update(void *user, const R_Mesh *resources, size_t keep) {
    (void)user;
    (void)resources;
    (void)keep;
    return true;
}

/* What a real backend reads when it encodes: every mesh pass, in order, must be the stored mesh it came from. */
static bool fake_render(void *user, const R_CommandList *commands) {
    (void)user;
    size_t next = 0;
    mesh_passes = bad_passes = 0;
    if (!R_Validate(commands))
        return false;
    for (size_t p = 0; p < commands->pass_count; ++p) {
        const R_Pass *pass = &commands->passes[p];
        if (!pass->has_mesh || pass->mesh.vertex_count != VERTS)
            continue;
        const size_t m = next++ % MESHES;
        ++mesh_passes;
        bool ok = !memcmp(pass->mesh.vertices, meshes[m].vertices, sizeof meshes[m].vertices) &&
                  !memcmp(pass->mesh.indices, meshes[m].indices, sizeof meshes[m].indices) &&
                  pass->mesh.index_count == VERTS && pass->mesh.material_count == 1 && pass->mesh.batch_count == 1 &&
                  pass->mesh.materials[0].texture_index == mesh_texture[m] &&
                  pass->mesh.texture_count > mesh_texture[m] && pass->mesh.textures[mesh_texture[m]].width == 8 &&
                  pass->draw_state_count == 1 && pass->draw_states[0].depth_test && pass->draw_states[0].depth_write &&
                  pass->lit == lit[m];
        if (lit[m])
            ok = ok && pass->mesh.normals && pass->lights &&
                 !memcmp(pass->mesh.normals, meshes[m].normals, sizeof meshes[m].normals);
        if (!ok)
            ++bad_passes;
    }
    return true;
}

static void put(uintptr_t *list, size_t at, uintptr_t w0, uintptr_t w1) {
    list[at * 2] = w0;
    list[at * 2 + 1] = w1;
}

int main(void) {
    const N64cPresentBackend backend = {fake_update, fake_render, NULL, NULL};
    N64cNativePresent *present = n64c_native_present_open(&backend);
    check(present != NULL, "the present opens");
    if (!present)
        return EXIT_FAILURE;
    R_RegistryClear();
    memset(expect_projection, 0, sizeof expect_projection);

    /* Three meshes of 40 triangles each, each with its own texture, colours and normals: the first lit, the others plain. Their depth state is the one a world mesh has. */
    uint64_t ids[MESHES];
    for (int m = 0; m < MESHES; ++m) {
        uint8_t texels[8 * 8 * 4];
        for (size_t i = 0; i < sizeof texels; ++i)
            texels[i] = (uint8_t)(i * 5u + (unsigned)m * 61u + 1u);
        mesh_texture[m] = R_RegisterTexture(8, 8, texels);
        R_MaterialDef def = R_MaterialDefault(mesh_texture[m]);
        def.state.depth_test = def.state.depth_write = true;
        const R_MaterialHandle material = R_RegisterMaterial(&def);
        for (int v = 0; v < VERTS; ++v) {
            const float f = (float)(v + 1) * 0.013f + (float)m;
            meshes[m].vertices[v] = (R_Vertex){.position = {f, -f * 0.5f, -2.0f - f}, .uv = {f * 0.1f, f * 0.2f}};
            meshes[m].vertices[v].color[0] = 0.25f + 0.2f * (float)m;
            meshes[m].vertices[v].color[1] = 0.5f;
            meshes[m].vertices[v].color[2] = 1.0f - 0.1f * (float)v / VERTS;
            meshes[m].vertices[v].color[3] = 1.0f;
            meshes[m].indices[v] = (uint32_t)v;
            meshes[m].normals[v][0] = 0.0f;
            meshes[m].normals[v][1] = 0.6f;
            meshes[m].normals[v][2] = 0.8f;
        }
        lit[m] = m == 0;
        R_NativeDraw draw;
        R_NativeDrawInit(&draw);
        draw.vertices = meshes[m].vertices;
        draw.vertex_count = VERTS;
        draw.indices = meshes[m].indices;
        draw.index_count = VERTS;
        draw.material = material;
        draw.projection[0] = draw.projection[5] = 1.0f;
        draw.projection[10] = -1.02f;
        draw.projection[11] = -1.0f;
        draw.projection[14] = -0.2f;
        draw.ref_width = 320.0f;
        draw.ref_height = 240.0f;
        if (lit[m]) {
            draw.lit = true;
            draw.normals = (const float(*)[3])meshes[m].normals;
        }
        R_NativeDraw *stored = R_NativeDrawClone(&draw);
        check(stored != NULL, "a mesh draw is valid");
        if (!stored)
            return EXIT_FAILURE;
        ids[m] = n64c_native_render_submit_draw(stored);
        R_NativeDrawFree(stored);
        check(ids[m] != 0, "the draw store takes the mesh");
    }

    /* Two lists: the three meshes with a fill and a rectangle between them, and the three meshes alone. */
    uintptr_t dl_a[64], dl_b[64];
    size_t at = 0;
    memset(dl_a, 0, sizeof dl_a);
    memset(dl_b, 0, sizeof dl_b);
    put(dl_a, at++, N64C_DL_MARKER,
        (uintptr_t)n64c_dl_fill_color_marker(n64c_dl_fill_color_w0(0, 0, 0), n64c_dl_fill_color_w1(255)));
    put(dl_a, at++, N64C_DL_MARKER,
        (uintptr_t)n64c_dl_fill_rect_marker(n64c_dl_fill_rect_w0(0, 0), n64c_dl_fill_rect_w1(320, 240)));
    for (int m = 0; m < MESHES; ++m)
        put(dl_a, at++, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(ids[m]), n64c_dl_draw_w1(ids[m])));
    put(dl_a, at++, (uintptr_t)OP_ENDDL << 24, 0);
    at = 0;
    for (int m = 0; m < MESHES; ++m)
        put(dl_b, at++, N64C_DL_MARKER, (uintptr_t)n64c_dl_draw_marker(n64c_dl_draw_w0(ids[m]), n64c_dl_draw_w1(ids[m])));
    put(dl_b, at++, (uintptr_t)OP_ENDDL << 24, 0);

    N64cList list_a, list_b;
    memset(&list_a, 0, sizeof list_a);
    memset(&list_b, 0, sizeof list_b);
    check(n64c_native_list_walk(dl_a, &list_a) && n64c_native_list_walk(dl_b, &list_b), "the lists are read");

    N64cPresentStats stats;
    const float clear[4] = {0, 0, 0, 1};
    for (int f = 0; f < 12; ++f) {
        const N64cList *list = f % 3 == 1 ? &list_b : &list_a; /* the frame shape changes, as a game's does */
        check(n64c_native_present_list(present, list, true, 1280, 720, clear, &stats), "a frame draws");
        check(mesh_passes == MESHES, "every mesh of the frame reaches the backend as a pass");
        check(bad_passes == 0, "every mesh pass holds its stored mesh, texture, normals and state");
        if (bad_passes)
            fprintf(stderr, "  frame %d: %zu of %zu mesh passes differ from their stored mesh\n", f, bad_passes, mesh_passes);
    }

    n64c_native_list_free(&list_a);
    n64c_native_list_free(&list_b);
    n64c_native_present_close(present);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
