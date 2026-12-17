#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "abi.h"
#include "COMMON/GFX.H"
#include "TYPES.H"
#include "gbi.h"
#include "RENDER/GEOMETRY_GROUPMODELINSTANCES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

/* Draws the parts of a model resource that the owner has enabled, when the frame command buffer still has 3000 commands free: each part material's low two bits of byte 6 pick an owner flag at 0x102 (0x100, 0x8 or 0x2, 0x80 or 0x20 by bit 4) that must be set before Geometry_SetupMaterial accepts the material and its display list is emitted. Adapted from Geometry_DrawModelResource with the owner argument and the per-material flag switch added. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 15
extern Gfx *g_displayListCursor;
#endif
#include "COMMON/DISPLAY.H"
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern s32 Geometry_ApplyMaterialLighting(void *matrix, void *lights, void *material);
extern s32 Geometry_SetupMaterial(void *material, s32 pass);

void Geometry_DrawVisibleOwnerParts(void **resource, struct Owner104 *owner, s32 matrix, s32 segment, s32 lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;
    s32 visible;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 31
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 32
        return;
    }
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 34
    header = *resource;
#endif
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); }
#else
#line 36
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); }
#endif
#if __SIZEOF_POINTER__ > 4
    else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 37
    else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 42
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 43
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(GUEST_PTR(matrix, void *), GUEST_PTR(lights, void *), material);
        }
        visible = 1;
        switch (((struct Material *)material)->flags & 3) {
        case 2:
            if (!(((struct Material *)material)->flags & 4)) {
                if (!(owner->flags & 8)) {
                    visible = 0;
                }
            } else {
                if (!(owner->flags & 2)) {
                    visible = 0;
                }
            }
            break;
        case 3:
            if (!(((struct Material *)material)->flags & 4)) {
                if (!(owner->flags & 0x80)) {
                    visible = 0;
                }
            } else {
                if (!(owner->flags & 0x20)) {
                    visible = 0;
                }
            }
            break;
        case 1:
            if (!(owner->flags & 0x100)) {
                visible = 0;
            }
            break;
        }
        if (visible && Geometry_SetupMaterial(material, pass) != 0) {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 85
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            gSPDisplayList(cmd, GUEST_WORD(unsigned int, list));
#else
#line 86
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 87
        }
    }
}
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_modelBatchResource;
#else
#line 108
extern void **g_modelBatchResource;
#endif
extern unsigned char g_modelInstanceQueue[];
#define g_modelInstanceQueue STORAGE_VIEW(g_modelInstanceQueue, struct CacheResourceBlockView [])


/* Returns the node keyed key in the tree under n, or the node a new key would hang from. */
static inline NodeGeometryGroupModelInstances *find_node(NodeGeometryGroupModelInstances *n, u32 key) {
    NodeGeometryGroupModelInstances *parent = ((void *) 0);

    while (n != ((void *) 0)) {
        if (n->key == key) {
            return n;
        }
        parent = n;
        if (key < n->key) {
#if __SIZEOF_POINTER__ > 4
            n = GUEST_GET(n->left, NodeGeometryGroupModelInstances *);
#else
#line 104
            n = n->left;
#endif
#line 105
        } else {
#if __SIZEOF_POINTER__ > 4
            n = GUEST_GET(n->right, NodeGeometryGroupModelInstances *);
#else
#line 106
            n = n->right;
#endif
#line 107
        }
    }
    return parent;
}

/* Files each entry of the list the resource g_modelBatchResource holds into one of two keyed trees, allocating a
 * node from g_materialGroups when its key is new, and appends one item per queued parameter in g_modelInstanceQueue
 * to that node's list; then clears the queue count g_modelInstanceQueueCount. */
void Geometry_GroupModelInstances(void) {
    s32 *list;
    s32 count;
    s32 i;
    s32 j;
    void *entry;
    ResourceSource *source;
    u32 key;
    NodeGeometryGroupModelInstances *parent;
    NodeGeometryGroupModelInstances *node;
    s32 *data;
    GeometryModelInstanceEntry *item;
    struct CacheResourceBlockView *param;

    if (g_modelInstanceQueueCount != 0) {
#if __SIZEOF_POINTER__ > 4
        list = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)GUEST_GET(g_modelBatchResource, void *), void *), 2);
#else
#line 130
        list = SetN64_GetPackSection(*g_modelBatchResource, 2);
#endif
        count = *list;
        for (i = 0; i < count; i++) {
            entry = SetN64_GetPackSection(list, i);
            source = SetN64_GetPackSection(entry, 0);
            key = (source->id << 8) | (u8)g_modelBatchPass;
            if (source->flags & 0x700) {
#if __SIZEOF_POINTER__ > 4
                parent = find_node(GUEST_GET(g_translucentMaterialGroupTree, NodeGeometryGroupModelInstances *), key);
#else
#line 137
                parent = find_node(g_translucentMaterialGroupTree, key);
#endif
            } else {
#if __SIZEOF_POINTER__ > 4
                parent = find_node(GUEST_GET(g_opaqueMaterialGroupTree, NodeGeometryGroupModelInstances *), key);
#else
#line 139
                parent = find_node(g_opaqueMaterialGroupTree, key);
#endif
            }
            if (parent != ((void *) 0) && parent->key == key) {
                node = parent;
            } else {
                if (g_materialGroupCount == 120) {
                    break;
                }
                node = &g_materialGroups[g_materialGroupCount++];
                node->key = key;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->source, source);
#else
#line 149
                node->source = source;
#endif
#line 150
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(node->tail, 0);
                GUEST_SET_WORD(node->head, 0);
#else
#line 150
                node->tail = ((void *) 0);
                node->head = ((void *) 0);
#endif
#line 152
                if (source->flags & 0x700) {
                    if (parent != ((void *) 0)) {
                        if (node->key < parent->key) {
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->left, node);
#else
#line 155
                            parent->left = node;
#endif
#line 156
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
#else
#line 156
                            node->right = ((void *) 0);
                            node->left = ((void *) 0);
#endif
#line 158
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(node->next, parent);
#else
#line 158
                            node->next = parent;
#endif
#line 159
                            node->prev = parent->prev;
#if __SIZEOF_POINTER__ > 4
                            if (GUEST_GET(parent->prev, void *)!= ((void *) 0)) {
#else
#line 160
                            if (parent->prev != ((void *) 0)) {
#endif
#line 161
#if __SIZEOF_POINTER__ > 4
                                GUEST_SET(GUEST_GET(parent->prev, struct NodeGeometryGroupModelInstances *)->next, node);
#else
#line 161
                                parent->prev->next = node;
#endif
#line 162
                            }
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->prev, node);
#else
#line 163
                            parent->prev = node;
#endif
#line 164
#if __SIZEOF_POINTER__ > 4
                            if (GUEST_GET(g_translucentMaterialGroupList, NodeGeometryGroupModelInstances *) == parent) {
#else
#line 164
                            if (g_translucentMaterialGroupList == parent) {
#endif
#if __SIZEOF_POINTER__ > 4
                                GUEST_SET(g_translucentMaterialGroupList, node);
#else
#line 165
                                g_translucentMaterialGroupList = node;
#endif
                            }
                        } else {
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->right, node);
#else
#line 168
                            parent->right = node;
#endif
#line 169
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
#else
#line 169
                            node->right = ((void *) 0);
                            node->left = ((void *) 0);
#endif
#line 171
                            node->next = parent->next;
#if __SIZEOF_POINTER__ > 4
                            if (GUEST_GET(parent->next, void *)!= ((void *) 0)) {
#else
#line 172
                            if (parent->next != ((void *) 0)) {
#endif
#line 173
#if __SIZEOF_POINTER__ > 4
                                GUEST_SET(GUEST_GET(parent->next, struct NodeGeometryGroupModelInstances *)->prev, node);
#else
#line 173
                                parent->next->prev = node;
#endif
#line 174
                            }
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(node->prev, parent);
#else
#line 175
                            node->prev = parent;
#endif
#line 176
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->next, node);
#else
#line 176
                            parent->next = node;
#endif
#line 177
                        }
                    } else {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(g_translucentMaterialGroupTree, node);
#else
#line 179
                        g_translucentMaterialGroupTree = node;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(g_translucentMaterialGroupList, node);
#else
#line 180
                        g_translucentMaterialGroupList = node;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET_WORD(node->right, 0);
                        GUEST_SET_WORD(node->left, 0);
                        GUEST_SET_WORD(node->next, 0);
                        GUEST_SET_WORD(node->prev, 0);
#else
#line 181
                        node->right = ((void *) 0);
                        node->left = ((void *) 0);
                        node->next = ((void *) 0);
                        node->prev = ((void *) 0);
#endif
#line 185
                    }
                } else {
                    if (parent != ((void *) 0)) {
                        if (node->key < parent->key) {
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->left, node);
#else
#line 189
                            parent->left = node;
#endif
#line 190
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
#else
#line 190
                            node->right = ((void *) 0);
                            node->left = ((void *) 0);
#endif
#line 192
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(node->next, parent);
#else
#line 192
                            node->next = parent;
#endif
#line 193
                            node->prev = parent->prev;
#if __SIZEOF_POINTER__ > 4
                            if (GUEST_GET(parent->prev, void *)!= ((void *) 0)) {
#else
#line 194
                            if (parent->prev != ((void *) 0)) {
#endif
#line 195
#if __SIZEOF_POINTER__ > 4
                                GUEST_SET(GUEST_GET(parent->prev, struct NodeGeometryGroupModelInstances *)->next, node);
#else
#line 195
                                parent->prev->next = node;
#endif
#line 196
                            }
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->prev, node);
#else
#line 197
                            parent->prev = node;
#endif
#line 198
#if __SIZEOF_POINTER__ > 4
                            if (GUEST_GET(g_opaqueMaterialGroupList, NodeGeometryGroupModelInstances *) == parent) {
#else
#line 198
                            if (g_opaqueMaterialGroupList == parent) {
#endif
#if __SIZEOF_POINTER__ > 4
                                GUEST_SET(g_opaqueMaterialGroupList, node);
#else
#line 199
                                g_opaqueMaterialGroupList = node;
#endif
                            }
                        } else {
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->right, node);
#else
#line 202
                            parent->right = node;
#endif
#line 203
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
#else
#line 203
                            node->right = ((void *) 0);
                            node->left = ((void *) 0);
#endif
#line 205
                            node->next = parent->next;
#if __SIZEOF_POINTER__ > 4
                            if (GUEST_GET(parent->next, void *)!= ((void *) 0)) {
#else
#line 206
                            if (parent->next != ((void *) 0)) {
#endif
#line 207
#if __SIZEOF_POINTER__ > 4
                                GUEST_SET(GUEST_GET(parent->next, struct NodeGeometryGroupModelInstances *)->prev, node);
#else
#line 207
                                parent->next->prev = node;
#endif
#line 208
                            }
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(node->prev, parent);
#else
#line 209
                            node->prev = parent;
#endif
#line 210
#if __SIZEOF_POINTER__ > 4
                            GUEST_SET(parent->next, node);
#else
#line 210
                            parent->next = node;
#endif
#line 211
                        }
                    } else {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(g_opaqueMaterialGroupTree, node);
#else
#line 213
                        g_opaqueMaterialGroupTree = node;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(g_opaqueMaterialGroupList, node);
#else
#line 214
                        g_opaqueMaterialGroupList = node;
#endif
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET_WORD(node->right, 0);
                        GUEST_SET_WORD(node->left, 0);
                        GUEST_SET_WORD(node->next, 0);
                        GUEST_SET_WORD(node->prev, 0);
#else
#line 215
                        node->right = ((void *) 0);
                        node->left = ((void *) 0);
                        node->next = ((void *) 0);
                        node->prev = ((void *) 0);
#endif
#line 219
                    }
                }
            }
            data = SetN64_GetPackSection(entry, 1);
            for (j = 0; j < g_modelInstanceQueueCount; j++) {
                param = &g_modelInstanceQueue[j];
                if (g_materialInstanceCount != 500) {
                    item = &g_materialInstances[g_materialInstanceCount++];
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(item->data, data);
#else
#line 227
                    item->data = data;
#endif
#line 228
                    item->modelParamFirst = param->first;
                    item->modelParamSecond = param->second;
                    item->modelParamThird = param->third;
                    item->sourceHalfFirst = source->copiedHalfFirst;
                    item->sourceHalfSecond = source->copiedHalfSecond;
                    item->modelParamFourth = param->fourth;
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(item->next, 0);
#else
#line 234
                    item->next = ((void *) 0);
#endif
#line 235
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(node->tail, void *)!= ((void *) 0)) {
#else
#line 235
                    if (node->tail != ((void *) 0)) {
#endif
#line 236
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(GUEST_GET(node->tail, struct GeometryModelInstanceEntry *)->next, item);
#else
#line 236
                        node->tail->next = item;
#endif
#line 237
                    } else {
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(node->head, item);
#else
#line 238
                        node->head = item;
#endif
#line 239
                    }
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(node->tail, item);
#else
#line 240
                    node->tail = item;
#endif
#line 241
                }
            }
        }
        g_modelInstanceQueueCount = 0;
    }
}
