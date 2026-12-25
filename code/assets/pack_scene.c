/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_scene.c
 * @brief The node tree of a level GLB: parents multiplied into each drawn node, its world box and its variation. A node
 *        with a translation, rotation or scale, two parents or a ring of parents refuses the file.
 */
#include "assets/pack_scene.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_json.h"
#include "renderer/r_model.h"

/**
 * Reads the matrix of a node, the identity when it has none.
 * @param node The glTF node.
 * @param out Receives the column major matrix.
 * @return true for a node whose transform the reader takes.
 */
static bool local_matrix(const Com_Json *node, float out[16])
{
    if (Com_JsonContains(node, "translation") || Com_JsonContains(node, "rotation") || Com_JsonContains(node, "scale"))
        return false;
    for (int i = 0; i < 16; ++i) out[i] = i % 5 == 0 ? 1.0f : 0.0f;
    if (!Com_JsonContains(node, "matrix")) return true;
    const Com_Json *list = Com_JsonMember(node, "matrix");
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != 16) return false;
    for (int i = 0; i < 16; ++i) {
        const Com_Json *value = Com_JsonAt(list, (size_t)i);
        out[i] = (float)Com_JsonGetNumber(value);
        if (!Com_JsonIsNumber(value) || !isfinite(out[i])) return false;
    }
    return true;
}

/**
 * Notes the parent of every node.
 * @param nodes The glTF node array.
 * @param parent One entry for each node, UINT32_MAX for a root.
 * @param count Their number.
 * @return true when every child exists and has one parent.
 */
static bool read_parents(const Com_Json *nodes, uint32_t *parent, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) parent[i] = UINT32_MAX;
    for (uint32_t i = 0; i < count; ++i) {
        const Com_Json *node = Com_JsonAt(nodes, i);
        const Com_Json *children = Com_JsonMember(node, "children");
        if (!Com_JsonIsObject(node) || (Com_JsonContains(node, "children") && !Com_JsonIsArray(children))) return false;
        for (size_t c = 0; c < Com_JsonSize(children); ++c) {
            const Com_Json *child = Com_JsonAt(children, c);
            const long long at = Com_JsonIsInteger(child) ? Com_JsonGetInteger(child) : -1;
            if (at < 0 || at >= count || parent[at] != UINT32_MAX) return false;
            parent[at] = i;
        }
    }
    return true;
}

/**
 * Tells whether a mesh wears a material from which a node picks its image.
 * @param doc The glTF document.
 * @param mesh The mesh index.
 * @return true when one of its materials has more than one variation.
 */
static bool mesh_picks(const Com_Json *doc, uint32_t mesh)
{
    const Com_Json *materials = Com_JsonMember(doc, "materials");
    const Com_Json *primitives = Com_JsonMember(Com_JsonAt(Com_JsonMember(doc, "meshes"), mesh), "primitives");
    for (size_t p = 0; p < Com_JsonSize(primitives); ++p) {
        const long long at = Com_JsonGetInteger(Com_JsonMember(Com_JsonAt(primitives, p), "material"));
        const Com_Json *extras = Com_JsonMember(Com_JsonAt(materials, (size_t)at), "extras");
        if (Com_JsonSize(Com_JsonMember(extras, "variations")) > 1) return true;
    }
    return false;
}

/**
 * Fills one drawn node.
 * @param doc The glTF document.
 * @param parent The parents of all nodes.
 * @param index The node.
 * @param scene The scene, whose models are read.
 * @param out Receives the node.
 * @return true when the node is well formed.
 */
static bool read_node(const Com_Json *doc, const uint32_t *parent, uint32_t index, const Pack_Scene *scene,
                      Pack_SceneNode *out)
{
    const Com_Json *nodes = Com_JsonMember(doc, "nodes");
    const Com_Json *node = Com_JsonAt(nodes, index);
    const Com_Json *mesh = Com_JsonMember(node, "mesh");
    const long long model = Com_JsonIsInteger(mesh) ? Com_JsonGetInteger(mesh) : -1;
    if (model < 0 || model >= scene->model_count || !local_matrix(node, out->matrix)) return false;
    out->model = (uint32_t)model;

    size_t steps = 0;
    for (uint32_t at = parent[index]; at != UINT32_MAX; at = parent[at]) {
        float above[16], below[16];
        if (++steps >= Com_JsonSize(nodes) || !local_matrix(Com_JsonAt(nodes, at), above)) return false;
        memcpy(below, out->matrix, sizeof below);
        for (size_t c = 0; c < 4; ++c)
            for (size_t r = 0; r < 4; ++r)
                out->matrix[c * 4 + r] = above[r] * below[c * 4] + above[4 + r] * below[c * 4 + 1] +
                                         above[8 + r] * below[c * 4 + 2] + above[12 + r] * below[c * 4 + 3];
    }

    const Pack_Model *shape = &scene->models[model];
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

    const Com_Json *extras = Com_JsonMember(node, "extras");
    const Com_Json *pick = Com_JsonMember(extras, "variation");
    const long long variation = !Com_JsonContains(extras, "variation") ? 0
                                : Com_JsonIsInteger(pick)              ? Com_JsonGetInteger(pick)
                                                                       : -1;
    if (variation < 0 || variation > INT32_MAX) return false;
    /* Without a material to pick from, the draw cycles the frames. */
    out->variation = mesh_picks(doc, out->model) ? (int32_t)variation : R_VARIATION_CYCLE;

    size_t length = 0;
    const char *name = Com_JsonGetString(Com_JsonMember(node, "name"), &length);
    if (Com_JsonContains(node, "name") && (!name || length >= sizeof out->name)) return false;
    if (name) memcpy(out->name, name, length + 1);
    return true;
}

/**
 * Reads the drawn nodes of a document whose models are loaded.
 * @param doc The glTF document.
 * @param scene Receives the nodes.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_nodes(const Com_Json *doc, Pack_Scene *scene)
{
    const Com_Json *nodes = Com_JsonMember(doc, "nodes");
    const size_t count = Com_JsonIsArray(nodes) ? Com_JsonSize(nodes) : 0;
    if (!count || count >= UINT32_MAX) return MOTECH_ERR_FORMAT;
    uint32_t *parent = malloc(count * sizeof *parent);
    scene->nodes = calloc(count, sizeof *scene->nodes);
    int status = parent && scene->nodes ? MOTECH_OK : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK && !read_parents(nodes, parent, (uint32_t)count)) status = MOTECH_ERR_FORMAT;
    for (uint32_t i = 0; status == MOTECH_OK && i < count; ++i) {
        if (!Com_JsonContains(Com_JsonAt(nodes, i), "mesh")) continue;
        if (read_node(doc, parent, i, scene, &scene->nodes[scene->node_count])) ++scene->node_count;
        else status = MOTECH_ERR_FORMAT;
    }
    if (status == MOTECH_OK && !scene->node_count) status = MOTECH_ERR_FORMAT;
    free(parent);
    return status;
}

int Pack_SceneLoad(MoTechVfs *vfs, const char *path, Pack_Scene *out, char *why, size_t capacity)
{
    *out = (Pack_Scene){0};
    void *bytes = nullptr;
    size_t size = 0;
    Com_Json *doc = nullptr;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status == MOTECH_OK) {
        status = Pack_ModelLoadLevel(bytes, size, &out->models, &out->model_count, &doc);
        motech_vfs_free(bytes);
    }
    if (status == MOTECH_OK) status = read_nodes(doc, out);
    Com_JsonFree(doc);
    if (status != MOTECH_OK) {
        (void)snprintf(why, capacity, "%s: not a readable level model (%s)", path, motech_status_name(status));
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
