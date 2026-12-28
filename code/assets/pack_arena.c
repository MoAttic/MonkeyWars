/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_arena.c
 * @brief The reader of one arena directory. level.json is motech.level/1: a member outside its schema refuses the file,
 *        the members the game does not read are skipped. The solid mesh and the lift meshes are MTLM version 1, their
 *        surface numbers are those of level.json. Nothing has a default that the schema does not give.
 */
#include "assets/pack_arena.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    (void)snprintf(why, capacity, "%s: %s", path, reason);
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
 * Reads an array of a fixed count of finite numbers.
 * @param list The array.
 * @param out Receives them.
 * @param count How many it must hold.
 * @return true when it holds exactly those.
 */
static bool numbers(const Com_Json *list, float *out, size_t count)
{
    if (!Com_JsonIsArray(list) || Com_JsonSize(list) != count) return false;
    for (size_t i = 0; i < count; ++i)
        if (!number(Com_JsonAt(list, i), &out[i])) return false;
    return true;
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
    mesh->verts = (float (*)[3])(bytes + MTLM_HEADER_BYTES);
    mesh->tris = (uint32_t (*)[3])(bytes + MTLM_HEADER_BYTES + 12u * (size_t)header[2]);
    mesh->surface = (uint16_t *)(mesh->tris + header[3]);
    for (uint32_t v = 0; v < mesh->vert_count; ++v)
        for (int axis = 0; axis < 3; ++axis)
            if (!isfinite(mesh->verts[v][axis]))
                return refuse(why, capacity, path, "a vertex is not finite", MOTECH_ERR_FORMAT);
    for (uint32_t t = 0; t < mesh->tri_count; ++t) {
        for (int corner = 0; corner < 3; ++corner)
            if (mesh->tris[t][corner] >= mesh->vert_count)
                return refuse(why, capacity, path, "a triangle names a vertex past the end", MOTECH_ERR_FORMAT);
        if (mesh->surface[t] >= surfaces)
            return refuse(why, capacity, path, "a triangle names a surface level.json lacks", MOTECH_ERR_FORMAT);
    }
    return MOTECH_OK;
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
        const Com_Json *climb = Com_JsonMember(entry, "climb");
        Pack_Surface *surface = &out->surfaces[i];
        surface->wet = Com_JsonContains(entry, "water_y");
        const bool climb_read = !climb || Com_JsonIsBool(climb);
        const bool flags_read = members_within(entry, "solid water_y damage climb ") && Com_JsonIsBool(solid) && climb_read;
        const bool water_read = !surface->wet || number(Com_JsonMember(entry, "water_y"), &surface->water_y);
        bool damage_read = true;
        if (Com_JsonContains(entry, "damage"))
            damage_read = number(Com_JsonMember(entry, "damage"), &surface->damage) && surface->damage >= 0.0f;
        if (!flags_read || !water_read || !damage_read) return MOTECH_ERR_FORMAT;
        surface->solid = Com_JsonGetBool(solid);
        surface->climb = climb && Com_JsonGetBool(climb);
    }
    return MOTECH_OK;
}

/**
 * Reads why a lift leaves its two stops.
 * @param leaves The field: "timed" or "ridden" at the place of rest, then "timed" or "empty" at the other stop.
 * @param lift The lift being filled.
 * @return true when both are known.
 */
static bool read_leaves(const Com_Json *leaves, Pack_Lift *lift)
{
    if (!Com_JsonIsArray(leaves) || Com_JsonSize(leaves) != 2) return false;
    const char *first = Com_JsonGetString(Com_JsonAt(leaves, 0), nullptr);
    const char *second = Com_JsonGetString(Com_JsonAt(leaves, 1), nullptr);
    if (!first || !second) return false;
    lift->ridden = strcmp(first, "ridden") == 0;
    lift->empty = strcmp(second, "empty") == 0;
    const bool first_known = lift->ridden || strcmp(first, "timed") == 0;
    const bool second_known = lift->empty || strcmp(second, "timed") == 0;
    return first_known && second_known;
}

/**
 * Reads the way of a lift: its two stops, its speed and its two rests.
 * @param entry The lift.
 * @param lift The lift being filled.
 * @return true when all are numbers a lift can have.
 */
static bool read_way(const Com_Json *entry, Pack_Lift *lift)
{
    const Com_Json *stops = Com_JsonMember(entry, "stops");
    if (!Com_JsonIsArray(stops) || Com_JsonSize(stops) != 2) return false;
    for (size_t i = 0; i < 2; ++i)
        if (!numbers(Com_JsonAt(stops, i), lift->stops[i], 3)) return false;
    if (!number(Com_JsonMember(entry, "speed"), &lift->speed) || !numbers(Com_JsonMember(entry, "rest"), lift->rest, 2)) return false;
    return lift->speed >= 0.0f && lift->rest[0] >= 0.0f && lift->rest[1] >= 0.0f;
}

/**
 * Reads one lift and its mesh.
 * @param vfs The file system.
 * @param json level.json, for the refusals.
 * @param entry The lift.
 * @param out The arena, whose scene is loaded.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_lift(MoTechVfs *vfs, const char *json, const Com_Json *entry, Pack_ArenaFile *out, char *why,
                     size_t capacity)
{
    Pack_Lift *lift = &out->lifts[out->lift_count++];
    const char *node = Com_JsonGetString(Com_JsonMember(entry, "node"), nullptr);
    const char *mesh = path_member(entry, "collision");
    if (!members_within(entry, "object actor instance node collision stops speed rest leaves ") || !node || !mesh)
        return refuse(why, capacity, json, "a lift is not as the schema has it", MOTECH_ERR_FORMAT);
    if (!node[0] || !read_way(entry, lift))
        return refuse(why, capacity, json, "a lift is not as the schema has it", MOTECH_ERR_FORMAT);
    if (!read_leaves(Com_JsonMember(entry, "leaves"), lift))
        return refuse(why, capacity, json,
                      "a lift does not say why it leaves its stops. Make the pack again with the current ModInstaller",
                      MOTECH_ERR_FORMAT);
    while (lift->node < out->scene.node_count && strcmp(out->scene.nodes[lift->node].name, node) != 0) ++lift->node;
    if (lift->node == out->scene.node_count)
        return refuse(why, capacity, json, "a lift names a node the geometry lacks", MOTECH_ERR_FORMAT);
    return load_mesh(vfs, mesh, out->surface_count, &lift->mesh, why, capacity);
}

/**
 * Reads the lifts, which stand in the drawn scene. An arena without the field has none.
 * @param vfs The file system.
 * @param json level.json, for the refusals.
 * @param lifts The field, or null.
 * @param out The arena, whose scene is loaded.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_lifts(MoTechVfs *vfs, const char *json, const Com_Json *lifts, Pack_ArenaFile *out, char *why,
                      size_t capacity)
{
    if (!lifts) return MOTECH_OK;
    if (!Com_JsonIsArray(lifts)) return refuse(why, capacity, json, "lifts is no array", MOTECH_ERR_FORMAT);
    const size_t count = Com_JsonSize(lifts);
    if (!count) return MOTECH_OK;
    out->lifts = calloc(count, sizeof *out->lifts);
    if (!out->lifts) return refuse(why, capacity, json, "out of memory", MOTECH_ERR_NOMEM);
    int status = MOTECH_OK;
    for (size_t i = 0; status == MOTECH_OK && i < count; ++i)
        status = read_lift(vfs, json, Com_JsonAt(lifts, i), out, why, capacity);
    return status;
}

/**
 * Makes the rows of an optional list of level.json.
 * @param json level.json, for the refusals.
 * @param list The field, or null for an arena without it.
 * @param reason The refusal of a field that is no array.
 * @param row_size Bytes of one row.
 * @param rows Receives a zeroed row for each entry, or null for none.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int make_rows(const char *json, const Com_Json *list, const char *reason, size_t row_size, void **rows, char *why,
                     size_t capacity)
{
    *rows = nullptr;
    if (!list) return MOTECH_OK;
    if (!Com_JsonIsArray(list)) return refuse(why, capacity, json, reason, MOTECH_ERR_FORMAT);
    const size_t count = Com_JsonSize(list);
    if (!count) return MOTECH_OK;
    *rows = calloc(count, row_size);
    return *rows ? MOTECH_OK : refuse(why, capacity, json, "out of memory", MOTECH_ERR_NOMEM);
}

/**
 * Reads the ladders. An arena without the field has none.
 * @param json level.json, for the refusals.
 * @param ladders The field, or null.
 * @param out Receives them.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_ladders(const char *json, const Com_Json *ladders, Pack_ArenaFile *out, char *why, size_t capacity)
{
    void *rows = nullptr;
    const int status = make_rows(json, ladders, "ladders is no array", sizeof *out->ladders, &rows, why, capacity);
    out->ladders = rows;
    if (!rows) return status;
    for (const size_t count = Com_JsonSize(ladders); out->ladder_count < count; ++out->ladder_count) {
        const Com_Json *entry = Com_JsonAt(ladders, out->ladder_count);
        Pack_Ladder *ladder = &out->ladders[out->ladder_count];
        const bool read = members_within(entry, "foot head ") && numbers(Com_JsonMember(entry, "foot"), ladder->foot, 3) &&
                          numbers(Com_JsonMember(entry, "head"), ladder->head, 3);
        if (!read || ladder->head[1] <= ladder->foot[1])
            return refuse(why, capacity, json, "a ladder is not a foot and a head above it", MOTECH_ERR_FORMAT);
    }
    return MOTECH_OK;
}

/**
 * Reads the box of a pad and the place it leads to, which lies outside the box.
 * @param entry The pad.
 * @param place The member that names the place.
 * @param low Receives the low corner.
 * @param high Receives the high corner, above the low one on every axis.
 * @param out Receives the place.
 * @return true for a sound pad.
 */
static bool read_pad(const Com_Json *entry, const char *place, float low[3], float high[3], float out[3])
{
    if (!numbers(Com_JsonMember(entry, "low"), low, 3) || !numbers(Com_JsonMember(entry, "high"), high, 3) ||
        !numbers(Com_JsonMember(entry, place), out, 3))
        return false;
    bool outside = false;
    for (int axis = 0; axis < 3; ++axis) {
        if (low[axis] >= high[axis]) return false;
        outside = outside || out[axis] < low[axis] || out[axis] > high[axis];
    }
    return outside;
}

/**
 * Reads the teleporters. An arena without the field has none.
 * @param json level.json, for the refusals.
 * @param teleporters The field, or null.
 * @param out Receives them.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_teleporters(const char *json, const Com_Json *teleporters, Pack_ArenaFile *out, char *why, size_t capacity)
{
    void *rows = nullptr;
    const int status =
        make_rows(json, teleporters, "teleporters is no array", sizeof *out->teleporters, &rows, why, capacity);
    out->teleporters = rows;
    if (!rows) return status;
    for (const size_t count = Com_JsonSize(teleporters); out->teleporter_count < count; ++out->teleporter_count) {
        const Com_Json *entry = Com_JsonAt(teleporters, out->teleporter_count);
        Pack_Teleporter *pad = &out->teleporters[out->teleporter_count];
        const bool placed = read_pad(entry, "destination", pad->low, pad->high, pad->destination);
        const bool turned = number(Com_JsonMember(entry, "yaw"), &pad->yaw);
        if (!members_within(entry, "low high destination yaw ") || !placed || !turned)
            return refuse(why, capacity, json, "a teleporter is not a box, a destination outside it and a yaw",
                          MOTECH_ERR_FORMAT);
    }
    return MOTECH_OK;
}

/**
 * Reads the springs. An arena without the field has none.
 * @param json level.json, for the refusals.
 * @param springs The field, or null.
 * @param out Receives them.
 * @param why Receives a refusal.
 * @param capacity Size of why.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int read_springs(const char *json, const Com_Json *springs, Pack_ArenaFile *out, char *why, size_t capacity)
{
    void *rows = nullptr;
    const int status = make_rows(json, springs, "springs is no array", sizeof *out->springs, &rows, why, capacity);
    out->springs = rows;
    if (!rows) return status;
    for (const size_t count = Com_JsonSize(springs); out->spring_count < count; ++out->spring_count) {
        const Com_Json *entry = Com_JsonAt(springs, out->spring_count);
        Pack_Spring *pad = &out->springs[out->spring_count];
        const bool placed = read_pad(entry, "landing", pad->low, pad->high, pad->landing);
        const bool rising = number(Com_JsonMember(entry, "rise"), &pad->rise) && pad->rise > 0.0f;
        if (!members_within(entry, "low high landing rise ") || !placed || !rising)
            return refuse(why, capacity, json, "a spring is not a box, a landing outside it and a rise above zero",
                          MOTECH_ERR_FORMAT);
    }
    return MOTECH_OK;
}

/**
 * Reads what a parsed level.json names.
 * @param vfs The file system.
 * @param json Its path.
 * @param doc The document.
 * @param drawn False to leave the drawn scene, its lifts, the ladders and the pads unread.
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
        "schema name geometry collision surfaces starts instances pickups lifts ladders teleporters springs nav ";
    if (!members_within(doc, members) || !versioned || !filed)
        return refuse(why, capacity, json, "not a motech.level/1 document", MOTECH_ERR_FORMAT);
    int status = read_surfaces(Com_JsonMember(doc, "surfaces"), out);
    if (status != MOTECH_OK) return refuse(why, capacity, json, "bad surfaces", status);
    status = load_mesh(vfs, collision, out->surface_count, &out->solid, why, capacity);
    if (!drawn) return status;
    if (status == MOTECH_OK) status = Pack_SceneLoad(vfs, geometry, &out->scene, why, capacity);
    if (status == MOTECH_OK) status = read_lifts(vfs, json, Com_JsonMember(doc, "lifts"), out, why, capacity);
    if (status == MOTECH_OK) status = read_ladders(json, Com_JsonMember(doc, "ladders"), out, why, capacity);
    if (status == MOTECH_OK) status = read_teleporters(json, Com_JsonMember(doc, "teleporters"), out, why, capacity);
    if (status == MOTECH_OK) status = read_springs(json, Com_JsonMember(doc, "springs"), out, why, capacity);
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
    for (uint32_t i = 0; i < file->lift_count; ++i) motech_vfs_free(file->lifts[i].mesh.bytes);
    motech_vfs_free(file->solid.bytes);
    free(file->surfaces);
    free(file->lifts);
    free(file->ladders);
    free(file->teleporters);
    free(file->springs);
    Pack_SceneFree(&file->scene);
    *file = (Pack_ArenaFile){0};
}
