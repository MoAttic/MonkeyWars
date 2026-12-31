/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_arena.c
 * @brief The reader of one arena directory. level.json is motech.level/1: a member outside its schema refuses the file,
 *        the members the game does not read are skipped. The solid mesh is MTLM version 1, its surface
 *        numbers are those of level.json. Nothing has a default that the schema does not give.
 *        The member lighting may be absent. One that is there is checked whole against the normalization contract.
 */
#include "assets/pack_arena.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_json.h"
#include "qcommon/com_json.h"

enum { MTLM_HEADER_BYTES = 16, ARENA_PATH_BYTES = 256 };

/**
 * Writes the one line of a refusal.
 * @param why Receives the line.
 * @param capacity Size of why.
 * @param path The file.
 * @param reason What is wrong with it.
 * @param status The status to hand back.
 * @return status.
 */
static int refuse(char *why, size_t capacity, const char *path, const char *reason, int status)
{
    if (snprintf(why, capacity, "%s: %s", path, reason) < 0 && capacity) why[0] = '\0';
    return status;
}

/**
 * Tells whether a list of names holds a name.
 * @param names The names, separated and closed by spaces.
 * @param key The name.
 * @param length Its length, above zero.
 * @return true for a whole name of the list.
 */
static bool lists(const char *names, const char *key, size_t length)
{
    for (const char *at = strstr(names, key); at; at = strstr(at + 1, key)) {
        const bool starts = at == names || at[-1] == ' ';
        if (starts && at[length] == ' ') return true;
    }
    return false;
}

/**
 * Tells whether a value is an object that holds no member outside a list.
 * @param object The value.
 * @param names The members of the schema, separated and closed by spaces.
 * @return true for such an object.
 */
static bool members_within(const Com_Json *object, const char *names)
{
    if (!Com_JsonIsObject(object)) return false;
    for (size_t i = 0; i < Com_JsonSize(object); ++i) {
        size_t length = 0;
        const char *key = Com_JsonKeyAt(object, i, &length);
        if (!length || strchr(key, ' ') || !lists(names, key, length)) return false;
    }
    return true;
}

/**
 * Reads a finite number.
 * @param value The value.
 * @param out Receives it.
 * @return true for a finite number.
 */
static bool number(const Com_Json *value, float *out)
{
    *out = (float)Com_JsonGetNumber(value);
    return Com_JsonIsNumber(value) && isfinite(*out);
}

/**
 * Reads a pack path.
 * @param object The object.
 * @param key The member.
 * @return The path, nullptr when the member holds no valid one.
 */
static const char *path_member(const Com_Json *object, const char *key)
{
    const char *path = Com_JsonGetString(Com_JsonMember(object, key), nullptr);
    return path && motech_pack_path_valid(path) ? path : nullptr;
}

/**
 * Tells what is wrong with the vertices and triangles of a whole mesh.
 * @param mesh The mesh.
 * @param surfaces The number of surfaces a triangle may name.
 * @return The reason of a refusal, nullptr for a sound mesh.
 */
static const char *mesh_fault(const Pack_CollisionMesh *mesh, uint32_t surfaces)
{
    for (uint32_t v = 0; v < mesh->vert_count; ++v)
        for (int axis = 0; axis < 3; ++axis)
            if (!isfinite(mesh->verts[v][axis])) return "a vertex is not finite";
    for (uint32_t t = 0; t < mesh->tri_count; ++t) {
        for (int corner = 0; corner < 3; ++corner)
            if (mesh->tris[t][corner] >= mesh->vert_count) return "a triangle names a vertex past the end";
        if (mesh->surface[t] >= surfaces) return "a triangle names a surface level.json lacks";
    }
    return nullptr;
}

/**
 * Reads a solid mesh. The arrays point into the file bytes.
 * @param vfs The file system.
 * @param path The file.
 * @param surfaces The number of surfaces a triangle may name.
 * @param mesh Receives the mesh. Its bytes are freed by Pack_ArenaFree, also after a refusal.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int load_mesh(MoTechVfs *vfs, const char *path, uint32_t surfaces, Pack_CollisionMesh *mesh, char *why,
                     size_t capacity)
{
    const int status = motech_vfs_read(vfs, path, &mesh->bytes, &mesh->size);
    if (status != MOTECH_OK) return refuse(why, capacity, path, motech_status_name(status), status);
    uint8_t *bytes = mesh->bytes;
    uint32_t header[4] = {0};
    if (mesh->size >= MTLM_HEADER_BYTES) memcpy(header, bytes, sizeof header);
    const uint64_t need = MTLM_HEADER_BYTES + 12u * (uint64_t)header[2] + 14u * (uint64_t)header[3];
    /* The writer pads the file to four bytes. */
    const bool headed = mesh->size >= MTLM_HEADER_BYTES && memcmp(bytes, "MTLM", 4) == 0 && header[1] == 1;
    const bool filled = header[2] && header[3];
    const bool whole = mesh->size >= need && mesh->size - need <= 3;
    if (!headed || !filled || !whole)
        return refuse(why, capacity, path, "not a whole MTLM of version 1", MOTECH_ERR_FORMAT);
    mesh->vert_count = header[2];
    mesh->tri_count = header[3];
    mesh->verts = (float (*)[3])(void *)(bytes + MTLM_HEADER_BYTES);
    mesh->tris = (uint32_t (*)[3])(void *)(bytes + MTLM_HEADER_BYTES + 12u * (size_t)header[2]);
    mesh->surface = (uint16_t *)(mesh->tris + header[3]);
    const char *fault = mesh_fault(mesh, surfaces);
    return fault ? refuse(why, capacity, path, fault, MOTECH_ERR_FORMAT) : MOTECH_OK;
}

/**
 * Reads the surfaces.
 * @param list The surfaces array.
 * @param out Receives them.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_surfaces(const Com_Json *list, Pack_ArenaFile *out)
{
    const size_t count = Com_JsonIsArray(list) ? Com_JsonSize(list) : 0;
    if (!count || count > UINT16_MAX + 1u) return MOTECH_ERR_FORMAT;
    out->surfaces = calloc(count, sizeof *out->surfaces);
    if (!out->surfaces) return MOTECH_ERR_NOMEM;
    out->surface_count = (uint32_t)count;
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *entry = Com_JsonAt(list, i);
        const Com_Json *solid = Com_JsonMember(entry, "solid");
        Pack_Surface *surface = &out->surfaces[i];
        surface->wet = Com_JsonContains(entry, "water_y");
        const bool flags_read = members_within(entry, "solid water_y damage ") && Com_JsonIsBool(solid);
        const bool water_read = !surface->wet || number(Com_JsonMember(entry, "water_y"), &surface->water_y);
        bool damage_read = true;
        if (Com_JsonContains(entry, "damage"))
            damage_read = number(Com_JsonMember(entry, "damage"), &surface->damage) && surface->damage >= 0.0f;
        if (!flags_read || !water_read || !damage_read) return MOTECH_ERR_FORMAT;
        surface->solid = Com_JsonGetBool(solid);
    }
    return MOTECH_OK;
}

/**
 * Tells whether a value is a colour: three numbers from 0 to 1.
 * @param value The value, or nullptr for a missing member.
 * @return true for such a colour.
 */
static bool colour(const Com_Json *value)
{
    float read[3];
    if (!Pack_JsonVec3(value, read)) return false;
    for (int k = 0; k < 3; ++k)
        if (read[k] < 0.0f || read[k] > 1.0f) return false;
    return true;
}

/**
 * Tells whether a part of the lighting holds its form and nothing else.
 * @param part The part, or nullptr for a missing member.
 * @param form The form.
 * @return true for such a part.
 */
static bool formed(const Com_Json *part, const char *form)
{
    static const char *const names[] = {"form", nullptr};
    return Pack_JsonOnly(part, names) && Pack_JsonIs(Com_JsonMember(part, "form"), form);
}

/**
 * Tells whether a value is the light rig of a level: an ambient colour and one directional light.
 * @param rig The value, or nullptr for a missing member.
 * @return true for such a rig.
 */
static bool level_rig(const Com_Json *rig)
{
    static const char *const names[] = {"form", "ambient", "lights", nullptr};
    static const char *const light_names[] = {"type", "color", "intensity", "shadow", "direction", nullptr};
    const Com_Json *lights = Com_JsonMember(rig, "lights");
    const bool headed = Pack_JsonOnly(rig, names) && Pack_JsonIs(Com_JsonMember(rig, "form"), "level");
    const bool shaded = colour(Com_JsonMember(rig, "ambient"));
    const bool single = Com_JsonIsArray(lights) && Com_JsonSize(lights) == 1;
    if (!headed || !shaded || !single) return false;
    const Com_Json *light = Com_JsonAt(lights, 0);
    float intensity = 0.0f, way[3] = {0};
    const bool sun = Pack_JsonOnly(light, light_names) && Pack_JsonIs(Com_JsonMember(light, "type"), "directional");
    const bool tinted = colour(Com_JsonMember(light, "color")) && Com_JsonIsBool(Com_JsonMember(light, "shadow"));
    const bool strong = Pack_JsonFloat(Com_JsonMember(light, "intensity"), 0.0, &intensity);
    const bool aimed = Pack_JsonVec3(Com_JsonMember(light, "direction"), way);
    if (!sun || !tinted || !strong) return false;
    if (!aimed) return false;
    return way[0] != 0.0f || way[1] != 0.0f || way[2] != 0.0f;
}

/**
 * Tells whether a value is a fog: a colour and two distances in metres, near before far.
 * @param fog The value, or nullptr for a missing member.
 * @return true for such a fog.
 */
static bool fogged(const Com_Json *fog)
{
    static const char *const names[] = {"color", "near", "far", nullptr};
    float near_at = 0.0f, far_at = 0.0f;
    const bool tinted = Pack_JsonOnly(fog, names) && colour(Com_JsonMember(fog, "color"));
    const bool started = Pack_JsonFloat(Com_JsonMember(fog, "near"), 0.0, &near_at);
    const bool ended = Pack_JsonFloat(Com_JsonMember(fog, "far"), 0.0, &far_at);
    if (!tinted || !started || !ended) return false;
    return near_at < far_at;
}

/**
 * Tells whether a value is the fog of a region, with or without one under water.
 * @param part The value, or nullptr for a missing member.
 * @return true for such a fog.
 */
static bool region_fog(const Com_Json *part)
{
    static const char *const names[] = {"form", "fog", "underwater", nullptr};
    if (!Pack_JsonOnly(part, names) || !Pack_JsonIs(Com_JsonMember(part, "form"), "region") ||
        !fogged(Com_JsonMember(part, "fog")))
        return false;
    return !Com_JsonContains(part, "underwater") || fogged(Com_JsonMember(part, "underwater"));
}

/**
 * Tells whether a value is the member lighting of level.json. Every part is required.
 * @param lighting The member.
 * @return true for a whole member of the normalization contract.
 */
static bool lit(const Com_Json *lighting)
{
    static const char *const names[] = {"normals", "light_rig", "fog", "baked", "dynamic_hints", nullptr};
    const Com_Json *baked = Com_JsonMember(lighting, "baked");
    const bool shaped = Pack_JsonOnly(lighting, names) && formed(Com_JsonMember(lighting, "normals"), "vertex");
    const bool rigged = level_rig(Com_JsonMember(lighting, "light_rig"));
    const bool misted = region_fog(Com_JsonMember(lighting, "fog"));
    const bool stored = formed(baked, "absent") || formed(baked, "light_volumes");
    const bool hinted = formed(Com_JsonMember(lighting, "dynamic_hints"), "absent");
    if (!shaped || !rigged || !misted) return false;
    return stored && hinted;
}

/**
 * Reads what a parsed level.json names.
 * @param vfs The file system.
 * @param json Its path.
 * @param doc The document.
 * @param drawn False to leave the drawn scene unread.
 * @param out Receives the arena.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_level(MoTechVfs *vfs, const char *json, const Com_Json *doc, bool drawn, Pack_ArenaFile *out, char *why,
                      size_t capacity)
{
    const char *schema = Com_JsonGetString(Com_JsonMember(doc, "schema"), nullptr);
    const char *geometry = path_member(doc, "geometry"), *collision = path_member(doc, "collision");
    const bool versioned = schema && strcmp(schema, "motech.level/1") == 0;
    const bool filed = geometry && collision;
    static const char members[] =
        "schema name geometry collision surfaces starts instances pickups nav lighting ";
    if (!members_within(doc, members) || !versioned || !filed)
        return refuse(why, capacity, json, "not a motech.level/1 document", MOTECH_ERR_FORMAT);
    if (Com_JsonContains(doc, "lighting") && !lit(Com_JsonMember(doc, "lighting")))
        return refuse(why, capacity, json, "bad lighting", MOTECH_ERR_FORMAT);
    int status = read_surfaces(Com_JsonMember(doc, "surfaces"), out);
    if (status != MOTECH_OK) return refuse(why, capacity, json, "bad surfaces", status);
    status = load_mesh(vfs, collision, out->surface_count, &out->solid, why, capacity);
    if (!drawn) return status;
    if (status == MOTECH_OK) status = Pack_SceneLoad(vfs, geometry, &out->scene, why, capacity);
    return status;
}

/**
 * Reads the files of an arena.
 * @param vfs The file system.
 * @param directory Its directory.
 * @param drawn False for its surfaces and its solid mesh alone.
 * @param out Receives the arena, empty after a refusal.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int load(MoTechVfs *vfs, const char *directory, bool drawn, Pack_ArenaFile *out, char *why, size_t capacity)
{
    *out = (Pack_ArenaFile){0};
    char path[ARENA_PATH_BYTES];
    const int length = snprintf(path, sizeof path, "%s/level.json", directory);
    if (length < 0 || (size_t)length >= sizeof path)
        return refuse(why, capacity, directory, "the path is too long", MOTECH_ERR_INVALID);
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status != MOTECH_OK) return refuse(why, capacity, path, motech_status_name(status), status);
    Com_Json *doc = Com_JsonParse(bytes, size);
    motech_vfs_free(bytes);
    status = read_level(vfs, path, doc, drawn, out, why, capacity);
    Com_JsonFree(doc);
    if (status != MOTECH_OK) Pack_ArenaFree(out);
    return status;
}

int Pack_ArenaLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity)
{
    return load(vfs, directory, true, out, why, capacity);
}

int Pack_ArenaSolidLoad(MoTechVfs *vfs, const char *directory, Pack_ArenaFile *out, char *why, size_t capacity)
{
    return load(vfs, directory, false, out, why, capacity);
}

void Pack_ArenaFree(Pack_ArenaFile *file)
{
    motech_vfs_free(file->solid.bytes);
    free(file->surfaces);
    Pack_SceneFree(&file->scene);
    *file = (Pack_ArenaFile){0};
}
