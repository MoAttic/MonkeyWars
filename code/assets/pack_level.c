/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_level.c
 * @brief Opens one imported level: levels/NNNN/level.json names the sections and, when the level has exported
 *        geometry, the level.glb path under its geometry key. Each section is levels/NNNN/<section>.bin. Every file is
 *        read through the VFS, so a mod file overrides the base file of the same path. A file that level.json names
 *        and the pack lacks or cannot read fails the open. A level.json with no geometry key opens with no geometry.
 */
#include "assets/pack_level.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_json.h"

/** The most bytes of one level.json the reader takes in. */
enum { LEVEL_JSON_LIMIT = COM_JSON_MAX_DOCUMENT_BYTES, LEVEL_PATH_BYTES = 128 };

/**
 * Reads one named section file into the level.
 * @param vfs The mounted VFS.
 * @param directory The level directory such as levels/0003.
 * @param name The section name, already checked as a pack name.
 * @param section Receives the name and the heap bytes.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_INVALID or MOTECH_ERR_NOMEM.
 */
static int read_section(MoTechVfs *vfs, const char *directory, const char *name, Pack_LevelSectionData *section)
{
    char path[LEVEL_PATH_BYTES];
    if (snprintf(path, sizeof path, "%s/%s.bin", directory, name) >= (int)sizeof path ||
        strlen(name) >= sizeof section->name)
        return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status == MOTECH_ERR_NOT_FOUND) (void)fprintf(stderr, "pack: %s is not in the pack\n", path);
    if (status != MOTECH_OK) return status;
    section->bytes = malloc(size ? size : 1);
    if (!section->bytes) {
        motech_vfs_free(bytes);
        return MOTECH_ERR_NOMEM;
    }
    if (size) memcpy(section->bytes, bytes, size);
    motech_vfs_free(bytes);
    section->size = size;
    memcpy(section->name, name, strlen(name) + 1);
    return MOTECH_OK;
}

/**
 * Tells whether a parsed level.json is that of the level.
 * @param doc The document.
 * @param id The level identifier the json must carry.
 * @param geometry The only geometry path the json may name.
 * @return true for an object with that id, a list of sections and no other geometry.
 */
static bool document_ok(const Com_Json *doc, uint32_t id, const char *geometry)
{
    const Com_Json *number = Com_JsonMember(doc, "id");
    const Com_Json *geometry_key = Com_JsonMember(doc, "geometry");
    const bool shaped = Com_JsonIsObject(doc) && Com_JsonIsArray(Com_JsonMember(doc, "sections"));
    const bool numbered = Com_JsonIsInteger(number) && Com_JsonGetInteger(number) == (long long)id;
    if (!geometry_key) return shaped && numbered;
    const char *named_geometry = Com_JsonGetString(geometry_key, nullptr);
    const bool placed = named_geometry && strcmp(named_geometry, geometry) == 0;
    return shaped && numbered && placed;
}

/**
 * Reads every section level.json names.
 * @param vfs The mounted VFS.
 * @param directory The level directory such as levels/0003.
 * @param named The array of section names.
 * @param level Receives the sections.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_INVALID, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_named(MoTechVfs *vfs, const char *directory, const Com_Json *named, Pack_Level *level)
{
    const size_t count = Com_JsonSize(named);
    if (count) {
        level->sections = calloc(count, sizeof *level->sections);
        if (!level->sections) return MOTECH_ERR_NOMEM;
    }
    int status = MOTECH_OK;
    for (size_t i = 0; status == MOTECH_OK && i < count; ++i) {
        const char *name = Com_JsonGetString(Com_JsonAt(named, i), nullptr);
        if (!name || !motech_pack_name_valid(name)) return MOTECH_ERR_FORMAT;
        for (size_t j = 0; j < i; ++j)
            if (strcmp(level->sections[j].name, name) == 0) status = MOTECH_ERR_FORMAT;
        if (status == MOTECH_OK) status = read_section(vfs, directory, name, &level->sections[i]);
        if (status == MOTECH_OK) level->section_count = i + 1;
    }
    return status;
}

/**
 * Reads and checks level.json, then every section it names.
 * @param vfs The mounted VFS.
 * @param directory The level directory such as levels/0003.
 * @param id The level identifier the json must carry.
 * @param level Receives the sections.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int read_sections(MoTechVfs *vfs, const char *directory, uint32_t id, Pack_Level *level)
{
    char path[LEVEL_PATH_BYTES];
    if (snprintf(path, sizeof path, "%s/level.json", directory) >= (int)sizeof path) return MOTECH_ERR_INVALID;
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status == MOTECH_ERR_NOT_FOUND) (void)fprintf(stderr, "pack: %s is not in the pack\n", path);
    if (status != MOTECH_OK) return status;
    Com_Json *doc = size <= LEVEL_JSON_LIMIT ? Com_JsonParse(bytes, size) : nullptr;
    motech_vfs_free(bytes);
    char geometry[LEVEL_PATH_BYTES];
    if (snprintf(geometry, sizeof geometry, "%s/level.glb", directory) >= (int)sizeof geometry) {
        Com_JsonFree(doc);
        return MOTECH_ERR_INVALID;
    }
    if (!document_ok(doc, id, geometry)) {
        Com_JsonFree(doc);
        return MOTECH_ERR_FORMAT;
    }
    if (Com_JsonMember(doc, "geometry")) status = Pack_ModelLoadPath(vfs, geometry, &level->geometry);
    if (status == MOTECH_OK) status = read_named(vfs, directory, Com_JsonMember(doc, "sections"), level);
    Com_JsonFree(doc);
    return status;
}

int Pack_LevelOpen(MoTechVfs *vfs, uint32_t id, Pack_Level *out)
{
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Level){0};
    if (!vfs) return MOTECH_ERR_INVALID;
    char directory[LEVEL_PATH_BYTES];
    if (snprintf(directory, sizeof directory, "levels/%04" PRIu32, id) >= (int)sizeof directory)
        return MOTECH_ERR_INVALID;
    Pack_Level level = {.id = id};
    const int status = read_sections(vfs, directory, id, &level);
    if (status != MOTECH_OK) {
        Pack_LevelClose(&level);
        return status;
    }
    *out = level;
    return MOTECH_OK;
}

void Pack_LevelClose(Pack_Level *level)
{
    if (!level) return;
    Pack_ModelFree(&level->geometry);
    for (size_t i = 0; i < level->section_count; ++i) free(level->sections[i].bytes);
    free(level->sections);
    *level = (Pack_Level){0};
}

const Pack_Model *Pack_LevelGeometry(const Pack_Level *level)
{
    return level && level->geometry.part_count ? &level->geometry : nullptr;
}

int Pack_LevelSection(const Pack_Level *level, const char *name, const uint8_t **bytes, size_t *size)
{
    const bool asked = level && name;
    const bool answered = bytes && size;
    if (!asked || !answered) return MOTECH_ERR_INVALID;
    for (size_t i = 0; i < level->section_count; ++i) {
        if (strcmp(level->sections[i].name, name) != 0) continue;
        *bytes = level->sections[i].bytes;
        *size = level->sections[i].size;
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}
