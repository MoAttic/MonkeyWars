/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_scene.c
 * @brief The node tree of a level GLB: parents multiplied into each drawn node, its world box and its variation. A node
 *        with a translation, rotation or scale, two parents or a ring of parents refuses the file, and so does a drawn
 *        node that names no variation. The refusal names the node and what is wrong with it.
 */
#include "assets/pack_scene.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "qcommon/com_json.h"
#include "renderer/r_model.h"

/**
 * Reads the matrix of a node, the identity when it has none.
 * @param node The glTF node.
 * @param out Receives the column major matrix.
 * @return nullptr, or what is wrong with the transform.
 */
static const char *local_matrix(const Com_Json *node, float out[16])
{
    if (Com_JsonContains(node, "translation")) return "has a translation in place of a matrix";
    if (Com_JsonContains(node, "rotation")) return "has a rotation in place of a matrix";
    if (Com_JsonContains(node, "scale")) return "has a scale in place of a matrix";
    for (int i = 0; i < 16; ++i) out[i] = i % 5 == 0 ? 1.0f : 0.0f;
    if (!Com_JsonContains(node, "matrix")) return nullptr;
    static const char *const malformed = "has a matrix that is not 16 finite numbers";
    const Com_Json *list = Com_JsonMember(node, "matrix");
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != 16) return malformed;
    for (int i = 0; i < 16; ++i) {
        const Com_Json *value = Com_JsonAt(list, (size_t)i);
        out[i] = (float)Com_JsonGetNumber(value);
        if (!Com_JsonIsNumber(value) || !isfinite(out[i])) return malformed;
    }
    return nullptr;
}

/**
 * Notes the parent of every node.
 * @param nodes The glTF node array.
 * @param parent One entry for each node, UINT32_MAX for a root.
 * @param count Their number.
 * @param blamed Receives the node at fault.
 * @return nullptr when every child exists and has one parent, or what is wrong.
 */
static const char *read_parents(const Com_Json *nodes, uint32_t *parent, uint32_t count, uint32_t *blamed)
{
    for (uint32_t i = 0; i < count; ++i) parent[i] = UINT32_MAX;
    for (uint32_t i = 0; i < count; ++i) {
        const Com_Json *node = Com_JsonAt(nodes, i);
        const Com_Json *children = Com_JsonMember(node, "children");
        *blamed = i;
        if (!Com_JsonIsObject(node)) return "is no object";
        if (Com_JsonContains(node, "children") && !Com_JsonIsArray(children)) return "has children that are no list";
        for (size_t c = 0; c < Com_JsonSize(children); ++c) {
            const Com_Json *child = Com_JsonAt(children, c);
            const long long at = Com_JsonIsInteger(child) ? Com_JsonGetInteger(child) : -1;
            if (at < 0 || at >= count) return "names a child that does not exist";
            if (parent[at] != UINT32_MAX) {
                *blamed = (uint32_t)at;
                return "is listed as a child more than once";
            }
            parent[at] = i;
        }
    }
    return nullptr;
}

/**
 * Multiplies the matrices of the parents into the matrix of a node.
 * @param nodes The glTF node array.
 * @param parent The parents of all nodes.
 * @param index The node.
 * @param out Receives the column major matrix.
 * @param blamed Holds the node, and receives the parent at fault in its place.
 * @return nullptr, or what is wrong.
 */
static const char *world_matrix(const Com_Json *nodes, const uint32_t *parent, uint32_t index, float out[16],
                                uint32_t *blamed)
{
    const char *defect = local_matrix(Com_JsonAt(nodes, index), out);
    size_t steps = 0;
    for (uint32_t at = parent[index]; !defect && at != UINT32_MAX; at = parent[at]) {
        float above[16], below[16];
        if (++steps >= Com_JsonSize(nodes)) return "sits in a ring of parents";
        defect = local_matrix(Com_JsonAt(nodes, at), above);
        if (defect) {
            *blamed = at;
        } else {
            memcpy(below, out, sizeof below);
            for (size_t c = 0; c < 4; ++c)
                for (size_t r = 0; r < 4; ++r)
                    out[c * 4 + r] = above[r] * below[c * 4] + above[4 + r] * below[c * 4 + 1] +
                                     above[8 + r] * below[c * 4 + 2] + above[12 + r] * below[c * 4 + 3];
        }
    }
    return defect;
}

/**
 * Sets the world box of a placed node.
 * @param shape The model of the node.
 * @param out The node, whose matrix is set.
 */
static void world_box(const Pack_Model *shape, Pack_SceneNode *out)
{
    for (int axis = 0; axis < 3; ++axis) {
        out->low[axis] = INFINITY;
        out->high[axis] = -INFINITY;
    }
    for (uint32_t v = 0; v < shape->vertex_count; ++v) {
        const float *p = shape->vertices[v].position;
        for (int r = 0; r < 3; ++r) {
            const float world = out->matrix[r] * p[0] + out->matrix[4 + r] * p[1] + out->matrix[8 + r] * p[2] +
                                out->matrix[12 + r];
            out->low[r] = fminf(out->low[r], world);
            out->high[r] = fmaxf(out->high[r], world);
        }
    }
}

/**
 * Reads the image a drawn node shows. Each one names it, since a still wall and running water can wear the same kind of
 * material.
 * @param node The glTF node.
 * @param out Receives the variation.
 * @return nullptr, or what is wrong.
 */
static const char *read_variation(const Com_Json *node, int32_t *out)
{
    const Com_Json *extras = Com_JsonMember(node, "extras");
    if (!Com_JsonContains(extras, "variation"))
        return "names no variation. An older ModInstaller made this pack. Make the pack again";
    const Com_Json *pick = Com_JsonMember(extras, "variation");
    if (!Com_JsonIsInteger(pick)) return "names a variation that is no whole number";
    const long long variation = Com_JsonGetInteger(pick);
    if (variation < R_VARIATION_CYCLE || variation > INT32_MAX) return "names a variation out of range";
    *out = (int32_t)variation;
    return nullptr;
}

/**
 * Fills one drawn node.
 * @param doc The glTF document.
 * @param parent The parents of all nodes.
 * @param index The node.
 * @param scene The scene, whose models are read.
 * @param out Receives the node.
 * @param blamed Holds the node, and receives the parent at fault in its place.
 * @return nullptr when the node is well formed, or what is wrong.
 */
static const char *read_node(const Com_Json *doc, const uint32_t *parent, uint32_t index, const Pack_Scene *scene,
                             Pack_SceneNode *out, uint32_t *blamed)
{
    const Com_Json *nodes = Com_JsonMember(doc, "nodes");
    const Com_Json *node = Com_JsonAt(nodes, index);
    const Com_Json *mesh = Com_JsonMember(node, "mesh");
    const long long model = Com_JsonIsInteger(mesh) ? Com_JsonGetInteger(mesh) : -1;
    if (model < 0 || model >= scene->model_count) return "names a mesh that does not exist";
    out->model = (uint32_t)model;
    const char *defect = world_matrix(nodes, parent, index, out->matrix, blamed);
    if (defect) return defect;
    world_box(&scene->models[model], out);
    defect = read_variation(node, &out->variation);
    if (defect) return defect;

    size_t length = 0;
    const char *name = Com_JsonGetString(Com_JsonMember(node, "name"), &length);
    if (!Com_JsonContains(node, "name")) return nullptr;
    if (!name) return "has a name that is no text";
    if (length >= sizeof out->name) return "has a name that is too long";
    memcpy(out->name, name, length + 1);
    return nullptr;
}

/**
 * Writes the reason that refuses a node: its number, its name when it has one, and what is wrong. A reason too long for
 * the buffer is cut, which still names the node.
 * @param why Receives the reason.
 * @param capacity Size of why.
 * @param nodes The glTF node array.
 * @param index The node.
 * @param defect What is wrong with it.
 */
static void blame(char *why, size_t capacity, const Com_Json *nodes, uint32_t index, const char *defect)
{
    size_t length = 0;
    const char *name = Com_JsonGetString(Com_JsonMember(Com_JsonAt(nodes, index), "name"), &length);
    if (name) Com_Format(why, capacity, "node %u \"%.31s\" %s", index, name, defect);
    else Com_Format(why, capacity, "node %u %s", index, defect);
}

/**
 * Reads the drawn nodes of a document whose models are loaded.
 * @param doc The glTF document.
 * @param scene Receives the nodes.
 * @param why Receives the reason that refuses the nodes.
 * @param capacity Size of why.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_nodes(const Com_Json *doc, Pack_Scene *scene, char *why, size_t capacity)
{
    const Com_Json *nodes = Com_JsonMember(doc, "nodes");
    const size_t count = Com_JsonIsArray(nodes) ? Com_JsonSize(nodes) : 0;
    if (!count || count >= UINT32_MAX) {
        Com_Format(why, capacity, "the file holds no node");
        return MOTECH_ERR_FORMAT;
    }
    uint32_t *parent = malloc(count * sizeof *parent);
    scene->nodes = calloc(count, sizeof *scene->nodes);
    int status = parent && scene->nodes ? MOTECH_OK : MOTECH_ERR_NOMEM;
    uint32_t blamed = 0;
    const char *defect = nullptr;
    if (status == MOTECH_OK) defect = read_parents(nodes, parent, (uint32_t)count, &blamed);
    for (uint32_t i = 0; status == MOTECH_OK && !defect && i < count; ++i) {
        if (!Com_JsonContains(Com_JsonAt(nodes, i), "mesh")) continue;
        blamed = i;
        defect = read_node(doc, parent, i, scene, &scene->nodes[scene->node_count], &blamed);
        if (!defect) ++scene->node_count;
    }
    if (defect) {
        blame(why, capacity, nodes, blamed, defect);
        status = MOTECH_ERR_FORMAT;
    } else if (status == MOTECH_OK && !scene->node_count) {
        Com_Format(why, capacity, "the file holds no drawn node");
        status = MOTECH_ERR_FORMAT;
    }
    free(parent);
    return status;
}

int Pack_SceneLoad(MoTechVfs *vfs, const char *path, Pack_Scene *out, char *why, size_t capacity)
{
    *out = (Pack_Scene){0};
    void *bytes = nullptr;
    size_t size = 0;
    Com_Json *doc = nullptr;
    char reason[192] = "";
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status == MOTECH_OK) {
        status = Pack_ModelLoadLevel(bytes, size, &out->models, &out->model_count, &doc, reason, sizeof reason);
        motech_vfs_free(bytes);
    }
    if (status == MOTECH_OK) status = read_nodes(doc, out, reason, sizeof reason);
    Com_JsonFree(doc);
    if (status != MOTECH_OK) {
        if (reason[0]) Com_Format(why, capacity, "%s: %s", path, reason);
        else Com_Format(why, capacity, "%s: not a readable level model (%s)", path, motech_status_name(status));
        Pack_SceneFree(out);
    }
    return status;
}

void Pack_SceneFree(Pack_Scene *scene)
{
    for (uint32_t i = 0; i < scene->model_count; ++i) Pack_ModelFree(&scene->models[i]);
    free(scene->models);
    free(scene->nodes);
    *scene = (Pack_Scene){0};
}
