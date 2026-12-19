/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The capture test for a lit animated actor list, the shape Gobjinst_DrawVisibleCachedActor writes for the Trials 3D
 * preview: a viewport, a projection, a lit state, a root pose, and a batch called with G_DL that draws one limb under
 * its own pose each. Each limb must become its own native draw with the pose it was drawn under, lit through that pose,
 * with its own scissor, and the list must follow the call. The same list runs through n64c_extract_mesh and through the
 * ordered rewrite (n64c_extract_rewrite) the observer uses on every translated root. */
#include "actor_list.h"
#include "render/native_extract.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void check(int cond, const char *msg)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", msg);
        failures++;
    }
}

typedef struct {
    int32_t proj[16], root[16], limb_a[16], limb_b[16];
    unsigned char dir[16], amb[16], verts_a[48], verts_b[48];
    int16_t viewport[8];
    ActorList batch, list;
} Fixture;

static void build(Fixture *f)
{
    static const int16_t whole_screen[8] = {640, -480, 511, 0, 640, 480, 511, 0};
    memset(f, 0, sizeof *f);
    memcpy(f->viewport, whole_screen, sizeof whole_screen);
    actor_pose(f->proj, 0.0f, 0.0f, 0.0f, 0);
    actor_pose(f->root, 10.0f, 0.0f, 0.0f, 0);
    actor_pose(f->limb_a, 0.0f, 5.0f, 0.0f, 0);
    actor_pose(f->limb_b, 0.0f, 0.0f, 7.0f, 1); /* a limb turned over */
    actor_light(f->dir, 255, 128, 0, 0, 0, 127);
    actor_light(f->amb, 64, 64, 64, 0, 0, 0);
    actor_vertices(f->verts_a, 0, 0, 127, 200);
    actor_vertices(f->verts_b, 0, 0, 127, 255);

    actor_limb(&f->batch, f->limb_a, f->verts_a);
    actor_emit(&f->batch, 0xED000000u, 320u * 4u << 12 | 120u * 4u); /* the top half of the screen */
    actor_limb(&f->batch, f->limb_b, f->verts_b);
    actor_emit(&f->batch, 0xDF000000u, 0);

    actor_emit(&f->list, 0xDC000000u | 1u << 19 | 0x08u, (uintptr_t)f->viewport);
    actor_emit(&f->list, ACTOR_MTX(ACTOR_MTX_PROJECTION_LOAD), (uintptr_t)f->proj);
    actor_lit_state(&f->list, f->dir, f->amb);
    actor_emit(&f->list, ACTOR_MTX(ACTOR_MTX_LOAD), (uintptr_t)f->root);
    actor_emit(&f->list, 0xDE000000u, (uintptr_t)f->batch.words); /* the model batch, called */
    actor_emit(&f->list, 0xDF000000u, 0);
}

static void check_limbs(const R_NativeDraw *a, const R_NativeDraw *b, const char *via)
{
    char msg[160];
    snprintf(msg, sizeof msg, "%s: both limbs are lit draws with normals", via);
    check(a->lit && a->normals && b->lit && b->normals, msg);
    snprintf(msg, sizeof msg, "%s: the first limb is drawn under root times its pose", via);
    check(a->model[12] == 10.0f && a->model[13] == 5.0f, msg);
    snprintf(msg, sizeof msg, "%s: the second limb keeps its own pose after a pop", via);
    check(b->model[12] == 10.0f && b->model[14] == 7.0f && b->model[5] == -1.0f, msg);
    snprintf(msg, sizeof msg, "%s: the facing limb is lit by the light and ambient", via);
    check(fabsf(a->vertices[0].color[0] - 1.0f) < 0.01f, msg);
    snprintf(msg, sizeof msg, "%s: the turned limb is lit through its pose, ambient only", via);
    check(fabsf(b->vertices[0].color[0] - 64.0f / 255.0f) < 0.01f, msg);
    snprintf(msg, sizeof msg, "%s: the vertex alpha survives lighting", via);
    check(fabsf(a->vertices[0].color[3] - 200.0f / 255.0f) < 0.01f, msg);
    snprintf(msg, sizeof msg, "%s: a whole screen viewport is no viewport", via);
    check(!a->viewport.enabled, msg);
    snprintf(msg, sizeof msg, "%s: the first limb has no scissor", via);
    check(!a->scissor.enabled, msg);
    snprintf(msg, sizeof msg, "%s: the second limb is cut by the scissor set before it, in the design space", via);
    check(b->scissor.enabled && b->scissor.x == 0 && b->scissor.height == 480 && b->ref_width == 1280.0f, msg);
}

static void trials_preview_actor(void)
{
    Fixture f;
    N64cExtractMesh mesh;
    uint32_t refused = 0;
    build(&f);
    check(n64c_extract_mesh(f.list.words, f.list.count, NULL, &mesh, &refused), "the actor list extracts through its call");
    check(mesh.count == 2, "each limb pose is its own draw");
    if (mesh.count == 2)
        check_limbs(mesh.draws[0], mesh.draws[1], "mesh");
    n64c_extract_mesh_free(&mesh);
}

/* The rewrite: a fake store keeps a clone of each submitted draw and a fake arena hands out the copies. */
static R_NativeDraw *stored[8];
static size_t stored_count;
static void *blocks[64];
static size_t blocks_used;

static void *rw_alloc(void *user, size_t bytes)
{
    (void)user;
    void *p = blocks_used < 64 ? calloc(1, bytes) : NULL;
    if (p)
        blocks[blocks_used++] = p;
    return p;
}

static uint64_t rw_submit(void *user, const R_NativeDraw *draw)
{
    (void)user;
    if (stored_count >= 8)
        return 0;
    stored[stored_count] = R_NativeDrawClone(draw);
    return stored[stored_count] ? ++stored_count : 0;
}

static void trials_preview_rewrite(void)
{
    Fixture f;
    const N64cExtractRewrite rw = {rw_alloc, rw_submit, NULL, NULL};
    N64cRewriteStats stats;
    build(&f);
    stored_count = 0;
    blocks_used = 0;
    const uintptr_t *out = n64c_extract_rewrite(f.list.words, NULL, &rw, &stats);
    check(out != NULL, "the actor root is rewritten");
    check(!stats.poisoned, "no command of the actor list stops the covering");
    check(stats.draws == 2 && stats.covered == 2 && stats.kept == 0, "both limb triangles are covered, none stays guest");
    if (stored_count == 2)
        check_limbs(stored[0], stored[1], "rewrite");
    else
        check(0, "two draws stored by the rewrite");
    for (size_t i = 0; i < stored_count; i++)
        R_NativeDrawFree(stored[i]);
    for (size_t i = 0; i < blocks_used; i++)
        free(blocks[i]);
}

int main(void)
{
    trials_preview_actor();
    trials_preview_rewrite();
    if (failures)
        return 1;
    printf("native_actor: all checks passed\n");
    return 0;
}
