/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_gibs.c
 * @brief Finds the part of each vertex by the sheet of a character. Vertices at one place are one, since a model holds a corner
 * once for each of its texture places, so skin hangs together across them.
 */
#include "assets/pack_gibs.h"

#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_hash.h"

/* The skin of one part while it is looked for. */
typedef struct Search {
    const GibStand *stand;
    const GibSheet *sheet;
    uint32_t *same;  /* the first vertex at the place of each vertex */
    uint32_t *roots; /* of the skin that hangs together, a vertex for each vertex */
    bool *seeds;     /* a root whose skin holds skin of a joint of the part */
} Search;

/**
 * Looks whether a place lies in the bounds of a region.
 * @param region The region.
 * @param at The place.
 * @return True inside and on the sides.
 */
static bool within(const GibRegion *region, MoTechVec3 at) {
    const bool over = at.x >= region->low.x && at.y >= region->low.y && at.z >= region->low.z;
    const bool under = at.x <= region->high.x && at.y <= region->high.y && at.z <= region->high.z;
    return over && under;
}

/**
 * Finds the vertex that stands for the skin a vertex hangs together with.
 * @param roots The roots so far. The way to the root gets shorter.
 * @param vertex The vertex.
 * @return Its root.
 */
static uint32_t root_of(uint32_t *roots, uint32_t vertex) {
    while (roots[vertex] != vertex) {
        roots[vertex] = roots[roots[vertex]];
        vertex = roots[vertex];
    }
    return vertex;
}

/**
 * Names the first vertex at the place of each vertex.
 * @param stand The skin.
 * @param same Receives a vertex for each vertex.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int join_places(const GibStand *stand, uint32_t *same) {
    const size_t slots = (size_t)stand->vertex_count * 2;
    uint32_t *table = calloc(slots, sizeof *table); /* a vertex and one, 0 for empty */
    if (table == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    for (uint32_t v = 0; v < stand->vertex_count; ++v) {
        const MoTechVec3 at = stand->places[v];
        const float key[3] = {at.x + 0.0f, at.y + 0.0f, at.z + 0.0f}; /* a minus zero is a zero */
        unsigned char bytes[sizeof key];
        memcpy(bytes, key, sizeof key);
        size_t slot = Com_Fnv64Bytes(COM_FNV64_OFFSET, bytes, sizeof bytes) % slots;
        for (; table[slot] != 0; slot = (slot + 1) % slots) {
            const MoTechVec3 held = stand->places[table[slot] - 1];
            if (held.x == at.x && held.y == at.y && held.z == at.z) {
                break;
            }
        }
        if (table[slot] == 0) {
            table[slot] = v + 1;
        }
        same[v] = table[slot] - 1;
    }
    free(table);
    return MOTECH_OK;
}

/**
 * Looks whether a vertex can belong to a part: beyond its cut and in its bounds.
 * @param search The search.
 * @param part The part.
 * @param vertex The vertex.
 * @return True when it can.
 */
static bool reaches(const Search *search, uint32_t part, uint32_t vertex) {
    const GibRegion *region = &search->sheet->regions[part];
    const MoTechVec3 at = search->stand->places[vertex];
    return Pack_GibBeyond(region, at) > 0.0f && within(region, at);
}

/**
 * Joins the skin that can belong to a part along its triangles and marks what holds skin of a joint of the part.
 * @param search The search.
 * @param part The part.
 */
static void hang_together(Search *search, uint32_t part) {
    const GibStand *stand = search->stand;
    for (uint32_t v = 0; v < stand->vertex_count; ++v) {
        search->roots[v] = v;
        search->seeds[v] = false;
    }
    for (uint32_t i = 0; i < stand->corner_count; ++i) {
        const uint32_t next = i % 3 == 2 ? i - 2 : i + 1;
        const uint32_t a = search->same[stand->corners[i]], b = search->same[stand->corners[next]];
        if (reaches(search, part, a) && reaches(search, part, b)) {
            search->roots[root_of(search->roots, a)] = root_of(search->roots, b);
        }
    }
    for (uint32_t i = 0; i < stand->corner_count; ++i) {
        const uint32_t v = stand->corners[i];
        if (search->sheet->owners[stand->bones[v]] == part && reaches(search, part, v)) {
            search->seeds[root_of(search->roots, search->same[v])] = true;
        }
    }
}

/**
 * Tells whether a vertex belongs to the part that was looked for last.
 * @param search The search.
 * @param part The part.
 * @param vertex The vertex.
 * @return True when it does.
 */
static bool belongs(Search *search, uint32_t part, uint32_t vertex) {
    return reaches(search, part, vertex) && search->seeds[root_of(search->roots, search->same[vertex])];
}

/**
 * Looks whether every vertex, joint and corner is in range and every place is a number.
 * @param stand The skin.
 * @return True when all are.
 */
static bool stand_valid(const GibStand *stand) {
    if (stand->places == nullptr || stand->bones == nullptr || stand->corners == nullptr) {
        return false;
    }
    if (stand->vertex_count == 0 || stand->corner_count % 3 != 0) {
        return false;
    }
    for (uint32_t i = 0; i < stand->corner_count; ++i) {
        const uint32_t v = stand->corners[i];
        if (v >= stand->vertex_count || stand->bones[v] >= MOTECH_SKELETON_MAX_JOINTS ||
            !Pack_GibFinite(stand->places[v])) {
            return false;
        }
    }
    return true;
}

static void search_free(Search *search) {
    free(search->same);
    free(search->roots);
    free(search->seeds);
}

/**
 * Makes a search ready for its first part.
 * @param stand The skin.
 * @param sheet The sheet.
 * @param out Receives the search. The caller frees it, also after a failure.
 * @return The statuses of Pack_GibLabel.
 */
static int search_begin(const GibStand *stand, const GibSheet *sheet, Search *out) {
    *out = (Search){.stand = stand, .sheet = sheet};
    if (stand == nullptr || sheet == nullptr || !stand_valid(stand)) {
        return MOTECH_ERR_INVALID;
    }
    out->same = calloc(stand->vertex_count, sizeof *out->same);
    out->roots = calloc(stand->vertex_count, sizeof *out->roots);
    out->seeds = calloc(stand->vertex_count, sizeof *out->seeds);
    if (out->same == nullptr || out->roots == nullptr || out->seeds == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    return join_places(stand, out->same);
}

int Pack_GibLabel(const GibStand *stand, const GibSheet *sheet, uint8_t *parts) {
    if (parts == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    Search search;
    const int status = search_begin(stand, sheet, &search);
    if (status == MOTECH_OK) {
        memset(parts, GIB_TORSO, stand->vertex_count);
        for (uint32_t part = GIB_HEAD; part < GIB_PARTS; ++part) {
            hang_together(&search, part);
            for (uint32_t v = 0; v < stand->vertex_count; ++v) {
                if (parts[v] == GIB_TORSO && belongs(&search, part, v)) {
                    parts[v] = (uint8_t)part;
                }
            }
        }
    }
    search_free(&search);
    return status;
}

/**
 * Looks at the skin of the part that was looked for last.
 * @param search The search.
 * @param part The part.
 * @param taken The vertices of the parts before it, to which its own are added.
 * @return What is wrong with it.
 */
static GibFault fault_of(Search *search, uint32_t part, bool *taken) {
    const GibStand *stand = search->stand;
    const GibRegion *region = &search->sheet->regions[part];
    bool skin = false, cut = false;
    for (uint32_t i = 0; i < stand->corner_count; ++i) {
        const uint32_t next = i % 3 == 2 ? i - 2 : i + 1;
        const uint32_t a = stand->corners[i], b = stand->corners[next];
        const bool from = belongs(search, part, a), to = belongs(search, part, b);
        skin = skin || from;
        cut = cut || from != to;
        if (from != to && Pack_GibBeyond(region, stand->places[from ? b : a]) > 0.0f) {
            return GIB_PAST_BOUNDS;
        }
        if (from && taken[a]) {
            return GIB_SHARED;
        }
    }
    if (!skin) {
        return GIB_NO_SKIN;
    }
    for (uint32_t v = 0; v < stand->vertex_count; ++v) {
        taken[v] = taken[v] || belongs(search, part, v);
    }
    return cut ? GIB_SOUND : GIB_NO_CUT;
}

/**
 * Looks at the skin that no part took.
 * @param search The search.
 * @param taken The vertices of the other parts.
 * @return What is wrong with the torso.
 */
static GibFault torso_fault(const Search *search, const bool *taken) {
    bool skin = false;
    for (uint32_t i = 0; i < search->stand->corner_count; ++i) {
        const uint32_t v = search->stand->corners[i];
        if (taken[v]) {
            continue;
        }
        skin = true;
        if (!within(&search->sheet->regions[GIB_TORSO], search->stand->places[v])) {
            return GIB_PAST_BOUNDS;
        }
    }
    return skin ? GIB_SOUND : GIB_NO_SKIN;
}

int Pack_GibCheck(const GibStand *stand, const GibSheet *sheet, GibPartName *part, GibFault *fault) {
    if (part == nullptr || fault == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    Search search;
    int status = search_begin(stand, sheet, &search);
    bool *taken = status == MOTECH_OK ? calloc(stand->vertex_count, sizeof *taken) : nullptr;
    if (status == MOTECH_OK && taken == nullptr) {
        status = MOTECH_ERR_NOMEM;
    }
    *fault = GIB_SOUND;
    for (uint32_t name = GIB_HEAD; status == MOTECH_OK && *fault == GIB_SOUND && name < GIB_PARTS; ++name) {
        hang_together(&search, name);
        *part = (GibPartName)name;
        *fault = fault_of(&search, name, taken);
    }
    if (status == MOTECH_OK && *fault == GIB_SOUND) {
        *part = GIB_TORSO;
        *fault = torso_fault(&search, taken);
    }
    free(taken);
    search_free(&search);
    return status;
}

void Pack_GibStance(const Pack_Fighter *fighter, const Pack_Model *model, float (*out)[16]) {
    static const float units[4][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}};
    for (uint32_t j = 0; j < fighter->joint_count; ++j) {
        const float *bind = model->bind[j]; /* from the model to the joint */
        const MoTechPose *stance = &fighter->stance[j];
        MoTechVec3 columns[4];
        for (size_t c = 0; c < 4; ++c) {
            columns[c] = motech_vec3_add(stance->position, motech_quat_rotate(stance->rotation, Pack_GibPlace(bind, units[c])));
        }
        for (size_t c = 0; c < 4; ++c) {
            const MoTechVec3 column = c < 3 ? motech_vec3_sub(columns[c], columns[3]) : columns[3];
            memcpy(&out[j][c * 4], &column, sizeof column);
            out[j][c * 4 + 3] = c < 3 ? 0.0f : 1.0f;
        }
    }
}
