
/* Packs a collision mesh into one allocated block: copies the node's vertex list, the triangle source
   and the trailing chunk behind a five-offset header, builds a 0x20-byte triangle record per source
   face, lowers the world's minimum height to every triangle vertex, and flags triangles whose group
   bit, callback or neighbours mark them with the default surface mask. */
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/LONE/g_defaultCameraSurfaceType.H"
#include "COMMON/PACKED.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/OBJB.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "RENDER/GETPACKSECTION.H"
#include "PORT/GAME_FAIL.H"
#include "OVLGAME/SCENE/SCENE_BUILDCOLLISIONGEOMETRY.H"
struct CacheResourceBlockView;
extern struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 cache, void *handle, s32 total);
extern void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle, struct CacheResourceBlockView *replacement);













extern void *GetSizedPackSection(void * node, s32 index, s32 *size);
extern s32 GetPackSectionSize(s32 *table, s32 index);

/* A face past the end of the level's bitmap of size bytes is not set. */
static inline s32 testBit(s32 n, const u8 *bits, s32 size) {
    u32 mask = 1U << ((u32)n & 7U);

    if (n / 8 >= size) {
        return 0;
    }
    return (s32)(bits[n / 8] & mask);
}

/* Vertex and face sections hold records of one size each. */
static bool wrong_record_size(s32 section, const s32 *dimensions) {
    if (dimensions[1] <= 0) {
        return false;
    }
    if (section == 1) {
        return dimensions[0] != (s32)sizeof(CollisionBuildVertex);
    }
    return section == 2 && dimensions[0] != (s32)sizeof(CollisionBuildFace);
}

/* Stops the game unless section i starts inside the mesh after the one before it, and holds the two dimensions and the
   rows times columns bytes they name. */
static void checkSection(const void *mesh, s32 size, s32 i) {
    const u32 *words = mesh;
    const u32 end = (u32)i + 1U < words[0] ? words[2 + i] : words[1 + words[0]];
    if (words[1 + i] > end || end > (u32)size || end - words[1 + i] < 8U) {
        G_Fatal("collision section %d does not fit the mesh of %d bytes", i, size);
    }
    const s32 *dimensions = (const s32 *)(const void *)((const u8 *)mesh + words[1 + i]);
    if (dimensions[0] < 0 || dimensions[1] < 0 ||
        (s64)dimensions[0] * dimensions[1] > (s64)(end - words[1 + i] - 8U)) {
        G_Fatal("collision section %d is shorter than its records", i);
    }
    if (wrong_record_size(i, dimensions)) {
        G_Fatal("collision section %d has records of %d bytes", i, dimensions[0]);
    }
}

/* Stops the game unless the size bytes of a collision mesh hold its four sections: each starts inside the mesh after
   the one before it, and holds the two dimensions and the rows times columns bytes they name. A vertex and a face have
   the size of their records. */
static void checkMesh(const void *mesh, s32 size) {
    const u32 *words = mesh;

    if (size < 24 || words[0] < 4 || words[0] > (u32)size / 4 - 2) {
        G_Fatal("the collision mesh of %d bytes does not hold its sections", size);
    }
    for (s32 i = 0; i < 4; i++) {
        checkSection(mesh, size, i);
    }
}

/* A face names three vertices and up to three neighbours, 0xFFFF for none. */
static void checkFace(const CollisionBuildFace *face, s32 j, s32 nverts, s32 ntris) {
    for (s32 i = 0; i < 3; i++) {
        const bool strayNeighbour = face->second[i] != 0xFFFF && face->second[i] >= ntris;
        if (face->first[i] >= nverts || strayNeighbour) {
            G_Fatal("collision face %d names a vertex or a neighbour the mesh has not", j);
        }
    }
}

/* Keeps the lowest height of any vertex of the level. */
static void lower_floor(Shared_World *world, const CollisionBuildTriangle *tri) {
    for (s32 i = 0; i < 3; i++) {
        f32 y = ((const CollisionBuildVertex *)(tri->fields.v[i]))->y;
        if (!(y <= world->resources.minimumCollisionY)) {
            y = world->resources.minimumCollisionY;
        }
        world->resources.minimumCollisionY = y;
    }
}

/* Sets the flags and the surface of triangle j, from the bits the level holds for it. */
static void flag_triangle(const Shared_World *world, CollisionBuildTriangle *tri, s32 j) {
    int *group = (void *)GetPackSection(
        (void *)GetPackSection((void *)GetPackSection(((void *)(world->secondaryLevels)), 0), world->level), 0);
    GetPackSection(group, 0);
    const s32 bitsSize = GetPackSectionSize(group, 1);
    u8 *bits = (void *)GetPackSection(group, 1);
    if (testBit(j, bits, bitsSize)) {
        tri->fields.flags = (u16)(tri->fields.flags | 0x400U);
    }
    if (!((u32)tri->fields.mask & (u32)g_defaultCameraSurfaceType)) {
        tri->fields.mask = g_defaultCameraSurfaceType;
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        tri->fields.mask = g_defaultCameraSurfaceType;
    }
    if ((u32)tri->fields.flags & 0x2000U) {
        tri->fields.mask = g_defaultCameraSurfaceType;
    }
}

/* A triangle beside one flagged 0x2000 takes the default surface. */
static void surface_beside_flagged(CollisionBuildTriangle *tris, s32 ntris) {
    for (s32 j = 0; j < ntris; j++) {
        CollisionBuildTriangle *tri = &tris[j];
        for (s32 k = 0; k < 3; k++) {
            const CollisionBuildTriangle *adjacent = (const CollisionBuildTriangle *)(tri->fields.adj[k]);
            if (adjacent != nullptr && ((u32)adjacent->fields.flags & 0x2000U)) {
                tri->fields.mask = g_defaultCameraSurfaceType;
            }
        }
    }
}

/* Unpacks each face into a triangle and finishes it. */
static void build_triangles(Shared_World *world, CollisionBuildTriangle *tris, CollisionBuildFace *faces,
                            CollisionBuildVertex *verts, s32 nverts, s32 ntris) {
    for (s32 j = 0; j < ntris; j++) {
        CollisionBuildTriangle *tri = &tris[j];
        checkFace(&faces[j], j, nverts, ntris);
        Region_DecodePackedRegion(&tri->canonical, &faces[j], (char *)verts, nverts, (char *)tris);
        lower_floor(world, tri);
        flag_triangle(world, tri, j);
    }
}

void Scene_BuildCollisionGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    Shared_World *world = (Shared_World *)argument;
    CollisionBuildMeshHandle **handle = (CollisionBuildMeshHandle **)loadRequest;
    s32 size0;
    s32 size1;
    s32 size3;

    if (Ppdecom_UnpackResource((void ***)(void *)handle, 1) == 0) {
        return;
    }
    int *node = ((void *)(((CollisionBuildMeshHandle *)(*(void **)handle))->payload.data));
    checkMesh(node, ((CollisionBuildMeshHandle *)(*(void **)handle))->payload.size);
    void *first = ((void *)(GetSizedPackSection(node, 0, &size0)));
    CollisionBuildVertexList *vlist = ((void *)(GetSizedPackSection(node, 1, &size1)));
    CollisionBuildList *flist = (void *)GetPackSection(node, 2);
    const s32 ntris = flist->count;
    void *chunk = ((void *)(GetSizedPackSection(node, 3, &size3)));
    const s32 tableSize = (s32)((size_t)ntris * sizeof(CollisionBuildTriangle) + 8);
    /* The sections fit the mesh, but the built triangles are larger than the packed faces. */
    if ((s64)ntris * (s64)sizeof(CollisionBuildTriangle) + size0 + size1 + size3 > (s64)INT32_MAX - 32) {
        G_Fatal("the collision mesh of %d faces is too large", ntris);
    }
    CollisionBuildMeshHandle *block =
        (void *)Cache_AllocResourceBlock(0, (void *)handle, size0 + 24 + size1 + tableSize + size3);
    if (block != 0) {
        s32 offset = 24;
        CollisionBuildHeader *hdr = ((CollisionBuildHeader *)(block->payload.data));
        hdr->count = 0;
        hdr->offsets[0] = offset;
        TransposeRecords(first, (char *)hdr + offset, 0);
        hdr->count = 1;
        offset += size0;
        char *vdst = (char *)hdr + offset;
        hdr->offsets[1] = offset;
        TransposeRecords(vlist, vdst, 0);
        hdr->count = 2;
        offset += size1;
        char *dst = (char *)hdr + offset;
        hdr->offsets[2] = offset;
        TransposeRecords(flist, dst, 1);
        CollisionBuildTriangleList *copiedTriangles = (void *)dst;
        copiedTriangles->kind = sizeof(CollisionBuildTriangle);
        copiedTriangles->count = ntris;
        CollisionBuildTriangle *tris = copiedTriangles->items;
        const s32 nverts = vlist->count;
        CollisionBuildVertexList *copiedVertices = (void *)vdst;
        CollisionBuildVertex *verts = copiedVertices->items;
        for (s32 i = 0; i < nverts; i++) {
            Region_ScaleWordsToFloats(&verts[i]);
        }
        build_triangles(world, tris, flist->items, verts, nverts, ntris);
        surface_beside_flagged(tris, ntris);
        offset += tableSize;
        hdr->count = 3;
        hdr->offsets[3] = offset;
        TransposeRecords(chunk, (char *)hdr + offset, 0);
        hdr->count = 4;
        offset += size3;
        hdr->offsets[4] = offset;
    }
    Cache_ReplaceResourceBlock(0, (struct CacheResourceBlockView **)(void *)handle, (void *)block);
}
