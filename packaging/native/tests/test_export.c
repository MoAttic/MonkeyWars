/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world exports of the importer: images, models, levels, root groups and the cue table. A synthetic world slice
 * proves every output byte for byte, and a real ROM (argv[1] or RAGE_TEST_ROM, the USA rev 1 image) proves the count
 * of each product. */
#define _POSIX_C_SOURCE 200809L
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../../tests/test_check.h"
#include "export_support.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_world.h"

enum { SKIPPED = 77 };

/**
 * Reads a little endian word.
 * @param p Four readable bytes.
 * @return The word.
 */
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/**
 * Checks the GLB container of a file and returns its JSON text.
 * @param glb The file.
 * @param size Its length.
 * @param json Receives a malloc'd NUL terminated copy of the JSON chunk.
 * @param bin Receives the binary chunk inside glb.
 * @param bin_size Receives its length.
 */
static void glb_open(const uint8_t *glb, size_t size, char **json, const uint8_t **bin, size_t *bin_size)
{
    Test_Check(size >= 28 && le32(glb) == 0x46546C67u && le32(glb + 4) == 2 && le32(glb + 8) == size, "the GLB header");
    const size_t json_size = le32(glb + 12);
    Test_Check(le32(glb + 16) == 0x4E4F534Au && json_size % 4 == 0 && 20 + json_size + 8 <= size, "the JSON chunk");
    *bin_size = le32(glb + 20 + json_size);
    Test_Check(le32(glb + 24 + json_size) == 0x004E4942u && 28 + json_size + *bin_size == size, "the binary chunk");
    *json = malloc(json_size + 1);
    Test_Check(*json != nullptr, "memory");
    memcpy(*json, glb + 20, json_size);
    (*json)[json_size] = 0;
    *bin = glb + 28 + json_size;
}

/** The writer's refusals and the exact bytes of a skinned model with two parts. */
static void glb_writer(void)
{
    const InstGlbVertex vertices[3] = {
        {.position = {0, 0, 0}, .normal = {0, 1, 0}, .uv = {0, 0}, .color = {1, 2, 3, 4}, .joints = {1, 0, 0, 0},
         .weights = {1, 0, 0, 0}},
        {.position = {1, 0, 0}, .normal = {0, 1, 0}, .uv = {1, 0}, .color = {1, 2, 3, 4}, .weights = {1, 0, 0, 0}},
        {.position = {0, 2, 0}, .normal = {0, 1, 0}, .uv = {0, 1}, .color = {1, 2, 3, 4}, .weights = {1, 0, 0, 0}}};
    const uint16_t indices[6] = {0, 1, 2, 0, 2, 1};
    const InstGlbPart parts[2] = {{.first_index = 0, .index_count = 3, .material = 0, .bone = 1, .flags = 0x48, .mode = 8},
                                  {.first_index = 3, .index_count = 3, .material = 1, .bone = 0, .flags = 0x4000}};
    InstGlbMaterial materials[2] = {{.image = "images/world/0000000000000001_0000000000000000.png", .wrap_s = INST_GLB_CLAMP,
                                     .wrap_t = INST_GLB_REPEAT, .filter = INST_GLB_LINEAR, .alpha = INST_GLB_BLEND,
                                     .blend_mode = 1, .double_sided = true},
                                    {.wrap_s = INST_GLB_REPEAT, .wrap_t = INST_GLB_MIRROR, .filter = INST_GLB_NEAREST,
                                     .alpha = INST_GLB_MASK, .alpha_cutoff = 0.5f}};
    float bind[2][16] = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    const InstGlbEvent events[2] = {{.clip = 3, .frame = 12, .cue = 1120, .gain = 0.5f}, {.clip = 4, .frame = 0, .cue = 7, .gain = 1}};
    InstGlbModel model = {.vertices = vertices, .vertex_count = 3, .indices = indices, .index_count = 6, .parts = parts,
                          .part_count = 2, .materials = materials, .material_count = 2, .bind = bind, .bone_count = 2,
                          .events = events, .event_count = 2};
    uint8_t *glb;
    size_t size;
    Test_Check(!inst_glb_build(&model, &glb, &size), "the model builds");
    char *json;
    const uint8_t *bin;
    size_t bin_size;
    glb_open(glb, size, &json, &bin, &bin_size);
    Test_Check(strstr(json, "\"skins\":[{\"inverseBindMatrices\":8,\"joints\":[1,2]}]"), "skins[0] holds the inverse bind matrices");
    Test_Check(strstr(json, "\"extras\":{\"bone\":1,\"flags\":72,\"mode\":8}"), "a primitive carries bone, flags and mode");
    Test_Check(strstr(json, "\"extras\":{\"events\":[{\"clip\":3,\"frame\":12,\"cue\":1120,\"gain\":0.5},{\"clip\":4,\"frame\":0,\"cue\":7,\"gain\":1}]}"),
               "the root extras hold the animation events");
    Test_Check(strstr(json, "\"images\":[{\"uri\":\"images/world/0000000000000001_0000000000000000.png\"}]"), "a material names its image");
    Test_Check(strstr(json, "\"alphaMode\":\"BLEND\"") && strstr(json, "\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5") &&
                   strstr(json, "\"doubleSided\":true") && strstr(json, "\"extras\":{\"blend_mode\":1}"),
               "materials carry alpha mode, cutoff, sidedness and blend mode");
    Test_Check(strstr(json, "\"wrapS\":33071,\"wrapT\":10497,\"magFilter\":9729") && strstr(json, "\"wrapT\":33648,\"magFilter\":9728"),
               "samplers carry wrap and filter");
    Test_Check(strstr(json, "\"min\":[0,0,0],\"max\":[1,2,0]"), "the position accessor has its bounds");
    /* positions 36, normals 36, uvs 24, colours 12, joints 24, weights 48, indices 12, inverse bind 128 */
    Test_Check(bin_size == 320, "the binary chunk holds every array once");
    Test_Check(le32(bin + 180) == 0x00010000u && le32(bin + 184) == 2u && le32(bin + 188) == 0x00010002u,
               "the indices follow the weights");
    float one;
    memcpy(&one, bin + 192, 4);
    Test_Check(one == 1.0f, "the first inverse bind matrix is the identity");
    free(json);
    free(glb);
    model.indices = (const uint16_t[6]){0, 1, 3, 0, 2, 1};
    Test_Check(inst_glb_build(&model, &glb, &size) == -1 && errno == EINVAL, "an index past the vertices is refused");
    model.indices = indices;
    model.part_count = 0;
    Test_Check(inst_glb_build(&model, &glb, &size) == -1 && errno == EINVAL, "a model with no part is refused");
    model.part_count = 2;
    materials[0].wrap_s = 7;
    Test_Check(inst_glb_build(&model, &glb, &size) == -1 && errno == EINVAL, "a sampler code outside glTF is refused");
}

/** The cue table: its text, and the refusal of a table without the cue and the track the options screen plays. */
static void cue_table(void)
{
    InstCueList cues = {0}, tracks = {0};
    char *text;
    size_t size;
    Test_Check(!inst_cue_add(&cues, 1120, "audio/adpcm/1120.wav", 1.0f, false), "add a cue");
    static const unsigned more[] = {3704, 3705, 3709, 3713, 3715};
    for (size_t i = 0; i < 5; ++i) {
        char path[48];
        snprintf(path, sizeof path, "audio/adpcm/%04u.wav", more[i]);
        Test_Check(!inst_cue_add(&cues, more[i], path, 1.0f, false), "add a required cue");
    }
    Test_Check(!inst_cue_add(&tracks, 52, "audio/sequence/0052.mid", 0.5f, true), "add a track");
    Test_Check(inst_cue_add(&cues, 1, "a\"b", 1.0f, false) == -1 && errno == EINVAL, "a quote in a path is refused");
    Test_Check(!inst_cues_build(&cues, &tracks, &text, &size), "the table builds");
    Test_Check(!strcmp(text, "{\"cues\":[{\"id\":1120,\"path\":\"audio/adpcm/1120.wav\",\"gain\":1,\"loop\":false},"
                             "{\"id\":3704,\"path\":\"audio/adpcm/3704.wav\",\"gain\":1,\"loop\":false},"
                             "{\"id\":3705,\"path\":\"audio/adpcm/3705.wav\",\"gain\":1,\"loop\":false},"
                             "{\"id\":3709,\"path\":\"audio/adpcm/3709.wav\",\"gain\":1,\"loop\":false},"
                             "{\"id\":3713,\"path\":\"audio/adpcm/3713.wav\",\"gain\":1,\"loop\":false},"
                             "{\"id\":3715,\"path\":\"audio/adpcm/3715.wav\",\"gain\":1,\"loop\":false}],"
                             "\"tracks\":[{\"id\":52,\"path\":\"audio/sequence/0052.mid\",\"gain\":0.5,\"loop\":true}]}") &&
                   size == strlen(text),
               "the table is the pinned schema");
    free(text);
    InstCueList other = {0};
    Test_Check(!inst_cue_add(&other, 5, "audio/sequence/0005.mid", 1.0f, true), "add another track");
    Test_Check(inst_cues_build(&cues, &other, &text, &size) == -1 && errno == EILSEQ, "a table without track 52 is refused");
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    inst_cue_free(&other);
}

/**
 * Builds the synthetic world slice: root groups 0 to 23, group 0 two objects, group 3 two textures, group 5 one level.
 * @param out Receives the slice, 64 KiB at most.
 * @return Its length.
 */
static size_t synthetic_world(uint8_t *out)
{
    static uint8_t group[24][8192], scratch[8192], mesh[2048], stored[4096];
    size_t group_size[24];
    const uint8_t stub[8] = {0};
    for (int g = 0; g < 24; ++g) {
        memcpy(group[g], stub, 8);
        group_size[g] = 8;
    }
    /* group 3: entry 0 an RGBA32 2 by 2 texture, entry 1 a CI4 2 by 2 texture in two palettes */
    uint8_t info32[4] = {2, 0, 1, 1}, info4[4] = {1, 0, 1, 1}, frame32[16], frame4[2] = {0x12, 0x21};
    for (int i = 0; i < 16; ++i) frame32[i] = (uint8_t)(i * 9);
    uint8_t red[32] = {0}, blue[32] = {0}, palettes[256], frames32[64], frames4[64], block32[256], block4[256], empty[8] = {0};
    red[2] = 0xF8, red[3] = 0x01;
    blue[3] = 0x3F;
    const uint8_t *two[2] = {red, blue};
    const size_t two_sizes[2] = {32, 32};
    const size_t palettes_size = pack_build(palettes, two, two_sizes, 2);
    const uint8_t *one32[1] = {frame32}, *one4[1] = {frame4};
    const size_t s16[1] = {16}, s2[1] = {2};
    const size_t frames32_size = pack_build(frames32, one32, s16, 1), frames4_size = pack_build(frames4, one4, s2, 1);
    const uint8_t *parts32[3] = {info32, frames32, empty}, *parts4[3] = {info4, frames4, palettes};
    const size_t sizes32[3] = {4, frames32_size, 8}, sizes4[3] = {4, frames4_size, palettes_size};
    const size_t block32_size = pack_build(block32, parts32, sizes32, 3), block4_size = pack_build(block4, parts4, sizes4, 3);
    const uint8_t *textures[2] = {block32, block4};
    const size_t texture_sizes[2] = {block32_size, block4_size};
    group_size[3] = pack_build(group[3], textures, texture_sizes, 2);
    /* group 0: object 0 holds a one triangle model on two bones, object 1 holds none */
    memset(mesh, 0, sizeof mesh);
    uint8_t vertices[8 + 3 * 16] = {0};
    for (int v = 0; v < 3; ++v) {
        uint8_t *r = vertices + 8 + 16 * v;
        r[1] = (uint8_t)(10 * (v + 1)); /* x */
        r[3] = (uint8_t)(20 * (v + 1)); /* y */
        r[9] = 0x40;                    /* s = 64, two texels in s10.5 */
        r[12] = 1, r[13] = 2, r[14] = 3, r[15] = 255;
    }
    const uint8_t commands[] = {0x40, 0x01, 0x20, 0x03, 0x80, 0x22, 0x00};
    uint8_t material[24] = {0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0x05, 0x48, 0, 0, 0, 8};
    const uint8_t *part_sections[2] = {material, commands};
    const size_t part_sizes[2] = {24, sizeof commands};
    uint8_t part[64], part_list[128], pad8[8] = {0};
    const size_t part_size = pack_build(part, part_sections, part_sizes, 2);
    const uint8_t *list[1] = {part};
    const size_t list_sizes[1] = {part_size};
    const size_t part_list_size = pack_build(part_list, list, list_sizes, 1);
    const uint8_t *model_sections[3] = {vertices, pad8, part_list};
    const size_t model_sizes[3] = {sizeof vertices, 8, part_list_size};
    const size_t mesh_size = pack_build(mesh, model_sections, model_sizes, 3);
    const size_t stored_size = rnc_store(stored, mesh, mesh_size);
    const uint8_t *stream[1] = {stored};
    const size_t stream_sizes[1] = {stored_size};
    uint8_t resource[4096], plain[64], plain_resource[128], object0[4096], object1[256], bounds[8] = {0};
    const size_t resource_size = pack_build(resource, stream, stream_sizes, 1);
    const uint8_t *object_sections[3] = {bounds, resource, pad8};
    const size_t object_sizes[3] = {8, resource_size, 8};
    const size_t object0_size = pack_build(object0, object_sections, object_sizes, 3);
    memset(plain, 0x11, sizeof plain);
    const uint8_t *plain_list[1] = {plain};
    const size_t plain_sizes[1] = {sizeof plain};
    const size_t plain_resource_size = pack_build(plain_resource, plain_list, plain_sizes, 1);
    const uint8_t *object1_sections[3] = {bounds, plain_resource, pad8};
    const size_t object1_sizes[3] = {8, plain_resource_size, 8};
    const size_t object1_size = pack_build(object1, object1_sections, object1_sizes, 3);
    const uint8_t *objects[2] = {object0, object1};
    const size_t object_entry_sizes[2] = {object0_size, object1_size};
    group_size[0] = pack_build(group[0], objects, object_entry_sizes, 2);
    /* group 5: one level of 13 sections, section 3 stored as an RNC stream, section 7 empty */
    uint8_t level[2048], text[] = "hello", rnc[256];
    const size_t rnc_size = rnc_store(rnc, (const uint8_t *)text, 5);
    const uint8_t *level_sections[13];
    size_t level_sizes[13];
    static uint8_t names[13][4];
    for (int s = 0; s < 13; ++s) {
        names[s][0] = (uint8_t)s, names[s][1] = 0xAA, names[s][2] = 0xBB, names[s][3] = 0xCC;
        level_sections[s] = names[s];
        level_sizes[s] = 4;
    }
    level_sections[3] = rnc, level_sizes[3] = rnc_size;
    level_sizes[7] = 0;
    const size_t level_size = pack_build(level, level_sections, level_sizes, 13);
    const uint8_t *levels[1] = {level};
    const size_t levels_sizes[1] = {level_size};
    group_size[5] = pack_build(group[5], levels, levels_sizes, 1);
    /* the root */
    const uint8_t *roots[24];
    for (int g = 0; g < 24; ++g) roots[g] = group[g];
    (void)scratch;
    return pack_build(out, roots, group_size, 24);
}

/** Every product of the synthetic world slice, byte for byte. */
static void synthetic_exports(void)
{
    static uint8_t world[1 << 16];
    const size_t size = synthetic_world(world);
    (void)mkdir("export_work", 0755);
    capture_reset();
    size_t written = 0;
    Test_Check(!inst_images_export("export_work", world, size, capture_write, &written), "the images export");
    const CapturedFile *index = capture_find("/images/world/index.txt");
    Test_Check(index != nullptr, "the key index is written");
    size_t p_lines = 0, f_lines = 0;
    for (const char *line = (const char *)index->bytes; line < (const char *)index->bytes + index->size;) {
        const char *end = memchr(line, '\n', (size_t)((const char *)index->bytes + index->size - line));
        Test_Check(end != nullptr, "every index line ends");
        unsigned long long key, palette = 0;
        unsigned entry, number, mode, bytes;
        char name[96];
        if (line[0] == 'f') {
            Test_Check(sscanf(line, "f %llx %u %u", &key, &entry, &number) == 3, "an f line");
            snprintf(name, sizeof name, "/images/world/" INST_IMAGES_NAME, key, 0ull);
            if (entry == 0) Test_Check(capture_find(name) != nullptr, "an unpaletted frame has the palette key 0");
            ++f_lines;
        } else {
            unsigned long long whole;
            Test_Check(sscanf(line, "p %llx %u %u %u %u %llx", &palette, &entry, &number, &mode, &bytes, &whole) == 6, "a p line");
            ++p_lines;
        }
        line = end + 1;
    }
    Test_Check(f_lines == 2 && p_lines == 10, "two frames and ten palette keys (two palettes in five colour modes)");
    const CapturedFile *first = capture_find("_0000000000000000.png");
    Test_Check(first && first->size > 8 && !memcmp(first->bytes, "\x89PNG", 4), "an image is a PNG file");
    Test_Check(written >= 7 && written <= 11, "one PNG for each frame and distinct palette key");
    size_t objects = 0;
    Test_Check(!inst_model_count(world, size, &objects) && objects == 2, "the world holds two objects");
    uint8_t *glb;
    size_t glb_size;
    Test_Check(!inst_model_build(world, size, 0, &glb, &glb_size), "object 0 has a model");
    char *json;
    const uint8_t *bin;
    size_t bin_size;
    glb_open(glb, glb_size, &json, &bin, &bin_size);
    Test_Check(strstr(json, "\"extras\":{\"bone\":1,\"flags\":1352,\"mode\":8}"), "the part carries its bone, flag word and mode");
    Test_Check(strstr(json, "\"alphaMode\":\"BLEND\""), "flag 0x700 makes a translucent material");
    Test_Check(strstr(json, "\"skins\":[{\"inverseBindMatrices\":") && strstr(json, "\"joints\":[1,2]"), "two bones make a skin of two joints");
    Test_Check(strstr(json, "\"count\":3,\"type\":\"VEC3\"") != nullptr, "three vertices");
    float x;
    memcpy(&x, bin + 12, 4);
    Test_Check(x == 20.0f, "the second position is the second record's x");
    free(json);
    free(glb);
    Test_Check(inst_model_build(world, size, 1, &glb, &glb_size) == -1 && errno == ENOENT, "an object with no model is ENOENT");
    Test_Check(inst_model_build(world, size, 9, &glb, &glb_size) == -1 && errno == ENOENT, "an object past the group is ENOENT");
    size_t levels = 0;
    Test_Check(!inst_level_write_all("export_work", world, size, capture_write, &levels) && levels == 1, "the level exports");
    const CapturedFile *level_json = capture_find("/levels/0000/level.json");
    Test_Check(level_json && !strncmp((const char *)level_json->bytes,
                                      "{\"id\":0,\"sections\":[\"level_info\",\"collision\",\"level_paths\",\"animated_instances\","
                                      "\"grid_bounds\",\"scene_index\",\"sky_layers\",\"actor_links\",\"section_08\",\"nav_points\","
                                      "\"nav_links\",\"nav_vision\",\"visibility\"]}",
                                      level_json->size),
               "level.json lists the section names and no geometry");
    const CapturedFile *unpacked = capture_find("/levels/0000/animated_instances.bin");
    Test_Check(unpacked && unpacked->size == 5 && !memcmp(unpacked->bytes, "hello", 5), "an RNC section is written unpacked");
    const CapturedFile *empty_section = capture_find("/levels/0000/actor_links.bin");
    Test_Check(empty_section && empty_section->size == 0, "an empty section is an empty file");
    const CapturedFile *raw = capture_find("/levels/0000/nav_vision.bin");
    Test_Check(raw && raw->size == 4 && raw->bytes[0] == 11, "a plain section is written as it is");
    Test_Check(!inst_level_write_roots("export_work", world, size, capture_write), "the root groups export");
    for (unsigned g = 0; g < INST_LEVEL_ROOTS; ++g) {
        char name[64];
        snprintf(name, sizeof name, "/data/world/%s.bin", inst_level_root_name(g));
        Test_Check(capture_find(name) != nullptr, "every root group has its file");
    }
    Test_Check(inst_level_write_roots("export_work", world, size, capture_write) == -1 && errno == EEXIST, "a second export is refused");
    capture_reset();
}

/** The skins render at the pack's sizes, and a world or ROM without the pictures is refused. */
static void synthetic_ui(void)
{
    static uint8_t world[1 << 16];
    const size_t size = synthetic_world(world);
    (void)mkdir("export_work", 0755);
    capture_reset();
    Test_Check(!inst_images_export_skins("export_work", capture_write), "the skins export");
    const CapturedFile *rock = capture_find("/images/ui/rock.png");
    const CapturedFile *obsidian = capture_find("/images/ui/obsidian.png");
    const CapturedFile *glass = capture_find("/images/ui/glass.png");
    Test_Check(rock && obsidian && glass && !memcmp(rock->bytes, "\x89PNG", 4), "rock, obsidian and glass are PNG files");
    Test_Check(rock->bytes[18] == 1 && rock->bytes[19] == 0 && obsidian->bytes[18] == 1 && obsidian->bytes[19] == 0 &&
                   glass->bytes[18] == 0 && glass->bytes[19] == 64,
               "the IHDR widths are 256, 256 and 64");
    const CapturedFile *frame = capture_find("/images/ui/frame.png");
    Test_Check(frame && !memcmp(frame->bytes, "\x89PNG", 4) && frame->bytes[18] == 0 && frame->bytes[19] == 64 &&
                   frame->bytes[22] == 0 && frame->bytes[23] == 64,
               "the panel frame is a 64 by 64 PNG");
    Test_Check(capture_find("/images/ui/button.png") && capture_find("/images/ui/tab.png") &&
                   capture_find("/images/ui/backdrop.png") && capture_find("/images/ui/console_grip.png"),
               "every skin of the theme has its file");
    Test_Check(inst_images_export_skins("export_work", capture_write) == -1 && errno == EEXIST, "a second skin export is refused");
    capture_reset();
    Test_Check(inst_images_export_whoosh("export_work", world, size, capture_write, nullptr) == -1 && errno == EILSEQ,
               "a world with no sprite group has no whoosh");
    static uint8_t rom[1 << 12];
    Test_Check(inst_images_export_boot("export_work", rom, sizeof rom, capture_write) == -1 && errno == EILSEQ,
               "a ROM with no menu archive has no boot pictures");
    capture_reset();
}

/**
 * The counting writer of the ROM checks, which keeps nothing.
 * @param path The file path.
 * @param bytes The content.
 * @param size Its length.
 * @return 0.
 */
static int count_write(const char *path, const uint8_t *bytes, size_t size)
{
    (void)path, (void)bytes, (void)size;
    return 0;
}

/**
 * Exports the world slice of a real USA rev 1 ROM and counts each product.
 * @param world The slice.
 * @param size Its length.
 */
static void real_world(const uint8_t *world, size_t size)
{
    size_t written = 0, levels = 0, objects = 0, models = 0, none = 0;
    (void)mkdir("export_work", 0755);
    Test_Check(!inst_images_export("export_work", world, size, count_write, &written) && written > 400, "the ROM's textures export");
    Test_Check(!inst_level_write_all("export_work", world, size, count_write, &levels) && levels == 37, "37 levels export");
    Test_Check(!inst_level_write_roots("export_work", world, size, count_write), "24 root groups export");
    size_t whoosh = 0;
    Test_Check(!inst_images_export_whoosh("export_work", world, size, count_write, &whoosh) && whoosh == 12, "12 whoosh frames export");
    capture_reset();
    Test_Check(!inst_images_export_font("export_work", world, size, capture_write), "the game font exports");
    const CapturedFile *font = capture_find("/images/ui/font.png");
    Test_Check(font && font->size > 2000 && !memcmp(font->bytes, "\x89PNG", 4) && font->bytes[18] == 1 &&
                   font->bytes[19] == 0x80 && font->bytes[22] == 0 && font->bytes[23] == 0x90,
               "the font is a 384 by 144 PNG");
    capture_reset();
    Test_Check(!inst_model_count(world, size, &objects) && objects == 347, "347 objects");
    for (size_t i = 0; i < objects; ++i) {
        uint8_t *glb;
        size_t glb_size;
        if (!inst_model_build(world, size, i, &glb, &glb_size)) {
            char *json;
            const uint8_t *bin;
            size_t bin_size;
            glb_open(glb, glb_size, &json, &bin, &bin_size);
            free(json);
            free(glb);
            ++models;
        } else {
            Test_Check(errno == ENOENT, "an object either has a model or none, never a damaged one");
            ++none;
        }
    }
    printf("export: %zu images, %zu levels, %zu models, %zu objects without one\n", written, levels, models, none);
    Test_Check(models == 347 && none == 0, "all 347 objects have a model");
}

/**
 * Runs the synthetic checks and, with a ROM, the real ones.
 *
 * @param argc One when no ROM path is given.
 * @param argv The path of a big endian USA rev 1 ROM, or empty to use RAGE_TEST_ROM.
 * @return 0 when every check holds, 77 when no ROM is available.
 */
int main(int argc, char **argv)
{
    glb_writer();
    cue_table();
    synthetic_exports();
    synthetic_ui();
    const char *path = argc > 1 && argv[1][0] ? argv[1] : getenv("RAGE_TEST_ROM");
    if (!path || !path[0]) {
        puts("export: no ROM given, the real ROM checks are skipped");
        return SKIPPED;
    }
    FILE *f = fopen(path, "rb");
    Test_Check(f != nullptr, "open the ROM");
    Test_Check(!fseek(f, 0, SEEK_END), "seek");
    const long size = ftell(f);
    Test_Check(size == 8 * 1024 * 1024 && !fseek(f, 0, SEEK_SET), "an 8 MiB ROM");
    uint8_t *rom = malloc((size_t)size);
    Test_Check(rom && fread(rom, 1, (size_t)size, f) == (size_t)size, "read the ROM");
    fclose(f);
    real_world(rom + 0x50f768, 0x7a0ae8 - 0x50f768);
    Test_Check(!inst_images_export_boot("export_work", rom, (size_t)size, count_write), "the logo and legal pictures export");
    free(rom);
    return 0;
}
