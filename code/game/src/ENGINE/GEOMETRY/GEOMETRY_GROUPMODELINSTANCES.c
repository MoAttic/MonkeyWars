#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "abi.h"
#include "TYPES.H"
#include "RENDER/GEOMETRY_GROUPMODELINSTANCES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "RENDER/NATIVE_MODEL.H"
extern N64cGuestPtr g_displayListCursor;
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

    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
    Cache_MarkResourceInUse(0, resource);
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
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
            R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), part, GUEST_PTR(matrix, void *), segment ? 0u : 1u, lights != 0, base);
        }
    }
}
extern N64cGuestPtr g_modelBatchResource;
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
            n = GUEST_GET(n->left, NodeGeometryGroupModelInstances *);
        } else {
            n = GUEST_GET(n->right, NodeGeometryGroupModelInstances *);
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
        list = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)GUEST_GET(g_modelBatchResource, void *), void *), 2);
        count = *list;
        for (i = 0; i < count; i++) {
            entry = SetN64_GetPackSection(list, i);
            source = SetN64_GetPackSection(entry, 0);
            key = (source->id << 8) | (u8)g_modelBatchPass;
            if (source->flags & 0x700) {
                parent = find_node(GUEST_GET(g_translucentMaterialGroupTree, NodeGeometryGroupModelInstances *), key);
            } else {
                parent = find_node(GUEST_GET(g_opaqueMaterialGroupTree, NodeGeometryGroupModelInstances *), key);
            }
            if (parent != ((void *) 0) && parent->key == key) {
                node = parent;
            } else {
                if (g_materialGroupCount == 120) {
                    break;
                }
                node = &g_materialGroups[g_materialGroupCount++];
                node->key = key;
                GUEST_SET(node->source, source);
                GUEST_SET_WORD(node->tail, 0);
                GUEST_SET_WORD(node->head, 0);
                if (source->flags & 0x700) {
                    if (parent != ((void *) 0)) {
                        if (node->key < parent->key) {
                            GUEST_SET(parent->left, node);
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
                            GUEST_SET(node->next, parent);
                            node->prev = parent->prev;
                            if (GUEST_GET(parent->prev, void *)!= ((void *) 0)) {
                                GUEST_SET(GUEST_GET(parent->prev, struct NodeGeometryGroupModelInstances *)->next, node);
                            }
                            GUEST_SET(parent->prev, node);
                            if (GUEST_GET(g_translucentMaterialGroupList, NodeGeometryGroupModelInstances *) == parent) {
                                GUEST_SET(g_translucentMaterialGroupList, node);
                            }
                        } else {
                            GUEST_SET(parent->right, node);
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
                            node->next = parent->next;
                            if (GUEST_GET(parent->next, void *)!= ((void *) 0)) {
                                GUEST_SET(GUEST_GET(parent->next, struct NodeGeometryGroupModelInstances *)->prev, node);
                            }
                            GUEST_SET(node->prev, parent);
                            GUEST_SET(parent->next, node);
                        }
                    } else {
                        GUEST_SET(g_translucentMaterialGroupTree, node);
                        GUEST_SET(g_translucentMaterialGroupList, node);
                        GUEST_SET_WORD(node->right, 0);
                        GUEST_SET_WORD(node->left, 0);
                        GUEST_SET_WORD(node->next, 0);
                        GUEST_SET_WORD(node->prev, 0);
                    }
                } else {
                    if (parent != ((void *) 0)) {
                        if (node->key < parent->key) {
                            GUEST_SET(parent->left, node);
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
                            GUEST_SET(node->next, parent);
                            node->prev = parent->prev;
                            if (GUEST_GET(parent->prev, void *)!= ((void *) 0)) {
                                GUEST_SET(GUEST_GET(parent->prev, struct NodeGeometryGroupModelInstances *)->next, node);
                            }
                            GUEST_SET(parent->prev, node);
                            if (GUEST_GET(g_opaqueMaterialGroupList, NodeGeometryGroupModelInstances *) == parent) {
                                GUEST_SET(g_opaqueMaterialGroupList, node);
                            }
                        } else {
                            GUEST_SET(parent->right, node);
                            GUEST_SET_WORD(node->right, 0);
                            GUEST_SET_WORD(node->left, 0);
                            node->next = parent->next;
                            if (GUEST_GET(parent->next, void *)!= ((void *) 0)) {
                                GUEST_SET(GUEST_GET(parent->next, struct NodeGeometryGroupModelInstances *)->prev, node);
                            }
                            GUEST_SET(node->prev, parent);
                            GUEST_SET(parent->next, node);
                        }
                    } else {
                        GUEST_SET(g_opaqueMaterialGroupTree, node);
                        GUEST_SET(g_opaqueMaterialGroupList, node);
                        GUEST_SET_WORD(node->right, 0);
                        GUEST_SET_WORD(node->left, 0);
                        GUEST_SET_WORD(node->next, 0);
                        GUEST_SET_WORD(node->prev, 0);
                    }
                }
            }
        data = entry;
            for (j = 0; j < g_modelInstanceQueueCount; j++) {
                param = &g_modelInstanceQueue[j];
                if (g_materialInstanceCount != 500) {
                    item = &g_materialInstances[g_materialInstanceCount++];
                    GUEST_SET(item->data, data);
                    item->modelParamFirst = param->first;
                    item->modelParamSecond = param->second;
                    item->modelParamThird = param->third;
                    item->sourceHalfFirst = source->copiedHalfFirst;
                    item->sourceHalfSecond = source->copiedHalfSecond;
                    item->modelParamFourth = param->fourth;
                    GUEST_SET_WORD(item->next, 0);
                    if (GUEST_GET(node->tail, void *)!= ((void *) 0)) {
                        GUEST_SET(GUEST_GET(node->tail, struct GeometryModelInstanceEntry *)->next, item);
                    } else {
                        GUEST_SET(node->head, item);
                    }
                    GUEST_SET(node->tail, item);
                }
            }
        }
        g_modelInstanceQueueCount = 0;
    }
}
