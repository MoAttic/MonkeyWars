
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

/* Stops the game unless the size bytes of a collision mesh hold its four sections: each starts inside the mesh after
   the one before it, and holds the two dimensions and the rows times columns bytes they name. A vertex and a face have
   the size of their records. */
static void checkMesh(const void *mesh, s32 size) {
    const u32 *words = mesh;
    const s32 *dimensions;
    u32 end;
    s32 i;

    if (size < 24 || words[0] < 4 || words[0] > (u32)size / 4 - 2) {
        G_Fatal("the collision mesh of %d bytes does not hold its sections", size);
    }
    for (i = 0; i < 4; i++) {
        end = (u32)i + 1U < words[0] ? words[2 + i] : words[1 + words[0]];
        if (words[1 + i] > end || end > (u32)size || end - words[1 + i] < 8U) {
            G_Fatal("collision section %d does not fit the mesh of %d bytes", i, size);
        }
        dimensions = (const s32 *)(const void *)((const u8 *)mesh + words[1 + i]);
        if (dimensions[0] < 0 || dimensions[1] < 0 ||
            (s64)dimensions[0] * dimensions[1] > (s64)(end - words[1 + i] - 8U)) {
            G_Fatal("collision section %d is shorter than its records", i);
        }
        if (dimensions[1] > 0 && ((i == 1 && dimensions[0] != (s32)sizeof(CollisionBuildVertex)) ||
                                  (i == 2 && dimensions[0] != (s32)sizeof(CollisionBuildFace)))) {
            G_Fatal("collision section %d has records of %d bytes", i, dimensions[0]);
        }
    }
}

void Scene_BuildCollisionGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    Shared_World *world = (Shared_World *)argument;
    CollisionBuildMeshHandle **handle = (CollisionBuildMeshHandle **)loadRequest;
    s32 size0;
    s32 size1;
    s32 size3;
    void *chunk;
    s32 tableSize;
    char *base;
    CollisionBuildVertex *verts;
    CollisionBuildTriangle *tris;
    CollisionBuildMeshHandle *block;
    int *node;
    void *first;
    CollisionBuildVertexList *vlist;
    CollisionBuildList *flist;
    s32 ntris;
    CollisionBuildHeader *hdr;
    s32 offset;
    char *dst;
    char *vdst;
    CollisionBuildVertexList *copiedVertices;
    CollisionBuildTriangleList *copiedTriangles;
    s32 nverts;
    s32 i;
    s32 j;
    s32 k;
    CollisionBuildTriangle *tri;
    CollisionBuildFace *face;
    f32 y;
    int *group;
    s32 index;
    u8 *bits;
    s32 bitsSize;

    if (Ppdecom_UnpackResource((void ***)(void *)handle, 1) != 0) {
        node = ((void *)(((CollisionBuildMeshHandle *)(*(void **)handle))->payload.data));
        checkMesh(node, ((CollisionBuildMeshHandle *)(*(void **)handle))->payload.size);
        first = ((void *)(GetSizedPackSection(node, 0, &size0)));
        vlist = ((void *)(GetSizedPackSection(node, 1, &size1)));
        flist = (void*)GetPackSection(node, 2);
        ntris = flist->count;
        chunk = ((void *)(GetSizedPackSection(node, 3, &size3)));
        tableSize = (s32)((size_t)ntris * sizeof(*tris) + 8);
        /* The sections fit the mesh, but the built triangles are larger than the packed faces. */
        if ((s64)ntris * (s64)sizeof(*tris) + size0 + size1 + size3 > (s64)INT32_MAX - 32) {
            G_Fatal("the collision mesh of %d faces is too large", ntris);
        }
        block = (void*)Cache_AllocResourceBlock(0, (void *)handle, size0 + 24 + size1 + tableSize + size3);
        if (block != 0) {
            offset = 24;
            hdr = ((CollisionBuildHeader *)(block->payload.data));
#line 90
            hdr->count = 0;
            hdr->offsets[0] = offset;
            TransposeRecords(first, (char *) hdr + offset, 0);
            hdr->count = 1;
            offset += size0;
            vdst = (char *) hdr + offset;
            hdr->offsets[1] = offset;
            TransposeRecords(vlist, vdst, 0);
            hdr->count = 2;
            offset += size1;
            dst = (char *) hdr + offset;
            hdr->offsets[2] = offset;
            TransposeRecords(flist, dst, 1);
            face = flist->items;
            copiedTriangles=(void*)dst;
            copiedTriangles->kind = sizeof(*tris);
            copiedTriangles->count = ntris;
            base = (char *) hdr;
            tris = copiedTriangles->items;
            nverts = vlist->count;
            copiedVertices=(void*)vdst;
            verts = copiedVertices->items;
            for (i = 0; i < nverts; i++) {
                Region_ScaleWordsToFloats(&verts[i]);
            }
            for (j = 0; j < ntris; j++) {
                tri = &tris[j];
                /* A face names three vertices and up to three neighbours, 0xFFFF for none. */
                for (i = 0; i < 3; i++) {
                    if (face[j].first[i] >= nverts || (face[j].second[i] != 0xFFFF && face[j].second[i] >= ntris)) {
                        G_Fatal("collision face %d names a vertex or a neighbour the mesh has not", j);
                    }
                }
                Region_DecodePackedRegion(&tri->canonical, &face[j], (char*)verts, nverts, (char*)tris);
                for (i = 0; i < 3; i++) {
                    y = ((CollisionBuildVertex *)(tri->fields.v[i]))->y;
#line 117
                    if (!(y <= world->resources.minimumCollisionY)) {
                        y = world->resources.minimumCollisionY;
                    }
                    world->resources.minimumCollisionY = y;
                }
                index = world->level;
                group = (void*)GetPackSection((void*)GetPackSection((void*)GetPackSection(((void *)(world->secondaryLevels)), 0), index), 0);
#line 124
                GetPackSection(group, 0);
                bitsSize = GetPackSectionSize(group, 1);
                bits = (void*)GetPackSection(group, 1);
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
            for (j = 0; j < ntris; j++) {
                tri = &tris[j];
                for (k = 0; k < 3; k++) {
                    if (((uintptr_t)(tri->fields.adj[k])) != 0 && ((u32)((CollisionBuildTriangle *)(tri->fields.adj[k]))->fields.flags & 0x2000U)) {
#line 146
                        { s32 *surface = &tri->fields.mask; *surface = g_defaultCameraSurfaceType; }
                    }
                }
            }
            offset += tableSize;
            hdr->count = 3;
            hdr->offsets[3] = offset;
            TransposeRecords(chunk, base + offset, 0);
            hdr->count = 4;
            offset += size3;
            hdr->offsets[4] = offset;
        }
        Cache_ReplaceResourceBlock(0, (struct CacheResourceBlockView **)(void *)handle, (void*)block);
    }
}
