#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "abi.h"
#include "TYPES.H"
#include "RENDER/GEOMETRY_GROUPMODELINSTANCES.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/NATIVE_MODEL.H"
extern void * g_displayListCursor;
#include "COMMON/DISPLAY.H"
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern s32 Geometry_ApplyMaterialLighting(void *matrix, void *lights, void *material);
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
void Geometry_DrawVisibleOwnerParts(void **resource, struct Owner104 *owner, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;
    s32 visible;

    header = ((void *)(*(void * *)resource));
    Cache_MarkResourceInUse(0, resource);
    base = textures;
    if (base == 0) {
        base = GetPackSection(header, 0);
    }
    parts = GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = GetPackSection(parts, i);
        material = GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(((void *)(matrix)), ((void *)(lights)), material);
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
            R_CaptureDrawPart(((const void *)(g_displayListCursor)), part, matrix, segment ? 0u : 1u, lights != 0, base);
        }
    }
}
extern void * g_modelBatchResource;
/* Returns the node keyed key in the tree under n, or the node a new key would hang from. */
static inline NodeGeometryGroupModelInstances *find_node(NodeGeometryGroupModelInstances *n, u32 key) {
    NodeGeometryGroupModelInstances *parent = ((void *) 0);
    while (n != ((void *) 0)) {
        if (n->key == key) {
            return n;
        }
        parent = n;
        if (key < n->key) {
            n = ((NodeGeometryGroupModelInstances *)(n->left));
        } else {
            n = ((NodeGeometryGroupModelInstances *)(n->right));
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
    struct QueuedModelInstance *param;
    if (g_modelInstanceQueueCount != 0) {
        list = GetPackSection(((void *)(*(void * *)((void *)(g_modelBatchResource)))), 2);
        count = *list;
        for (i = 0; i < count; i++) {
            entry = GetPackSection(list, i);
            source = GetPackSection(entry, 0);
            key = (source->id << 8) | (u8)g_modelBatchPass;
            if (source->flags & 0x700) {
                parent = find_node(((NodeGeometryGroupModelInstances *)(g_translucentMaterialGroupTree)), key);
            } else {
                parent = find_node(((NodeGeometryGroupModelInstances *)(g_opaqueMaterialGroupTree)), key);
            }
            if (parent != ((void *) 0) && parent->key == key) {
                node = parent;
            } else {
                if (g_materialGroupCount == 120) {
                    break;
                }
                node = &g_materialGroups[g_materialGroupCount++];
                node->key = key;
                ((node->source) = (source));
                ((node->tail) = (void *)(uintptr_t)(0));
                ((node->head) = (void *)(uintptr_t)(0));
                if (source->flags & 0x700) {
                    if (parent != ((void *) 0)) {
                        if (node->key < parent->key) {
                            ((parent->left) = (node));
                            ((node->right) = (void *)(uintptr_t)(0));
                            ((node->left) = (void *)(uintptr_t)(0));
                            ((node->next) = (parent));
                            node->prev = parent->prev;
                            if (((void *)(parent->prev))!= ((void *) 0)) {
                                ((((struct NodeGeometryGroupModelInstances *)(parent->prev))->next) = (node));
                            }
                            ((parent->prev) = (node));
                            if (((NodeGeometryGroupModelInstances *)(g_translucentMaterialGroupList)) == parent) {
                                ((g_translucentMaterialGroupList) = (node));
                            }
                        } else {
                            ((parent->right) = (node));
                            ((node->right) = (void *)(uintptr_t)(0));
                            ((node->left) = (void *)(uintptr_t)(0));
                            node->next = parent->next;
                            if (((void *)(parent->next))!= ((void *) 0)) {
                                ((((struct NodeGeometryGroupModelInstances *)(parent->next))->prev) = (node));
                            }
                            ((node->prev) = (parent));
                            ((parent->next) = (node));
                        }
                    } else {
                        ((g_translucentMaterialGroupTree) = (node));
                        ((g_translucentMaterialGroupList) = (node));
                        ((node->right) = (void *)(uintptr_t)(0));
                        ((node->left) = (void *)(uintptr_t)(0));
                        ((node->next) = (void *)(uintptr_t)(0));
                        ((node->prev) = (void *)(uintptr_t)(0));
                    }
                } else {
                    if (parent != ((void *) 0)) {
                        if (node->key < parent->key) {
                            ((parent->left) = (node));
                            ((node->right) = (void *)(uintptr_t)(0));
                            ((node->left) = (void *)(uintptr_t)(0));
                            ((node->next) = (parent));
                            node->prev = parent->prev;
                            if (((void *)(parent->prev))!= ((void *) 0)) {
                                ((((struct NodeGeometryGroupModelInstances *)(parent->prev))->next) = (node));
                            }
                            ((parent->prev) = (node));
                            if (((NodeGeometryGroupModelInstances *)(g_opaqueMaterialGroupList)) == parent) {
                                ((g_opaqueMaterialGroupList) = (node));
                            }
                        } else {
                            ((parent->right) = (node));
                            ((node->right) = (void *)(uintptr_t)(0));
                            ((node->left) = (void *)(uintptr_t)(0));
                            node->next = parent->next;
                            if (((void *)(parent->next))!= ((void *) 0)) {
                                ((((struct NodeGeometryGroupModelInstances *)(parent->next))->prev) = (node));
                            }
                            ((node->prev) = (parent));
                            ((parent->next) = (node));
                        }
                    } else {
                        ((g_opaqueMaterialGroupTree) = (node));
                        ((g_opaqueMaterialGroupList) = (node));
                        ((node->right) = (void *)(uintptr_t)(0));
                        ((node->left) = (void *)(uintptr_t)(0));
                        ((node->next) = (void *)(uintptr_t)(0));
                        ((node->prev) = (void *)(uintptr_t)(0));
                    }
                }
            }
        data = entry;
            for (j = 0; j < g_modelInstanceQueueCount; j++) {
                param = &g_modelInstanceQueue[j];
                if (g_materialInstanceCount != 500) {
                    item = &g_materialInstances[g_materialInstanceCount++];
                    ((item->data) = (data));
                    item->matrix = param->matrix;
                    item->lights = param->lights;
                    item->vertices = param->vertices;
                    item->sourceHalfFirst = source->copiedHalfFirst;
                    item->sourceHalfSecond = source->copiedHalfSecond;
                    item->segmented = param->segmented;
                    ((item->next) = (void *)(uintptr_t)(0));
                    if (((void *)(node->tail))!= ((void *) 0)) {
                        ((((struct GeometryModelInstanceEntry *)(node->tail))->next) = (item));
                    } else {
                        ((node->head) = (item));
                    }
                    ((node->tail) = (item));
                }
            }
        }
        g_modelInstanceQueueCount = 0;
    }
}
