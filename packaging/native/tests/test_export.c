/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world exports of the importer: images, models, levels, root groups and the cue table. A synthetic world slice
 * proves every output byte for byte, the layout tables are checked, and a real ROM (argv[1] or RAGE_TEST_ROM, the USA
 * rev 1 image) proves the count of each product. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../../tests/test_check.h"
#include "code/assets/anim_clip.h"
#include "export_support.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_glb.h"
#include "packaging/native/inst_cursor.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_world.h"
#include "mwui_theme.h"
#include "skin_pixels.h"

enum { SKIPPED = 77, GROUP_MAX = 16384, BUFFER = 8192 };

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
    char images[2][INST_GLB_IMAGE_BYTES] = {"textures/world/0000000000000001_0000000000000000.png",
                                            "textures/world/0000000000000002_0000000000000000.png"};
    InstGlbMaterial materials[2] = {{.images = images, .image_count = 2, .frame_ticks = 3, .wrap_s = INST_GLB_CLAMP,
                                     .wrap_t = INST_GLB_REPEAT, .filter = INST_GLB_LINEAR, .alpha = INST_GLB_BLEND,
                                     .blend_mode = 1, .double_sided = true, .prim = {255, 40, 20, 178},
                                     .env = {60, 0, 0, 127}},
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
    Test_Check(strstr(json, "\"images\":[{\"uri\":\"textures/world/0000000000000001_0000000000000000.png\"}]"), "a material names its first image");
    Test_Check(strstr(json, "\"extras\":{\"blend_mode\":1,\"prim\":[255,40,20,178],\"env\":[60,0,0,127],"
                            "\"frame_ticks\":3,\"variations\":["
                            "\"textures/world/0000000000000001_0000000000000000.png\","
                            "\"textures/world/0000000000000002_0000000000000000.png\"]}"),
               "a textured material lists the image of every variation");
    Test_Check(strstr(json, "\"alphaMode\":\"BLEND\"") && strstr(json, "\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5") &&
                   strstr(json, "\"doubleSided\":true") && strstr(json, "\"extras\":{\"blend_mode\":0,\"prim\":[0,0,0,0],\"env\":[0,0,0,0]}"),
               "materials carry alpha mode, cutoff, sidedness and blend mode");
    Test_Check(strstr(json, "\"wrapS\":33071,\"wrapT\":10497,\"magFilter\":9729") && strstr(json, "\"wrapT\":33648,\"magFilter\":9728"),
               "samplers carry wrap and filter");
    Test_Check(strstr(json, "\"min\":[0,0,0],\"max\":[1,2,0]"), "the position accessor has its bounds");
    /* positions 36, normals 36, uvs 24, colours 12, joints 24, weights 48, indices 12, inverse bind 128, baked light 48 */
    Test_Check(bin_size == 368, "the binary chunk holds every array once");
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
    materials[0].frame_ticks = 0;
    Test_Check(inst_glb_build(&model, &glb, &size) == -1 && errno == EINVAL, "two images with no time are refused");
    materials[0].frame_ticks = 3;
    materials[0].wrap_s = 7;
    Test_Check(inst_glb_build(&model, &glb, &size) == -1 && errno == EINVAL, "a sampler code outside glTF is refused");
}

/**
 * Vertex records: bytes 12 to 14 are a signed normal in every shaded part. The game lights a part with material flag 0x40
 * on the CPU from that normal, so the normal is never drawn as a colour (the rainbow walls of the demo arena). Only a
 * vertex of such a part with record flag 0x80, which the CPU lighting skips, keeps its stored colour.
 */
static void vertex_look(void)
{
    uint8_t color[4];
    float normal[3];
    /* position, record flag word, s, t, then bytes that are 127, -127, 0 as a normal and 0x7F, 0x81, 0x00 as a colour */
    uint8_t lit[16] = {0, 1, 0, 2, 0, 3, 0, 0, 0, 0, 0, 0, 127, 0x81, 0, 0xC0};
    inst_model_vertex_look(lit, 0, color, normal);
    Test_Check(color[0] == 255 && color[1] == 255 && color[2] == 255 && color[3] == 255,
               "an RSP lit vertex is white, and no combiner reads its record alpha");
    Test_Check(normal[0] == 1.0f && normal[1] < -0.99f && normal[2] == 0.0f, "an RSP lit vertex keeps its signed normal");
    /* the RSP lights every vertex of a G_LIGHTING part: the record flag 0x80 changes nothing there */
    uint8_t flagged[16] = {0, 1, 0, 2, 0, 3, 0, 0x80, 0, 0, 0, 0, 127, 0x81, 0, 0xC0};
    inst_model_vertex_look(flagged, 0, color, normal);
    Test_Check(color[0] == 255 && normal[0] == 1.0f && normal[1] < -0.99f,
               "a record flag 0x80 does not keep a colour in an RSP lit part");
    /* the floor of the demo arena: an up normal in a CPU lit part is a white lit vertex, never the colour 0, 127, 0 */
    uint8_t floor[16] = {0, 1, 0, 2, 0, 3, 0, 0, 0, 0, 0, 0, 0, 127, 0, 0xFF};
    inst_model_vertex_look(floor, INST_MODEL_FLAG_CPU_LIT | 0x08u, color, normal);
    Test_Check(color[0] == 255 && color[1] == 255 && color[2] == 255 && color[3] == 0xFF,
               "a CPU lit textured vertex is white, not its normal bytes as a colour");
    Test_Check(normal[0] == 0.0f && normal[1] == 1.0f && normal[2] == 0.0f, "a CPU lit vertex carries its normal");
    inst_model_vertex_look(lit, INST_MODEL_FLAG_CPU_LIT, color, normal);
    Test_Check(color[0] == 255 && color[1] == 255 && color[2] == 255 && normal[0] == 1.0f && normal[1] < -0.99f,
               "a negative normal byte of a CPU lit vertex stays a normal");
    uint8_t kept[16] = {0, 1, 0, 2, 0, 3, 0, 0x80, 0, 0, 0, 0, 0x20, 0x40, 0x80, 0xFF};
    inst_model_vertex_look(kept, INST_MODEL_FLAG_CPU_LIT, color, normal);
    Test_Check(color[0] == 0x20 && color[1] == 0x40 && color[2] == 0x80 && color[3] == 0xFF,
               "a CPU lit vertex with record flag 0x80 keeps its stored colour, unsigned");
    Test_Check(normal[0] == 0.0f && normal[1] == 0.0f && normal[2] == 0.0f, "a kept colour has no normal");
    uint8_t bright[16] = {0, 1, 0, 2, 0, 3, 0x07, 0x80, 0, 0, 0, 0, 0xF0, 0xC8, 0x90, 0xFF};
    inst_model_vertex_look(bright, INST_MODEL_FLAG_CPU_LIT | 0x20u, color, normal);
    Test_Check(color[0] == 0xF0 && color[1] == 0xC8 && color[2] == 0x90 && normal[0] == 0.0f,
               "a kept colour above 127 is not read as a negative normal, whatever the bone byte holds");
    inst_model_vertex_look(lit, INST_MODEL_FLAG_UNSHADED, color, normal);
    Test_Check(color[0] == 255 && color[1] == 255 && color[2] == 255 && normal[0] == 0.0f && normal[1] == 0.0f,
               "an unshaded vertex is white with no normal");
    inst_model_vertex_look(kept, INST_MODEL_FLAG_UNSHADED | INST_MODEL_FLAG_CPU_LIT, color, normal);
    Test_Check(color[0] == 255 && color[1] == 255 && color[2] == 255 && normal[2] == 0.0f,
               "an unshaded vertex is white whatever its bytes hold");
}

/**
 * A voice record gives its own volume and pitch. The importer once read the priority at byte 4 as the volume and dropped
 * the cents, so every sound played at one pitch and at a loudness of its priority.
 */
static void voice_record(void)
{
    /* sound 7, priority 80, flags of falloff 1, no presets, volume -9 steps, -1200 cents, a swing of -30 to 40 */
    uint8_t record[INST_VOICE_RECORD_BYTES] = {0, 7, 0, 0, 80, 0, 0x40, 0, 0xff, 0xff, 0xff, 0xff,
                                               0, 0, 0, (uint8_t)-9, 0xfb, 0x50, 0xff, 0xe2, 0, 40};
    InstCue cue = {0};
    Test_Check(!inst_cue_voice(record, nullptr, 0, nullptr, 0, 127, &cue), "a voice record reads");
    const double level = floor(pow(81.0 / 90.0, 5.0) * 32000.0) / 32767.0;
    Test_Check(fabs((double)cue.gain - level * level) < 1e-4, "the gain is the squared level of byte 15");
    Test_Check(cue.cents == -1200 && cue.swing_base == -30 && cue.swing_reach == 40, "the pitch and its swing are kept");
    Test_Check(cue.falloff == INST_FALLOFF_SQUARE, "the falloff is the top two bits of the flags");
    const float loud = cue.gain;
    record[4] = 10;
    Test_Check(!inst_cue_voice(record, nullptr, 0, nullptr, 0, 127, &cue) && cue.gain == loud && cue.priority == 10,
               "byte 4 is the priority and never changes the volume");
    Test_Check(!inst_cue_voice(record, nullptr, 0, nullptr, 0, 0, &cue) && cue.gain == 0.0f, "a silent sound is silent");
    record[6] = 0x08;
    Test_Check(!inst_cue_voice(record, nullptr, 0, nullptr, 0, 127, &cue) && cue.falloff == INST_FALLOFF_NONE,
               "the flat flag keeps one level everywhere");
    /* the presets: 0 steps of attenuation and 600 cents, floats kept as their upper halfword */
    const uint8_t volume[INST_VOICE_PRESET_BYTES] = {0}, pitch[INST_VOICE_PRESET_BYTES] = {0x44, 0x16};
    record[8] = record[9] = record[10] = record[11] = 0;
    Test_Check(!inst_cue_voice(record, volume, 1, pitch, 1, 127, &cue) && cue.cents == 600 &&
                   fabs((double)cue.gain - pow(32000.0 / 32767.0, 2.0)) < 1e-4,
               "a preset replaces the record's own volume and pitch");
    Test_Check(inst_cue_voice(record, volume, 0, pitch, 1, 127, &cue) == -1 && errno == EILSEQ,
               "a preset that is not there is refused");
    record[8] = record[9] = record[10] = record[11] = 0xff;
    record[15] = 100;
    Test_Check(inst_cue_voice(record, nullptr, 0, nullptr, 0, 127, &cue) == -1, "a volume off the curve is refused");
}

/** A song header gives the volume in percent and the fade time, not a tempo and a volume. */
static void song_header(void)
{
    const uint8_t header[8] = {0, 0, 0, 60, 0x40, 0x20, 0x42, 0};
    InstCue track = {0};
    Test_Check(!inst_cue_song(header, &track) && fabs((double)track.gain - 0.36) < 1e-6 && track.fade_ms == 2500,
               "60 percent is a gain of 0.36 and 0x4020 is 2.5 seconds");
    const uint8_t still[8] = {0, 0, 0, 100, 0, 0, 0, 0};
    Test_Check(!inst_cue_song(still, &track) && track.gain == 1.0f && track.fade_ms == 100, "no fade time is a tenth of a second");
    const uint8_t loud[8] = {0, 0, 0, 101, 0, 0, 0, 0};
    Test_Check(inst_cue_song(loud, &track) == -1, "a volume over 100 percent is refused");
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
    cues.rows[0].loop = true;
    cues.rows[0].loop_start = 16;
    cues.rows[0].loop_end = 4000;
    cues.rows[0].cents = -700;
    cues.rows[0].swing_base = -50;
    cues.rows[0].swing_reach = 50;
    cues.rows[0].falloff = INST_FALLOFF_PLAIN;
    cues.rows[0].release_us = 400000;
    cues.rows[0].priority = 64;
    Test_Check(!inst_cue_add(&tracks, 52, "audio/sequence/0052.mid", 0.5f, true), "add a track");
    tracks.rows[0].fade_ms = 2500;
    Test_Check(inst_cue_add(&cues, 1, "a\"b", 1.0f, false) == -1 && errno == EINVAL, "a quote in a path is refused");
    Test_Check(!inst_cues_build(&cues, &tracks, &text, &size), "the table builds");
#define PLAIN_CUE(id) \
    "{\"id\":" id ",\"path\":\"audio/adpcm/" id ".wav\",\"gain\":1,\"loop\":false,\"loop_start\":0,\"loop_end\":0," \
    "\"cents\":0,\"swing_base\":0,\"swing_reach\":0,\"falloff\":0,\"release_us\":0,\"priority\":0}"
    Test_Check(!strcmp(text, "{\"cues\":[{\"id\":1120,\"path\":\"audio/adpcm/1120.wav\",\"gain\":1,\"loop\":true,"
                             "\"loop_start\":16,\"loop_end\":4000,\"cents\":-700,\"swing_base\":-50,\"swing_reach\":50,"
                             "\"falloff\":2,\"release_us\":400000,\"priority\":64}," PLAIN_CUE("3704") "," PLAIN_CUE("3705") "," PLAIN_CUE("3709") ","
                             PLAIN_CUE("3713") "," PLAIN_CUE("3715") "],"
                             "\"tracks\":[{\"id\":52,\"path\":\"audio/sequence/0052.mid\",\"gain\":0.5,\"loop\":true,"
                             "\"fade_ms\":2500}]}") &&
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

static void slice_word(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(v >> (24U - 8U * i));
}

/** A damaged audio slice is refused: no leak of the sound table, no walk of a key count the slice cannot hold. */
static void hostile_audio_slice(void)
{
    /* the slice's head, a container of one sound at 32, the sample table at 96 and the sound bank at 104 */
    uint8_t audio[256] = {0};
    const uint32_t words[][2] = {{0, 32},    {4, 96},    {8, 96},    {12, 104},  {16, 104},  {32, 2},    {44, 16},
                                 {52, 24},   {68, 40},   {104, 1},   {108, 8},   {112, 5},   {116, 128}, {120, 32},
                                 {124, 40},  {128, 48},  {132, 56},  {148, ~0u}, {152, ~0u}, {244, ~0u}};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i)
        slice_word(audio + words[i][0], words[i][1]);
    audio[51] = audio[57] = audio[87] = 1; /* one bank, one instrument, one sound */
    const InstPackSlice slice = {"audio", 0, sizeof audio};
    const InstPayload payload = {.start = 96, .size = 8, .kind = "adpcm"};
    InstCueList cues = {0}, tracks = {0};
    Test_Check(inst_cues_decode(&slice, audio, &payload, 1, &cues, &tracks) == -1 && errno == EILSEQ,
               "more sound keys than the slice holds are refused");
    inst_cue_free(&cues);
    inst_cue_free(&tracks);
    audio[86] = 0x10; /* 4096 sounds, whose offsets run past the slice */
    audio[87] = 0;
    char *text = nullptr;
    size_t size = 0;
    Test_Check(inst_cues_bank_build(&slice, audio, &payload, 1, &text, &size) == -1 && errno == EILSEQ && !text,
               "a sound table past the slice is refused");
}

/**
 * Gives the size of a named type of a layout.
 * @param layout The layout.
 * @param name The type name.
 * @return The size in bytes, 0 when the layout has no such type.
 */
static size_t named_size(const InstCartLayout *layout, const char *name)
{
    for (uint16_t i = 0; i < layout->type_count; ++i)
        if (!strcmp(layout->types[i].name, name)) return inst_cart_type_size(layout, i);
    return 0;
}

/**
 * Gives the size of a named type in any layout of the world map.
 * @param name The type name.
 * @return The size of its first occurrence, 0 when no layout has the type.
 */
static size_t world_size(const char *name)
{
    for (uint32_t g = 0; g <= INST_CART_ROOT_GROUPS; ++g) {
        const InstCartLayout *layout = g < INST_CART_ROOT_GROUPS ? inst_cart_root_layout(g) : inst_cart_level_layout();
        const size_t size = layout ? named_size(layout, name) : 0;
        if (size) return size;
    }
    return 0;
}

/** Every group has a layout that holds its own rules and a name, and the fixed sizes are the engine's structs. */
static void layout_tables(void)
{
    for (uint32_t g = 0; g < INST_CART_ROOT_GROUPS; ++g) {
        const InstCartLayout *layout = inst_cart_root_layout(g);
        Test_Check(layout != nullptr && inst_level_root_name(g) != nullptr, "every group has a layout and a name");
        const int bad = inst_cart_layout_check(layout);
        Test_Check(!bad, inst_cart_error());
    }
    Test_Check(inst_cart_root_layout(INST_CART_ROOT_GROUPS) == nullptr, "no layout past the 24 groups");
    const InstCartLayout *level = inst_cart_level_layout();
    const int bad = inst_cart_layout_check(level);
    Test_Check(!bad, inst_cart_error());
    Test_Check(inst_cart_level_section_type(8) == INST_CART_RAW && inst_cart_level_section_type(13) == INST_CART_RAW,
               "section 8 and a section past the table are untyped");
    for (uint32_t s = 0; s < INST_CART_LEVEL_SECTIONS; ++s)
        Test_Check(s == 8 || inst_cart_level_section_type(s) < level->type_count, "a level section names a type of the level layout");
    static const struct {
        const char *name;
        size_t size;
    } fixed[] = {{"Vtx", 16}, {"PackedMeshMaterial", 24}, {"CROMNode", 112}, {"CinemaTrackEntry", 76},
                 {"CROMWarpPoint_t", 20}, {"CROMSwoosh_t", 36}, {"CROMSwooshPoint_t", 12}, {"CROMCurve_t", 24},
                 {"CollisionQuery", 28}, {"CROMBLLevelData_t", 22}, {"s_BLLevelData", 42}, {"NavigationPortal", 6},
                 {"CROMDynamicLight_t", 8}, {"CROMLevel_t", 20}, {"CROMParticleEffect_t", 60}, {"VisibilityHeader", 24}};
    for (size_t i = 0; i < sizeof fixed / sizeof fixed[0]; ++i) {
        char what[96];
        snprintf(what, sizeof what, "%s is %zu bytes", fixed[i].name, fixed[i].size);
        Test_Check(world_size(fixed[i].name) == fixed[i].size, what);
    }
}

/** The game reads the definition and the scale of the Sentry Turret from its converted record as the cartridge holds them. */
static void model_scale(void)
{
    enum { DEFINITION = 157, HALF = 0x3F00 }; /* the upper half of 0.5 */
    static const uint8_t turret[72] = {[3] = 2, [7] = 16, [11] = 48, [15] = 72, [40] = 0xFF, 0xFF, 1, 0, 0, DEFINITION, HALF >> 8, 0};
    const InstCartLayout *const models = inst_cart_root_layout(0);
    InstCartTypeId metadata = 0;
    InstCartBuffer native = {0};
    Pack_AnimObjectInfo info = {0};

    while (metadata < models->type_count && strcmp(models->types[metadata].name, "ModelMetadata") != 0) ++metadata;
    Test_Check(metadata < models->type_count, "the model layout has its metadata");
    Test_Check(!inst_cart_convert(models, metadata, turret, sizeof turret, &native, nullptr), inst_cart_error());
    Test_Check(pack_anim_object_info_decode(native.bytes, native.size, PACK_ANIM_ORDER_HOST, &info), "the game takes the record");
    Test_Check(info.count == DEFINITION, "the definition of the turret");
    Test_Check(info.angle == HALF, "the turret has half its model's size, not none");
    inst_cart_buffer_free(&native);
}

/**
 * Builds the metadata of one synthetic bundle: bounds and bindings.
 * @param out Receives the section directory.
 * @return Its length.
 */
static size_t model_metadata(uint8_t *out)
{
    uint8_t bounds[32], bindings[12];
    fill_pattern(bounds, sizeof bounds, 11);
    leaf_build(bindings, 4, 1, 17);
    const uint8_t *sections[2] = {bounds, bindings};
    const size_t sizes[2] = {sizeof bounds, sizeof bindings};
    return pack_build(out, sections, sizes, 2);
}

/**
 * Copies one entry of the first variation list of a GLB's JSON.
 * @param json The JSON text.
 * @param index The entry.
 * @param out Receives the image path.
 * @return 0 on success, -1 when the list ends before the entry.
 */
static int variation_of(const char *json, size_t index, char out[INST_GLB_IMAGE_BYTES])
{
    const char *at = strstr(json, "\"variations\":[");
    const char *end = at ? strchr(at, ']') : nullptr;
    if (!end) return -1;
    at = strchr(at, '[') + 1;
    for (; index; --index) {
        at = memchr(at, ',', (size_t)(end - at));
        if (!at) return -1;
        ++at;
    }
    const char *close = strchr(at + 1, '"');
    if (*at != '"' || !close || close - at > INST_GLB_IMAGE_BYTES) return -1;
    snprintf(out, INST_GLB_IMAGE_BYTES, "%.*s", (int)(close - at - 1), at + 1);
    return 0;
}

/* The material flag word of the part of the synthetic model. */
static uint16_t model_flags = 0x0548;

/**
 * Builds one model frame of the synthetic world: a triangle on two bones.
 * @param out Receives the frame, an uncompressed section directory of six sections.
 * @return Its length.
 */
static size_t model_frame(uint8_t *out)
{
    uint8_t vertices[8 + 3 * 16] = {0};
    put_be32(vertices, 16);
    put_be32(vertices + 4, 3);
    for (int v = 0; v < 3; ++v) {
        uint8_t *r = vertices + 8 + 16 * v;
        r[1] = (uint8_t)(10 * (v + 1)); /* x */
        r[3] = (uint8_t)(20 * (v + 1)); /* y */
        r[9] = 0x40;                    /* s = 64, two texels in s10.5 */
        r[12] = 1, r[13] = 2, r[14] = 3, r[15] = 255;
    }
    const uint8_t commands[] = {0x40, 0x01, 0x20, 0x03, 0x80, 0x22, 0x00};
    const uint8_t material[24] = {0, 0, 0, 1, 0, 0, (uint8_t)(model_flags >> 8), (uint8_t)model_flags, 0, 0, 8, 0};
    const uint8_t *part_sections[2] = {material, commands};
    const size_t part_sizes[2] = {24, sizeof commands};
    uint8_t part[64], meshes[128], parts[28], nodes[120], baked[8 + 3 * 4], tail[8];
    const size_t part_size = pack_build(part, part_sections, part_sizes, 2);
    const uint8_t *mesh_list[1] = {part};
    const size_t mesh_sizes[1] = {part_size};
    const size_t meshes_size = pack_build(meshes, mesh_list, mesh_sizes, 1);
    fill_pattern(parts, sizeof parts, 23);
    put_be32(parts, 0), put_be32(parts + 4, 1);
    fill_pattern(nodes, sizeof nodes, 29);
    put_be32(nodes, 0), put_be32(nodes + 4, 1); /* one node: no more bones than the part's two */
    put_be32(baked, 4), put_be32(baked + 4, 3); /* the baked light: blue, a red that takes green away, none */
    put_be32(baked + 8, 0x0000007Fu), put_be32(baked + 12, 0x0040F000u), put_be32(baked + 16, 0);
    fill_pattern(tail, sizeof tail, 7);
    const uint8_t *sections[6] = {vertices, baked, meshes, parts, tail, nodes};
    const size_t sizes[6] = {sizeof vertices, sizeof baked, meshes_size, sizeof parts, 8, sizeof nodes};
    return pack_build(out, sections, sizes, 6);
}

/**
 * Builds one animation clip of the synthetic world with all seven sections.
 * @param out Receives the clip.
 * @return Its length.
 */
static size_t model_clip(uint8_t *out)
{
    uint8_t angles[12], bones[12], orientations[28], root_header[16], root_tail[4], root[64], events[36], track_header[32];
    uint8_t track_a[8], track_b[8], motion[160], bounds[24];
    fill_pattern(angles, sizeof angles, 31);
    angles[6] = 0, angles[7] = 2; /* the head's halfword at 6 counts two angles */
    leaf_build(bones, 4, 1, 37);
    leaf_build(orientations, 20, 1, 41);
    fill_pattern(root_header, sizeof root_header, 43);
    fill_pattern(root_tail, sizeof root_tail, 47);
    const uint8_t *root_sections[2] = {root_header, root_tail};
    const size_t root_sizes[2] = {sizeof root_header, sizeof root_tail};
    const size_t root_size = pack_build(root, root_sections, root_sizes, 2);
    leaf_build(events, 28, 1, 53);
    events[8 + 2] = 0, events[8 + 3] = 1; /* the tag at offset 2 picks the word record */
    fill_pattern(track_header, sizeof track_header, 59);
    fill_pattern(track_a, sizeof track_a, 61);
    fill_pattern(track_b, sizeof track_b, 67);
    const uint8_t *motion_sections[3] = {track_header, track_a, track_b};
    const size_t motion_sizes[3] = {sizeof track_header, sizeof track_a, sizeof track_b};
    const size_t motion_size = pack_build(motion, motion_sections, motion_sizes, 3);
    fill_pattern(bounds, sizeof bounds, 71);
    const uint8_t *sections[7] = {angles, bones, orientations, root, events, motion, bounds};
    const size_t sizes[7] = {sizeof angles, sizeof bones, sizeof orientations, root_size, sizeof events, motion_size,
                             sizeof bounds};
    return pack_build(out, sections, sizes, 7);
}

/**
 * Builds the model bundles of group 0: bundle 0 holds a one triangle model on two bones and one clip, bundle 1 none.
 * @param out Receives the group.
 * @return Its length.
 */
static size_t group_models(uint8_t *out)
{
    static uint8_t metadata[128], frame[BUFFER], frame_stream[BUFFER], frames[BUFFER], clip[BUFFER], clip_stream[BUFFER],
        clips[BUFFER], bundle0[BUFFER], bundle1[512], none[8], tail[8];
    const size_t metadata_size = model_metadata(metadata);
    const size_t frame_size = model_frame(frame);
    const size_t frame_stream_size = rnc_store(frame_stream, frame, frame_size);
    const uint8_t *frame_list[1] = {frame_stream};
    const size_t frame_sizes[1] = {frame_stream_size};
    const size_t frames_size = pack_build(frames, frame_list, frame_sizes, 1);
    const size_t clip_size = model_clip(clip);
    const size_t clip_stream_size = rnc_store(clip_stream, clip, clip_size);
    const uint8_t *clip_list[1] = {clip_stream};
    const size_t clip_sizes[1] = {clip_stream_size};
    const size_t clips_size = pack_build(clips, clip_list, clip_sizes, 1);
    fill_pattern(tail, sizeof tail, 73);
    const uint8_t *sections0[4] = {metadata, frames, clips, tail};
    const size_t sizes0[4] = {metadata_size, frames_size, clips_size, 8};
    const size_t bundle0_size = pack_build(bundle0, sections0, sizes0, 4);
    const size_t none_size = dir_empty(none);
    const uint8_t *sections1[4] = {metadata, none, none, tail};
    const size_t sizes1[4] = {metadata_size, none_size, none_size, 8};
    const size_t bundle1_size = pack_build(bundle1, sections1, sizes1, 4);
    const uint8_t *bundles[2] = {bundle0, bundle1};
    const size_t bundle_sizes[2] = {bundle0_size, bundle1_size};
    return pack_build(out, bundles, bundle_sizes, 2);
}

/**
 * Builds the texture bundles of group 3: entry 0 an RGBA32 2 by 2 texture, entry 1 a CI4 2 by 2 texture in two
 * palettes, each stored as an RNC stream.
 * @param out Receives the group.
 * @return Its length.
 */
static size_t group_textures(uint8_t *out)
{
    static uint8_t block32[BUFFER], block4[BUFFER], stream32[BUFFER], stream4[BUFFER];
    const uint8_t info32[6] = {2, 0, 1, 1, 0, 0}, info4[6] = {1, 4, 1, 1, 0, 0};
    uint8_t frame32[16], frame4[2] = {0x12, 0x21};
    for (int i = 0; i < 16; ++i) frame32[i] = (uint8_t)(i * 9);
    uint8_t red[32] = {0}, blue[32] = {0}, palettes[256], frames32[64], frames4[64], empty[8];
    red[2] = 0xF8, red[3] = 0x01;
    blue[3] = 0x3F;
    const uint8_t *two[2] = {red, blue};
    const size_t two_sizes[2] = {32, 32};
    const size_t palettes_size = pack_build(palettes, two, two_sizes, 2);
    const uint8_t *one32[1] = {frame32}, *one4[1] = {frame4};
    const size_t s16[1] = {16}, s2[1] = {2};
    const size_t frames32_size = pack_build(frames32, one32, s16, 1), frames4_size = pack_build(frames4, one4, s2, 1);
    const size_t empty_size = dir_empty(empty);
    const uint8_t *parts32[3] = {info32, frames32, empty}, *parts4[3] = {info4, frames4, palettes};
    const size_t sizes32[3] = {6, frames32_size, empty_size}, sizes4[3] = {6, frames4_size, palettes_size};
    const size_t block32_size = pack_build(block32, parts32, sizes32, 3), block4_size = pack_build(block4, parts4, sizes4, 3);
    const uint8_t *textures[2] = {stream32, stream4};
    const size_t texture_sizes[2] = {rnc_store(stream32, block32, block32_size), rnc_store(stream4, block4, block4_size)};
    return pack_build(out, textures, texture_sizes, 2);
}

/**
 * Builds the 13 sections of one level, every packed section an RNC stream.
 * @param out Receives the level.
 * @return Its length.
 */
static size_t level_pack(uint8_t *out)
{
    const InstCartLayout *lv = inst_cart_level_layout();
    static uint8_t raw[13][BUFFER], stream[13][BUFFER];
    const uint8_t *sections[13];
    size_t sizes[13], raw_sizes[13] = {0};
    /* 0 level info, raw */
    fill_pattern(raw[0], 20, 3);
    raw_sizes[0] = 20;
    /* 1 collision: region sets, corners (two), regions, region blocks */
    {
        uint8_t set[64], corner[64], region[64], block[64];
        const uint8_t *list[4] = {set, corner, region, block};
        size_t list_sizes[4];
        list_sizes[0] = planes_build(set, named_size(lv, "CROMRegionSet_t"), 0);
        list_sizes[1] = planes_build(corner, named_size(lv, "CROMCorner_t"), 2);
        list_sizes[2] = planes_build(region, named_size(lv, "CROMRegion_t"), 0);
        list_sizes[3] = planes_build(block, named_size(lv, "CROMRegionBlock_t"), 0);
        raw_sizes[1] = pack_build(raw[1], list, list_sizes, 4);
    }
    /* 2 level paths: an empty directory */
    raw_sizes[2] = dir_empty(raw[2]);
    /* 3 animated instances: planes of two records */
    raw_sizes[3] = planes_build(raw[3], named_size(lv, "CROMObjectInstance_t"), 2);
    /* 4 grid bounds: four float leaves and the bounds leaf */
    {
        uint8_t f0[16], f1[16], f2[16], f3[16], bounds[64];
        const uint8_t *list[5] = {f0, f1, f2, f3, bounds};
        size_t list_sizes[5] = {leaf_build(f0, 4, 1, 79), leaf_build(f1, 4, 1, 83), leaf_build(f2, 4, 1, 89),
                                leaf_build(f3, 4, 1, 97), leaf_build(bounds, named_size(lv, "CROMGridBounds_t"), 1, 101)};
        raw_sizes[4] = pack_build(raw[4], list, list_sizes, 5);
    }
    /* 5 scene index: one model set of five sections */
    {
        static uint8_t set_bytes[BUFFER], set_stream[BUFFER];
        uint8_t eff[64], sta[64], sim[64], rec[128], none[8];
        const uint8_t *list[5] = {eff, sta, sim, rec, none};
        size_t list_sizes[5];
        list_sizes[0] = planes_build(eff, named_size(lv, "CROMEfficientStaticInstance_t"), 0);
        list_sizes[1] = planes_build(sta, named_size(lv, "CROMStaticInstance_t"), 0);
        list_sizes[2] = planes_build(sim, named_size(lv, "CROMSimpleInstance_t"), 0);
        list_sizes[3] = planes_build(rec, named_size(lv, "Record76"), 1);
        list_sizes[4] = dir_empty(none);
        const size_t set_size = pack_build(set_bytes, list, list_sizes, 5);
        const uint8_t *one[1] = {set_stream};
        const size_t one_sizes[1] = {rnc_store(set_stream, set_bytes, set_size)};
        raw_sizes[5] = pack_build(raw[5], one, one_sizes, 1);
    }
    /* 6 sky layers */
    raw_sizes[6] = leaf_build(raw[6], named_size(lv, "CROMSkyLayer_t"), 1, 103);
    /* 7 actor links */
    {
        uint8_t a[16], b[64], c[16], d[64];
        const uint8_t *list[4] = {a, b, c, d};
        size_t list_sizes[4] = {leaf_build(a, 4, 1, 107), leaf_build(b, named_size(lv, "CROMLink_t"), 1, 109),
                                leaf_build(c, 4, 1, 113), leaf_build(d, named_size(lv, "CROMLink_t"), 1, 127)};
        raw_sizes[7] = pack_build(raw[7], list, list_sizes, 4);
    }
    /* 8 name bytes: empty */
    raw_sizes[8] = 0;
    /* 9 nav points, 10 nav links, 11 nav vision */
    raw_sizes[9] = leaf_build(raw[9], named_size(lv, "CROMCornerEnc_t"), 1, 131);
    raw_sizes[10] = leaf_build(raw[10], named_size(lv, "NavigationPortal"), 2, 137);
    raw_sizes[11] = leaf_build(raw[11], 1, 3, 139);
    /* 12 visibility: one header of six words, not packed */
    {
        uint8_t header[24];
        fill_pattern(header, sizeof header, 149);
        const uint8_t *list[1] = {header};
        const size_t list_sizes[1] = {sizeof header};
        raw_sizes[12] = pack_build(raw[12], list, list_sizes, 1);
    }
    for (int s = 0; s < 13; ++s) {
        if (s == 0 || s == 5 || s == 8 || s == 12) {
            sections[s] = raw[s];
            sizes[s] = raw_sizes[s];
        } else {
            sections[s] = stream[s];
            sizes[s] = rnc_store(stream[s], raw[s], raw_sizes[s]);
        }
    }
    return pack_build(out, sections, sizes, 13);
}

/**
 * Builds the cinema index of group 18: the track table and 37 sequences, uncompressed.
 * @param out Receives the group.
 * @return Its length.
 */
static size_t group_cinemas(uint8_t *out)
{
    const InstCartLayout *cn = inst_cart_root_layout(18);
    uint8_t points[32], weights[16], raw[4], part[128], parts[256], block[3][32], sequence[512], table[128];
    const uint8_t *part_list[5] = {points, weights, points, weights, raw};
    size_t part_sizes[5] = {leaf_build(points, 12, 1, 151), leaf_build(weights, 4, 1, 157), 0, 0, 4};
    part_sizes[2] = part_sizes[0], part_sizes[3] = part_sizes[1];
    fill_pattern(raw, sizeof raw, 163);
    const size_t part_size = pack_build(part, part_list, part_sizes, 5);
    const uint8_t *parts_list[1] = {part};
    const size_t parts_sizes[1] = {part_size};
    const size_t parts_total = pack_build(parts, parts_list, parts_sizes, 1);
    size_t block_sizes[3];
    for (int i = 0; i < 3; ++i) block_sizes[i] = leaf_build(block[i], 8, 1, 167 + 2u * (unsigned)i);
    const uint8_t *sequence_list[4] = {parts, block[0], block[1], block[2]};
    const size_t sequence_sizes[4] = {parts_total, block_sizes[0], block_sizes[1], block_sizes[2]};
    const size_t sequence_size = pack_build(sequence, sequence_list, sequence_sizes, 4);
    const size_t table_size = leaf_build(table, named_size(cn, "CinemaTrackEntry"), 1, 173);
    const uint8_t *list[38];
    size_t list_sizes[38];
    list[0] = table, list_sizes[0] = table_size;
    for (int i = 1; i < 38; ++i) list[i] = sequence, list_sizes[i] = sequence_size;
    return pack_build(out, list, list_sizes, 38);
}

/**
 * Builds a record of a named type with a patterned body.
 * @param out Receives the record.
 * @param layout The layout holding the type.
 * @param name The type name.
 * @param seed The pattern seed.
 * @return The record's length.
 */
static size_t record_of(uint8_t *out, const InstCartLayout *layout, const char *name, unsigned seed)
{
    const size_t size = named_size(layout, name);
    Test_Check(size > 0 && size <= 256, name);
    fill_pattern(out, size, seed);
    return size;
}

/**
 * Builds the synthetic world slice: every root group is valid for its layout, every packed group or entry is an
 * RNC stream, group 0 holds two bundles, group 3 two textures, group 5 one level, group 16 one sprite bundle and
 * group 22 one name.
 * @param out Receives the slice, 64 KiB at most.
 * @return Its length.
 */
static size_t synthetic_world(uint8_t *out)
{
    static uint8_t group[24][GROUP_MAX], body[BUFFER];
    size_t group_size[24];
    group_size[0] = group_models(group[0]);
    group_size[3] = group_textures(group[3]);
    {
        static uint8_t level[BUFFER];
        const size_t level_size = level_pack(level);
        const uint8_t *levels[1] = {level};
        group_size[5] = pack_build(group[5], levels, &level_size, 1);
    }
    group_size[18] = group_cinemas(group[18]);
    /* the packed groups: the body is built first, then stored as a stream */
#define PACK_GROUP(g, body_size) group_size[g] = rnc_store(group[g], body, (body_size))
    {
        const InstCartLayout *in = inst_cart_root_layout(1);
        uint8_t statics[256], throwable[256];
        const size_t a = record_of(statics, in, "CIntelligence_t_Static", 179);
        const size_t b = record_of(throwable, in, "CIntelligence_t_Throwable", 181);
        put_be32(statics, 0), put_be32(throwable, 5);
        const uint8_t *list[2] = {statics, throwable};
        const size_t sizes[2] = {a, b};
        PACK_GROUP(1, pack_build(body, list, sizes, 2));
    }
    PACK_GROUP(2, leaf_build(body, 2, 3, 191));
    {
        const InstCartLayout *pe = inst_cart_root_layout(4);
        uint8_t pool[20], words[16], effects[8 + 64];
        fill_pattern(pool, sizeof pool, 193);
        const size_t effect = named_size(pe, "CROMParticleEffect_t");
        Test_Check(effect > 24 && effect <= 64, "the particle effect record fits its buffer");
        const size_t words_size = leaf_build(words, 4, 1, 197);
        const size_t effects_size = leaf_build(effects, effect, 1, 199);
        memset(effects + 8 + 24, 0, effect - 24); /* the nine references: all null but the offset record */
        put_be32(effects + 8 + 28, 8);            /* the second reference points 8 bytes into the pool */
        const uint8_t *list[3] = {pool, words, effects};
        const size_t sizes[3] = {sizeof pool, words_size, effects_size};
        PACK_GROUP(4, pack_build(body, list, sizes, 3));
    }
    {
        uint8_t count[4], bits[1] = {0x5A}, set[32], inner[64], groups[96];
        put_be32(count, 5);
        const uint8_t *set_list[2] = {count, bits};
        const size_t set_sizes[2] = {4, 1};
        const size_t set_size = pack_build(set, set_list, set_sizes, 2);
        const uint8_t *inner_list[1] = {set};
        const size_t inner_size = pack_build(inner, inner_list, &set_size, 1);
        const uint8_t *groups_list[1] = {inner};
        const size_t groups_size = pack_build(groups, groups_list, &inner_size, 1);
        const uint8_t *tree_list[2] = {groups, set};
        const size_t tree_sizes[2] = {groups_size, set_size};
        PACK_GROUP(6, pack_build(body, tree_list, tree_sizes, 2));
        const uint8_t *level_tree[1] = {groups};
        PACK_GROUP(7, pack_build(body, level_tree, &groups_size, 1));
    }
    {
        uint8_t ids[16], points[64];
        const uint8_t *list[2] = {ids, points};
        const size_t sizes[2] = {leaf_build(ids, 4, 2, 211),
                                 leaf_build(points, named_size(inst_cart_root_layout(8), "CROMWarpPoint_t"), 1, 223)};
        PACK_GROUP(8, pack_build(body, list, sizes, 2));
    }
    group_size[9] = dir_empty(group[9]);
    PACK_GROUP(10, leaf_build(body, 2, 0, 227));
    {
        const InstCartLayout *sw = inst_cart_root_layout(11);
        const size_t swoosh_size = named_size(sw, "CROMSwoosh_t") + 2 * named_size(sw, "CROMSwooshPoint_t");
        uint8_t swoosh[256];
        Test_Check(swoosh_size > 0 && swoosh_size <= sizeof swoosh, "the swoosh fits its buffer");
        fill_pattern(swoosh, swoosh_size, 229);
        const uint8_t *list[1] = {swoosh};
        PACK_GROUP(11, pack_build(body, list, &swoosh_size, 1));
    }
    PACK_GROUP(12, leaf_build(body, 8, 2, 233));
    {
        const size_t size = named_size(inst_cart_root_layout(13), "CROMCurve_t");
        const size_t used = leaf_build(body, size, 2, 239);
        put_be32(body + 8, 0);
        put_be32(body + 8 + size, 1);
        PACK_GROUP(13, used);
    }
    PACK_GROUP(14, leaf_build(body, 4, 2, 241));
    PACK_GROUP(15, leaf_build(body, 4, 2, 251));
    {
        static uint8_t sprite[128], sprite_stream[BUFFER];
        fill_pattern(sprite, 72, 3);
        sprite[0] = 0, sprite[1] = 1;                                   /* one entry */
        put_be32(sprite + 8, 16);                                       /* the entry's reference: the grid after the entry */
        sprite[12] = 0;                                                 /* a colour entry */
        sprite[16] = 0, sprite[17] = 1, sprite[18] = 0, sprite[19] = 1; /* a one by one grid */
        put_be32(sprite + 24, 4), put_be32(sprite + 28, 4);             /* a block of 4 by 4 texels, 40 payload bytes */
        const uint8_t *list[1] = {sprite_stream};
        const size_t sizes[1] = {rnc_store(sprite_stream, sprite, 72)};
        group_size[16] = pack_build(group[16], list, sizes, 1);
    }
    PACK_GROUP(17, leaf_build(body, 4, 1, 17));
    PACK_GROUP(19, leaf_build(body, 4, 2, 19));
    memset(group[20], 0, 8); /* a leaf of no records, stored as it is */
    group_size[20] = 8;
    {
        const InstCartLayout *bl = inst_cart_root_layout(21);
        static uint8_t data[512], stream[BUFFER];
        const size_t data_size = named_size(bl, "CROMBLLevelData_t") + 2 * named_size(bl, "s_BLLevelData");
        Test_Check(data_size > 0 && data_size <= sizeof data, "the bloodlust level fits its buffer");
        fill_pattern(data, data_size, 13);
        const uint8_t *list[1] = {stream};
        const size_t sizes[1] = {rnc_store(stream, data, data_size)};
        group_size[21] = pack_build(group[21], list, sizes, 1);
    }
    PACK_GROUP(22, leaf_build(body, 16, 1, 29));
    {
        const InstCartLayout *bw = inst_cart_root_layout(23);
        uint8_t first[64], second[64];
        const size_t size = named_size(bw, "CollisionQuery");
        Test_Check(size > 0 && size <= sizeof first, "the collision query fits its buffer");
        fill_pattern(first, size, 21), fill_pattern(second, size, 25);
        const uint8_t *list[2] = {first, second};
        const size_t sizes[2] = {size, size};
        PACK_GROUP(23, pack_build(body, list, sizes, 2));
    }
#undef PACK_GROUP
    const uint8_t *roots[24];
    for (int g = 0; g < 24; ++g) roots[g] = group[g];
    return pack_build(out, roots, group_size, 24);
}

static const char *stage_root;

/**
 * Makes the folders above a file below the stage folder.
 * @param path The file path, which starts with the stage folder.
 * @return 0 when they exist, -1 with errno set.
 */
static int make_parents(const char *path)
{
    char copy[256];
    if (strlen(path) >= sizeof copy) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(copy, path, strlen(path) + 1);
    for (char *p = copy + strlen(stage_root) + 1; *p; ++p)
        if (*p == '/') {
            *p = 0;
            if (mkdir(copy, 0755) && errno != EEXIST) return -1;
            *p = '/';
        }
    return 0;
}

/**
 * The writer of the staged export: keeps the file in memory and writes it to the stage folder, refusing a path written
 * twice.
 * @param path The file path below the stage folder.
 * @param bytes The content.
 * @param size Its length.
 * @return 0 on success, -1 with errno set.
 */
static int stage_write(const char *path, const uint8_t *bytes, size_t size)
{
    if (capture_write(path, bytes, size) || make_parents(path)) return -1;
    FILE *f = fopen(path, "wbx");
    if (!f) return -1;
    const bool short_write = size && fwrite(bytes, 1, size, f) != size;
    const bool bad_close = fclose(f) != 0;
    return short_write || bad_close ? -1 : 0;
}

/**
 * Checks every exported .bin held by the capture against the layouts: native verify, no RNC, every level file equal to
 * its section of the level pack, a file for every root group.
 * @param levels The number of levels written.
 * @return The number of files checked.
 */
static size_t check_bins(size_t levels)
{
    size_t files = 0;
    const InstCartLayout *lv = inst_cart_level_layout();
    for (uint32_t g = 0; g < INST_CART_ROOT_GROUPS; ++g) {
        const InstCartLayout *layout = inst_cart_root_layout(g);
        const char *name = inst_level_root_name(g);
        char path[96];
        snprintf(path, sizeof path, "/data/world/%s.bin", name);
        const CapturedFile *f = capture_find(path);
        Test_Check(f != nullptr, path);
        InstCartCensus census = {0};
        const int bad = inst_cart_verify(layout, layout->root, f->bytes, f->size, &census);
        Test_Check(!bad, inst_cart_error());
        Test_Check(inst_cart_rnc_magic_count(f->bytes, f->size) == 0, "a root group file holds no RNC stream");
        ++files;
    }
    const CapturedFile *index = capture_find("/data/world/levels_index.bin");
    Test_Check(index && inst_cart_section_count(index->bytes, index->size) == levels, "the level index holds every level");
    for (size_t id = 0; id < levels; ++id) {
        const uint8_t *pack;
        size_t pack_size;
        Test_Check(!inst_cart_section(index->bytes, index->size, (uint32_t)id, &pack, &pack_size), "a level pack of the index");
        Test_Check(inst_cart_section_count(pack, pack_size) == INST_CART_LEVEL_SECTIONS, "a level pack of 13 sections");
        for (uint32_t s = 0; s < INST_CART_LEVEL_SECTIONS; ++s) {
            char path[96];
            snprintf(path, sizeof path, "/levels/%04zu/%s.bin", id, inst_level_section_name(s));
            const CapturedFile *f = capture_find(path);
            Test_Check(f != nullptr, path);
            const uint8_t *section;
            size_t section_size;
            Test_Check(!inst_cart_section(pack, pack_size, s, &section, &section_size), "a section of the level pack");
            Test_Check(f->size == section_size && (!section_size || !memcmp(f->bytes, section, section_size)),
                       "a level file is its section of the level pack");
            Test_Check(inst_cart_rnc_magic_count(f->bytes, f->size) == 0, "a level file holds no RNC stream");
            const InstCartTypeId type = inst_cart_level_section_type(s);
            if (f->size && type != INST_CART_RAW) {
                const int bad = inst_cart_verify(lv, type, f->bytes, f->size, nullptr);
                Test_Check(!bad, inst_cart_error());
            }
            ++files;
        }
    }
    return files;
}

/**
 * Checks a few words of the converted synthetic world that were computed by hand.
 * @param world The converted world.
 */
static void hand_words(const InstCartWorld *world)
{
    const InstCartBuffer *textures = &world->group[3];
    Test_Check(textures->size && le32(textures->bytes) == 2, "the texture directory counts two entries");
    const InstCartBuffer *lights = &world->group[12];
    Test_Check(lights->size == 8 + 8 * 2 && le32(lights->bytes) == 8 && le32(lights->bytes + 4) == 2,
               "the dynamic light leaf has stride 8 and count 2");
    /* rumble labels hold two s16 in each record: each pair is reversed on its own */
    uint8_t cart[8];
    fill_pattern(cart, sizeof cart, 241);
    const uint8_t *labels = world->group[14].bytes;
    Test_Check(world->group[14].size >= 16 && labels[8] == cart[1] && labels[9] == cart[0] && labels[10] == cart[3] &&
                   labels[11] == cart[2],
               "a rumble record is two reversed halfwords, never one reversed word");
    /* the 24 byte material of the first frame of the first bundle */
    const InstCartBuffer *models = &world->group[0];
    const uint8_t *bundle = nullptr, *frames = nullptr, *frame = nullptr, *meshes = nullptr, *mesh = nullptr,
                  *material = nullptr;
    size_t bundle_size = 0, frames_size = 0, frame_size = 0, meshes_size = 0, mesh_size = 0, material_size = 0;
    Test_Check(!inst_cart_section(models->bytes, models->size, 0, &bundle, &bundle_size) &&
                   !inst_cart_section(bundle, bundle_size, 1, &frames, &frames_size) &&
                   !inst_cart_section(frames, frames_size, 0, &frame, &frame_size) &&
                   !inst_cart_section(frame, frame_size, 2, &meshes, &meshes_size) &&
                   !inst_cart_section(meshes, meshes_size, 0, &mesh, &mesh_size) &&
                   !inst_cart_section(mesh, mesh_size, 0, &material, &material_size),
               "the material of the first part is reachable in the native bundle");
    Test_Check(material_size == 24 && material[0] == 1 && material[3] == 0 && material[4] == 0x48 &&
                   material[5] == 0x05 && material[6] == 0 && material[7] == 0 && material[10] == 8 && material[11] == 0,
               "the 24 byte material holds its flag word little endian and its mode byte in place");
    Test_Check(inst_cart_section_count(frames, frames_size) == 1, "the bundle has one frame");
    const uint8_t *clips;
    size_t clips_size;
    Test_Check(!inst_cart_section(bundle, bundle_size, 2, &clips, &clips_size) && inst_cart_section_count(clips, clips_size) == 1,
               "the bundle has one clip");
    Test_Check(inst_cart_rnc_magic_count(models->bytes, models->size) == 0, "the model group holds no RNC stream");
    Test_Check(world->group[20].size == 8 && world->group[22].size == 24, "the empty group and the name convert whole");
    Test_Check(world->census.streams > 0 && world->census.rebuilt > 0 && world->census.plane_leaves > 0,
               "the synthetic world unpacks streams, rebuilds directories and reverses planes");
}

/** Checks the level files of the synthetic world that were computed by hand. */
static void level_words(void)
{
    const CapturedFile *info = capture_find("/levels/0000/level_info.bin");
    uint8_t cart[20];
    fill_pattern(cart, sizeof cart, 3);
    Test_Check(info && info->size == 24 && info->bytes[0] == cart[3] && info->bytes[1] == cart[2] && info->bytes[2] == cart[1] &&
                   info->bytes[3] == cart[0] && !memcmp(info->bytes + 4, cart + 4, 16) && !info->bytes[20] && !info->bytes[23],
               "the level record is reversed in its word and padded to 8 bytes");
    const CapturedFile *instances = capture_find("/levels/0000/animated_instances.bin");
    Test_Check(instances && instances->size == 88 && le32(instances->bytes) == 40 && le32(instances->bytes + 4) == 2,
               "the instance planes keep their header words little endian");
    const uint8_t *planes = instances->bytes + 8;
    Test_Check(planes[0] == plane_byte(3, 0) && planes[1] == plane_byte(3, 1) && planes[3 * 2] == plane_byte(0, 0) &&
                   planes[4 * 2] == plane_byte(7, 0) && planes[39 * 2] == plane_byte(39, 0) &&
                   planes[39 * 2 + 1] == plane_byte(39, 1),
               "the four planes of a word are reversed and a byte plane is not");
    const CapturedFile *name = capture_find("/levels/0000/section_08.bin");
    Test_Check(name && name->size == 0, "an empty section is an empty file");
    const CapturedFile *visibility = capture_find("/levels/0000/visibility.bin");
    Test_Check(visibility && visibility->size >= 28 && le32(visibility->bytes) == 1 && le32(visibility->bytes + 4) == 12,
               "the visibility directory holds one header, then the end");
    const CapturedFile *level_json = capture_find("/levels/0000/level.json");
    Test_Check(level_json && !strncmp((const char *)level_json->bytes,
                                      "{\"id\":0,\"sections\":[\"level_info\",\"collision\",\"level_paths\",\"animated_instances\","
                                      "\"grid_bounds\",\"scene_index\",\"sky_layers\",\"actor_links\",\"section_08\",\"nav_points\","
                                      "\"nav_links\",\"nav_vision\",\"visibility\"]}",
                                      level_json->size),
               "level.json lists the section names and no geometry");
}

/** Every product of the synthetic world slice, written to a real folder, mounted and validated. */
static void synthetic_exports(void)
{
    static uint8_t world[1 << 16];
    const size_t size = synthetic_world(world);
    (void)mkdir("export_work", 0755);
    char stage[] = "export_work/stage_XXXXXX";
    Test_Check(mkdtemp(stage) != nullptr, "a stage folder");
    stage_root = stage;
    capture_reset();
    size_t written = 0;
    Test_Check(!inst_images_export(stage, world, size, stage_write, &written), "the images export");
    const CapturedFile *index = capture_find("/textures/world/index.txt");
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
            snprintf(name, sizeof name, "/textures/world/" INST_IMAGES_NAME, key, 0ull);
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
    Test_Check(strstr(json, "\"doubleSided\":false"), "a part without flag 0x4 hides its inside, as the game culls it");
    Test_Check(strstr(json, "\"frame_ticks\":4,\"variations\":["), "the material carries the time of its images");
    char worn[2][INST_GLB_IMAGE_BYTES];
    Test_Check(!variation_of(json, 0, worn[0]) && !variation_of(json, 1, worn[1]) && variation_of(json, 2, worn[1]) &&
                   !variation_of(json, 1, worn[1]) && strcmp(worn[0], worn[1]),
               "one frame in two palettes is two variations");
    for (int i = 0; i < 2; ++i) {
        char file[INST_GLB_IMAGE_BYTES + 1];
        snprintf(file, sizeof file, "/%s", worn[i]);
        Test_Check(capture_find(file) != nullptr, "every variation names an exported image");
    }
    Test_Check(strstr(json, "\"skins\":[{\"inverseBindMatrices\":") && strstr(json, "\"joints\":[1,2]"), "two bones make a skin of two joints");
    Test_Check(strstr(json, "\"count\":3,\"type\":\"VEC3\"") != nullptr, "three vertices");
    float x;
    memcpy(&x, bin + 12, 4);
    Test_Check(x == 20.0f, "the second position is the second record's x");
    Test_Check(strstr(json, "\"_BAKED_LIGHT\":") != nullptr, "every model names its baked light");
    float baked[3][4];
    memcpy(baked, bin + bin_size - sizeof baked, sizeof baked);
    Test_Check(baked[0][0] == 0.0f && baked[0][1] == 0.0f && baked[0][2] == 254.0f, "a blue baked colour stays blue");
    Test_Check(baked[1][0] == 128.0f && baked[1][1] == -32.0f && baked[1][2] == 0.0f,
               "a baked channel is signed and may darken");
    Test_Check(baked[2][0] == 0.0f && baked[2][1] == 0.0f && baked[2][2] == 0.0f,
               "a record with no baked colour adds nothing");
    Test_Check(baked[0][3] == 1.0f && baked[1][3] == 1.0f && baked[2][3] == 1.0f,
               "every vertex of a CPU lit part is marked as one the game lights");
    char model_path[512];
    Test_Check(snprintf(model_path, sizeof model_path, "%s/models/0000.glb", stage) < (int)sizeof model_path &&
                   !stage_write(model_path, glb, glb_size),
               "the model is written");
    free(json);
    free(glb);
    size_t variants = 0;
    Test_Check(!inst_model_variant_count(world, size, 0, &variants) && variants == 1, "object 0 reports one model variant");
    Test_Check(inst_model_build_variant(world, size, 0, 1, &glb, &glb_size) == -1 && errno == ENOENT,
               "an out-of-range variant is ENOENT");
    Test_Check(inst_model_build(world, size, 1, &glb, &glb_size) == -1 && errno == ENOENT, "an object with no model is ENOENT");
    Test_Check(inst_model_build(world, size, 9, &glb, &glb_size) == -1 && errno == ENOENT, "an object past the group is ENOENT");

    InstCartWorld converted;
    const int convert_bad = inst_cart_world_convert(world, size, &converted);
    Test_Check(!convert_bad, inst_cart_error());
    hand_words(&converted);
    size_t levels = 0;
    Test_Check(!inst_level_write_all(stage, &converted, stage_write, &levels) && levels == 1, "the level exports");
    Test_Check(!inst_level_write_roots(stage, &converted, stage_write), "the root groups export");
    Test_Check(inst_level_write_roots(stage, &converted, stage_write) == -1 && errno == EEXIST, "a second export is refused");
    Test_Check(check_bins(levels) == 24 + 13, "24 root files and 13 level files hold the contract");
    level_words();
    inst_cart_world_free(&converted);

    /* every written path is a clean canonical pack path */
    const size_t prefix = strlen(stage) + 1;
    size_t bad_paths = 0;
    for (size_t i = 0; i < captured_count; ++i) {
        const char *rel = captured[i].path + prefix;
        const bool ok_dir = strncmp(rel, "textures/", 9) == 0 || strncmp(rel, "fonts/", 6) == 0 ||
                            strncmp(rel, "models/", 7) == 0 || strncmp(rel, "levels/", 7) == 0 ||
                            strncmp(rel, "data/", 5) == 0 || strncmp(rel, "audio/", 6) == 0;
        if (!motech_pack_path_valid(rel) || !ok_dir) {
            fprintf(stderr, "export: %s is not a pack path\n", rel);
            ++bad_paths;
        }
    }
    Test_Check(bad_paths == 0, "every written path is a pack path");
    capture_reset();
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, stage) == MOTECH_OK, "clean the stage folder");
    stage_root = nullptr;

    /* a slice that does not fit the layouts is refused */
    static uint8_t damaged[1 << 16];
    memcpy(damaged, world, size);
    InstCartWorld refused_world;
    put_be32(damaged, 23);
    Test_Check(inst_cart_world_convert(damaged, size, &refused_world) == -1 && errno == EILSEQ, "a root directory of 23 groups is refused");
    inst_cart_world_free(&refused_world);
    put_be32(damaged, 24);
    Test_Check(inst_cart_world_convert(damaged, size - 4, &refused_world) == -1 && errno == EILSEQ,
               "a slice shorter than its root directory is refused");
    inst_cart_world_free(&refused_world);
    const size_t group0 = read_be32(world + 4);
    damaged[group0 + 8] ^= 0xFF; /* the second bundle's offset in the model directory */
    Test_Check(inst_cart_world_convert(damaged, size, &refused_world) == -1 && errno == EILSEQ, "a damaged directory is refused");
    inst_cart_world_free(&refused_world);
}

/**
 * A part the cartridge draws with its clear texels open (flag 0x80, TEX_EDGE) is a cutout, a translucent one stays
 * translucent and any other is opaque. A cutout drawn as opaque shows its clear texels as a solid black quad.
 */
static void model_alpha(void)
{
    static const struct {
        uint16_t flags;
        const char *alpha;
        const char *what;
    } rows[] = {{0x0048, "\"alphaMode\":\"OPAQUE\"", "a plain part is opaque"},
                {0x00C8, "\"alphaMode\":\"MASK\",\"alphaCutoff\":0.5", "flag 0x80 makes a cutout material"},
                {0x01C8, "\"alphaMode\":\"BLEND\"", "a translucent part with flag 0x80 stays translucent"}};
    static uint8_t world[1 << 16];
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        model_flags = rows[i].flags;
        const size_t size = synthetic_world(world);
        uint8_t *glb = nullptr;
        size_t glb_size = 0, bin_size;
        char *json;
        const uint8_t *bin;
        Test_Check(!inst_model_build(world, size, 0, &glb, &glb_size), "a model of each alpha");
        glb_open(glb, glb_size, &json, &bin, &bin_size);
        Test_Check(strstr(json, rows[i].alpha) != nullptr, rows[i].what);
        free(json);
        free(glb);
    }
    model_flags = 0x0548;
}

/** The skins render at the pack's sizes, and a world or ROM without the pictures is refused. */
static void synthetic_ui(void)
{
    static uint8_t world[1 << 16];
    const size_t size = synthetic_world(world);
    (void)mkdir("export_work", 0755);
    capture_reset();
    Test_Check(!inst_images_export_skins("export_work", capture_write), "the skins export");
    Test_Check(!capture_find("/textures/ui/rock.png") && !capture_find("/textures/ui/obsidian.png") &&
                   !capture_find("/textures/ui/glass.png"),
               "the skins export writes no wallpaper: the rock comes from the archive");
    const CapturedFile *bar = capture_find("/textures/ui/focus_bar.png");
    Test_Check(bar && !memcmp(bar->bytes, "\x89PNG", 4) && bar->bytes[19] == 48 && bar->bytes[23] == 12,
               "the focus bar is a 48 by 12 PNG");
    Test_Check(!capture_find("/textures/ui/frame.png"), "the skins export writes no panel frame: a menu pane is drawn");
    Test_Check(capture_find("/textures/ui/button.png") && capture_find("/textures/ui/socket.png") &&
                   capture_find("/textures/ui/backdrop.png") && capture_find("/textures/ui/console_grip.png"),
               "every skin of the theme has its file");
    Test_Check(inst_images_export_skins("export_work", capture_write) == -1 && errno == EEXIST, "a second skin export is refused");
    capture_reset();
    Test_Check(inst_images_export_whoosh("export_work", world, size, capture_write, nullptr) == -1 && errno == EILSEQ,
               "a world with no whoosh sprite has no whoosh");
    static uint8_t rom[1 << 12];
    Test_Check(inst_images_export_boot("export_work", rom, sizeof rom, capture_write) == -1 && errno == EILSEQ,
               "a ROM with no menu archive has no boot pictures");
    capture_reset();
}

/** Every menu cursor picture is emitted at their pack paths and read back as 128 by 128 RGBA PNG files. */
static void cursor_export(void)
{
    static const char *const paths[] = {"/textures/ui/cursor.png", "/textures/ui/cursor_hover.png",
                                        "/textures/ui/cursor_tekbow.png", "/textures/ui/cursor_tekbow_hover.png"};
    (void)mkdir("export_work", 0755);
    capture_reset();
    Test_Check(!inst_cursor_export("export_work", capture_write), "the cursor export");
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; ++i) {
        const CapturedFile *file = capture_find(paths[i]);
        InstPng png;
        Test_Check(file != nullptr, "the cursor picture is written");
        if (!file) continue;
        Test_Check(!inst_png_read(file->bytes, file->size, &png) && png.width == 128 && png.height == 128 &&
                       png.type == INST_PNG_RGBA && png.depth == 8,
                   "the cursor picture reads back as a 128 by 128 RGBA PNG");
        inst_png_free(&png);
    }
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; ++i) {
        for (size_t j = i + 1; j < sizeof paths / sizeof paths[0]; ++j) {
            const CapturedFile *a = capture_find(paths[i]), *b = capture_find(paths[j]);
            Test_Check(a && b && (a->size != b->size || memcmp(a->bytes, b->bytes, a->size)),
                       "every cursor picture is its own file");
        }
    }
    Test_Check(inst_cursor_export("export_work", capture_write) == -1 && errno == EEXIST,
               "a second cursor export is refused");
    Test_Check(inst_cursor_export(nullptr, capture_write) == -1 && errno == EINVAL, "no staging folder is refused");
    capture_reset();
}

/**
 * Puts a big endian 16 bit word.
 * @param p Two writable bytes.
 * @param v The word.
 */
static void put_be16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}

/** The archive texture decoder reads the record it is asked for and refuses what does not read. */
static void synthetic_archive(void)
{
    enum { ARCHIVE = 0x200000, RECORDS = 8, RECORD_BYTES = 28, TABLE = 0x80, BLOCK = 0x400 };
    static uint8_t rom[ARCHIVE + 0x2000];
    uint8_t *header = rom + ARCHIVE;
    put_be32(header, TABLE);
    put_be32(header + 4, TABLE + RECORDS * RECORD_BYTES);
    put_be32(header + 64, BLOCK);
    put_be16(header + BLOCK, 0xF801u); /* colour 0: opaque red */
    put_be16(header + BLOCK + 2, 0x07C0u); /* colour 1: clear green */
    for (unsigned i = 0; i < RECORDS; i++) {
        uint8_t *record = header + TABLE + i * RECORD_BYTES;
        put_be16(record + 8, 8);
        put_be16(record + 10, 16);
        put_be16(record + 12, 16);
        put_be16(record + 14, 2);
        put_be32(record + 20, 0x10u + i * 0x100u);
        put_be32(record + 24, 0);
        memset(header + BLOCK + 0x10 + i * 0x100, i == 7 ? 1 : 0, 256);
    }
    uint32_t w = 0, h = 0;
    uint8_t *red = inst_images_archive_texture(rom, sizeof rom, 1, &w, &h);
    Test_Check(red && w == 16 && h == 16 && red[0] == 255 && red[1] == 0 && red[3] == 255, "record 1 decodes opaque red");
    free(red);
    uint8_t *inset = inst_images_archive_texture(rom, sizeof rom, 7, &w, &h);
    Test_Check(inset && inset[0] == 0 && inset[1] == 255 && inset[3] == 0, "record 7 decodes a clear colour");
    free(inset);
    Test_Check(!inst_images_archive_texture(rom, sizeof rom, RECORDS, &w, &h), "a record past the table is refused");
    put_be16(header + TABLE + 3 * RECORD_BYTES + 8, 4);
    Test_Check(!inst_images_archive_texture(rom, sizeof rom, 3, &w, &h), "a 4 bit record is refused");
    Test_Check(!inst_images_archive_texture(rom, 1024, 1, &w, &h), "a ROM too short for the archive is refused");
}

/**
 * Puts one glyph record of a synthetic archive font.
 * @param table The font's 96 record glyph table.
 * @param ch The character.
 * @param bitmap The glyph bitmap's offset in the character data.
 * @param width The glyph width.
 * @param height The glyph height.
 * @param stored The stored row width in pixels.
 * @param offset The signed offset of the first row from the baseline.
 */
static void put_glyph(uint8_t *table, char ch, unsigned bitmap, int width, int height, int stored, int offset)
{
    uint8_t *g = table + (size_t)(ch - 32) * 8u;
    put_be32(g, bitmap);
    g[4] = (uint8_t)width;
    g[5] = (uint8_t)height;
    g[6] = (uint8_t)stored;
    g[7] = (uint8_t)offset;
}

/**
 * Checks one pixel of an exported font atlas.
 * @param file The atlas PNG.
 * @param x The column.
 * @param y The row.
 * @param rgba The expected red, green, blue and alpha.
 * @param what The check's name.
 */
static void font_pixel(const CapturedFile *file, uint32_t x, uint32_t y, const uint8_t rgba[4], const char *what)
{
    InstPng png;
    Test_Check(file && !inst_png_read(file->bytes, file->size, &png) && png.type == INST_PNG_RGBA && png.depth == 8 &&
                   x < png.width && y < png.height,
               "the atlas decodes");
    Test_Check(!memcmp(png.rows + (size_t)y * png.stride + 4 * (size_t)x, rgba, 4), what);
    inst_png_free(&png);
}

/**
 * Checks that a font atlas has only clear and opaque pixels and a bright opaque fill.
 * @param file The atlas PNG.
 */
static void font_fill(const CapturedFile *file)
{
    InstPng png;
    Test_Check(file && !inst_png_read(file->bytes, file->size, &png) && png.type == INST_PNG_RGBA && png.depth == 8,
               "bank 0 decodes");
    size_t opaque = 0, bright = 0, partial = 0;
    for (uint32_t y = 0; y < png.height; ++y)
        for (uint32_t x = 0; x < png.width; ++x) {
            const uint8_t *p = png.rows + (size_t)y * png.stride + 4 * (size_t)x;
            partial += p[3] != 0 && p[3] != 255;
            opaque += p[3] == 255;
            bright += p[3] == 255 && p[0] >= 200;
        }
    printf("menu font bank 0: %zu opaque, %zu bright, %zu partly clear pixels\n", opaque, bright, partial);
    Test_Check(!partial, "a font pixel is clear or opaque");
    Test_Check(opaque && bright * 8 > opaque, "bank 0 holds a bright opaque fill");
    inst_png_free(&png);
}

/**
 * A synthetic archive of two fonts. Font 0 has three style banks, a line height of 20, a letter spacing of 3 and a vertical
 * offset of 2. Font 1 has one bank and a line height of 12. Each bank has its own palette: nibble 15 is white, red or green.
 * Bank 0 makes index 1 opaque white, banks 1 and 2 and Font 1 leave its alpha bit clear.
 */
static void archive_fonts(void)
{
    enum { ARCHIVE = 0x200000, FONT_TABLE = 0x100, CLUT_TABLE = 0x180, FONT_DATA = 0x200, CHAR_DATA = 0x800 };
    static uint8_t rom[ARCHIVE + 0x1000];
    uint8_t *header = rom + ARCHIVE;
    put_be32(header + 8, FONT_TABLE);
    put_be32(header + 12, 64);
    put_be32(header + 16, CLUT_TABLE);
    put_be32(header + 20, 16); /* four banks in all: three of Font 0 and one of Font 1 */
    put_be32(header + 24, FONT_DATA);
    put_be32(header + 28, 2 * 96 * 8);
    put_be32(header + 72, CHAR_DATA);
    put_be32(header + 76, 0x400);
    uint8_t *menu_record = header + FONT_TABLE;
    put_be16(menu_record + 8, 16);  /* palette colours */
    put_be16(menu_record + 10, 2);  /* vertical offset */
    put_be16(menu_record + 12, 20); /* line height */
    put_be16(menu_record + 14, 3);  /* banks */
    put_be16(menu_record + 16, 3);  /* letter spacing */
    put_be32(menu_record + 20, 0);  /* Font 0 glyph table */
    uint8_t *prompt_record = header + FONT_TABLE + 32;
    put_be16(prompt_record + 8, 16);
    put_be16(prompt_record + 12, 12);
    put_be16(prompt_record + 14, 1);
    put_be16(prompt_record + 16, 1);
    put_be32(prompt_record + 20, 768); /* Font 1 glyph table */
    put_be32(header + CLUT_TABLE, 0);   /* Font 0 palettes: three blocks of 32 bytes */
    put_be32(header + CLUT_TABLE + 12, 96);
    put_be16(header + CHAR_DATA + 2 * 15, 0xFFFFu);
    put_be16(header + CHAR_DATA + 32 + 2 * 15, 0xF801u);
    put_be16(header + CHAR_DATA + 64 + 2 * 15, 0x07C1u);
    put_be16(header + CHAR_DATA + 96 + 2 * 15, 0xFFFFu);
    put_be16(header + CHAR_DATA, 0xFFFFu); /* index 0 stays clear whatever its word holds */
    put_be16(header + CHAR_DATA + 2, 0xFFFFu);
    put_be16(header + CHAR_DATA + 32 + 2, 0xFFFEu);
    put_be16(header + CHAR_DATA + 64 + 2, 0xFFFEu);
    put_be16(header + CHAR_DATA + 96 + 2, 0xFFFEu);
    put_glyph(header + FONT_DATA, 'P', 256, 7, 6, 8, -6);
    put_glyph(header + FONT_DATA, ' ', 0, 5, 0, 0, 0); /* a space advances and inks nothing */
    put_glyph(header + FONT_DATA + 768, 'P', 128, 7, 6, 8, -6);
    memset(header + CHAR_DATA + 256, 0xF1, 128); /* palette index 15 beside index 1 */
    memset(header + CHAR_DATA + 128, 0xF1, 128);
    header[CHAR_DATA + 256 + 4] = 0x01; /* the second row of Font 0's P opens with index 0, then index 1 */
    (void)mkdir("export_work", 0755);
    capture_reset();
    Test_Check(!inst_images_export_archive_font("export_work", rom, sizeof rom, 0, capture_write), "the archive menu font exports");
    const CapturedFile *bank0 = capture_find("/fonts/menu_font.png");
    const CapturedFile *bank1 = capture_find("/fonts/menu_font_1.png");
    const CapturedFile *bank2 = capture_find("/fonts/menu_font_2.png");
    const CapturedFile *metrics = capture_find("/data/ui_menu_font.bin");
    Test_Check(bank0 && bank1 && bank2 && !capture_find("/fonts/menu_font_3.png"),
               "a font of bitmapCount 3 exports three atlases and no fourth");
    Test_Check(bank0 && bank1 && bank2 && !memcmp(bank0->bytes, "\x89PNG", 4) && bank0->bytes[18] == 1 &&
                   bank0->bytes[19] == 0x40 && bank0->bytes[22] == 0 && bank0->bytes[23] == 120 &&
                   !memcmp(bank0->bytes + 16, bank1->bytes + 16, 8) && !memcmp(bank0->bytes + 16, bank2->bytes + 16, 8),
               "the three atlases are 320 by 120, 16 by 6 cells of the line height 20");
    Test_Check(bank0 && bank1 && bank2 && (bank0->size != bank1->size || memcmp(bank0->bytes, bank1->bytes, bank0->size)) &&
                   (bank1->size != bank2->size || memcmp(bank1->bytes, bank2->bytes, bank1->size)),
               "each bank carries its own palette");
    static const uint8_t white[4] = {255, 255, 255, 255}, faded[4] = {255, 255, 255, 0}, clear[4] = {0, 0, 0, 0},
                         red[4] = {255, 0, 0, 255};
    /* P is cell 48 of 16 columns: its cell starts at column 0 of row 3, 60 pixels down */
    font_pixel(bank0, 0, 60, white, "word 0xFFFF at index 15 is opaque");
    font_pixel(bank0, 1, 60, white, "word 0xFFFF at index 1 is opaque");
    font_pixel(bank0, 0, 61, clear, "index 0 is clear");
    font_pixel(bank0, 1, 61, white, "index 1 after index 0 is opaque");
    font_pixel(bank1, 0, 60, red, "bank 1 draws its own index 15");
    font_pixel(bank1, 1, 60, faded, "word 0xFFFE is clear");
    font_pixel(bank2, 1, 60, faded, "word 0xFFFE is clear in bank 2");
    Test_Check(metrics && metrics->size == 200 && metrics->bytes['P' - 32] == 7 && metrics->bytes[0] == 5 &&
                   metrics->bytes[96 + 'P' - 32] == (uint8_t)-6 && metrics->bytes[192] == 3 && metrics->bytes[193] == 0 &&
                   metrics->bytes[194] == 20 && metrics->bytes[196] == 2 && metrics->bytes[198] == 3,
               "the metrics hold the signed widths, the baselines, spacing 3, line height 20, offset 2 and 3 banks");
    capture_reset();
    Test_Check(!inst_images_export_archive_font("export_work", rom, sizeof rom, 1, capture_write), "the archive prompt font exports");
    const CapturedFile *prompt_png = capture_find("/fonts/prompt_font.png");
    const CapturedFile *prompt_metrics = capture_find("/data/ui_prompt_font.bin");
    Test_Check(prompt_png && !memcmp(prompt_png->bytes, "\x89PNG", 4) && prompt_png->bytes[19] == 192 &&
                   prompt_png->bytes[23] == 72 && prompt_metrics && prompt_metrics->size == 200 &&
                   prompt_metrics->bytes['P' - 32] == 7 && prompt_metrics->bytes[198] == 1 &&
                   !capture_find("/fonts/prompt_font_1.png"),
               "Font 1 is the 192 by 72 prompt font atlas with its 200 byte metrics");
    /* the same cell in Font 1's 12 pixel grid starts 36 pixels down */
    font_pixel(prompt_png, 0, 36, white, "Font 1 index 15 is opaque");
    font_pixel(prompt_png, 1, 36, faded, "Font 1 takes its alpha from bit 0 too");
    Test_Check(!capture_find("/fonts/font.png") && !capture_find("/data/ui_font_widths.bin") &&
                   !capture_find("/fonts/hud_font.png"),
               "the archive fonts leave the HUD font alone and write no sprite 2 menu font");
    /* A font with an \xC3\x80 in the place of its f gets our \xC3\x99 in the empty place of its y: the first three rows of the one over its U,
     * with the middles in line. The cell of y starts at column 180 of row 100. */
    enum { BITS_A = 0x180, BITS_U = 0x1C0, BITS_GRAVE = 0x200, PITCH = 12, Y_LEFT = 180, Y_TOP = 100 };
    memset(header + CHAR_DATA + BITS_A, 0xFF, 0x100);
    memset(header + CHAR_DATA + BITS_GRAVE, 0, (size_t)3 * PITCH / 2);
    header[CHAR_DATA + BITS_GRAVE + 1] = 0xFF;             /* row 0, columns 2 and 3 */
    header[CHAR_DATA + BITS_GRAVE + PITCH / 2 + 1] = 0x0F; /* row 1, columns 3 and 4 */
    header[CHAR_DATA + BITS_GRAVE + PITCH / 2 + 2] = 0xF0;
    put_glyph(header + FONT_DATA, 'A', BITS_A, 11, 9, PITCH, -8);
    put_glyph(header + FONT_DATA, 'U', BITS_U, 9, 9, PITCH, -8);
    put_glyph(header + FONT_DATA, 'f', BITS_GRAVE, 11, 12, PITCH, -11);
    capture_reset();
    Test_Check(!inst_images_export_archive_font("export_work", rom, sizeof rom, 0, capture_write), "a font with accents exports");
    metrics = capture_find("/data/ui_menu_font.bin");
    Test_Check(metrics && metrics->bytes['y' - 32] == 9 && metrics->bytes[96 + 'y' - 32] == (uint8_t)-11,
               "the built letter is as wide as the U and starts as high as the accent");
    bank0 = capture_find("/fonts/menu_font.png");
    static const char *const built[] = {".##......", "..##.....", ".........", "#########", "#########", "#########", "#########",
                                        "#########", "#########", "#########", "#########", "#########", "........."};
    for (uint32_t y = 0; y < sizeof built / sizeof built[0]; ++y)
        for (uint32_t x = 0; x < 10; ++x)
            font_pixel(bank0, Y_LEFT + x, Y_TOP + y, built[y][x] == '#' ? white : clear, "the accent stands over the U");
    put_glyph(header + FONT_DATA, 'f', BITS_A, 11, 9, PITCH, -8);
    capture_reset();
    Test_Check(!inst_images_export_archive_font("export_work", rom, sizeof rom, 0, capture_write), "a font without accents exports");
    metrics = capture_find("/data/ui_menu_font.bin");
    Test_Check(metrics && metrics->bytes['y' - 32] == 0, "a font without accents gets no letter");

    size_t fonts = 0;
    Test_Check(!inst_images_font_count(rom, sizeof rom, &fonts) && fonts == 2, "the archive counts its own fonts");
    char name[64];
    Test_Check(!inst_images_font_path(name, sizeof name, 2, 3) && !strcmp(name, "fonts/font_2_3.png") &&
                   !inst_images_font_metrics_path(name, sizeof name, 2) && !strcmp(name, "data/ui_font_2.bin"),
               "a font past the two the menus draw is named by its number");
    Test_Check(inst_images_export_archive_font("export_work", rom, sizeof rom, 2, capture_write) == -1 && errno == EILSEQ,
               "a font past the table is refused");
    capture_reset();
    put_be32(header + 20, 0); /* no palette table */
    Test_Check(inst_images_export_archive_font("export_work", rom, sizeof rom, 0, capture_write) == -1 && errno == EILSEQ,
               "a font with no palette is refused");
    put_be32(header + 20, 16);
    put_be16(menu_record + 12, 0);
    Test_Check(inst_images_export_archive_font("export_work", rom, sizeof rom, 0, capture_write) == -1 && errno == EILSEQ,
               "a font with no line height is refused");
    capture_reset();
    static uint8_t bare[ARCHIVE + 0x1000];
    Test_Check(inst_images_export_archive_font("export_work", bare, sizeof bare, 1, capture_write) == -1 && errno == EILSEQ,
               "an archive with no font table is refused for Font 1");
    Test_Check(inst_images_export_archive_font("export_work", bare, sizeof bare, 0, capture_write) == -1 && errno == EILSEQ,
               "an archive with no font table is refused for Font 0");
    capture_reset();
}

/** The glyph trim keeps the inked columns and reports a clear glyph as zero. */
static void glyph_trim(void)
{
    uint8_t rgba[6 * 2 * 4] = {0};
    int first = 99;
    Test_Check(inst_images_glyph_trim(rgba, 6, 2, &first) == 0 && first == 0, "a clear glyph has no inked column");
    rgba[(0 * 6 + 2) * 4 + 3] = 255;
    rgba[(1 * 6 + 4) * 4 + 3] = 1;
    Test_Check(inst_images_glyph_trim(rgba, 6, 2, &first) == 3 && first == 2, "columns 2 to 4 are inked");
    rgba[(0 * 6 + 5) * 4] = 200; /* colour without alpha is not ink */
    Test_Check(inst_images_glyph_trim(rgba, 6, 2, &first) == 3, "a pixel with no alpha is not ink");
    memset(rgba, 0, sizeof rgba);
    rgba[(1 * 6 + 5) * 4 + 3] = 9;
    Test_Check(inst_images_glyph_trim(rgba, 6, 2, &first) == 1 && first == 5, "a single column at the right edge");
}

/** The shared theme is clean, names the new skin, colour and spacing, and its skins render at their size. */
static void theme_table(void)
{
    const MwuiTheme *theme = mwui_theme_shared();
    char report[512];
    Test_Check(mwui_theme_audit(theme, report, sizeof report) == 0 && !report[0], "the shared theme audit is clean");
    Test_Check(theme->color[MWUI_COLOR_FADE] == 0xFF000000u, "the fade colour is opaque black");
    Test_Check(theme->spacing.panel_min_w == 180.0f && theme->spacing.panel_max_w == 340.0f, "the panel width range");
    const MwuiSkinSpec *bar = mwui_theme_skin(theme, MWUI_SKIN_FOCUS_BAR);
    Test_Check(bar && !strcmp(bar->pack_path, "textures/ui/focus_bar.png") && (bar->tile & MWUI_TILE_EDGES),
               "the focus bar skin tiles its edges");
    MwuiTheme broken = *theme;
    broken.spacing.panel_max_w = 100.0f;
    Test_Check(mwui_theme_audit(&broken, nullptr, 0) == 1, "an inverted panel range is one defect");
    broken = *theme;
    broken.spacing.panel_min_w = 0.0f;
    Test_Check(mwui_theme_audit(&broken, nullptr, 0) == 1, "a zero panel minimum is one defect");
    for (int skin = MWUI_SKIN_NONE + 1; skin < MWUI_SKIN_COUNT; skin++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)skin);
        static uint8_t px[1080 * 8 * 4];
        const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
        Test_Check(bytes <= sizeof px && skin_pixels(theme, (MwuiSkin)skin, px, sizeof px) == bytes,
                   "every skin renders at its size");
        Test_Check(skin_pixels(theme, (MwuiSkin)skin, px, bytes - 1) == 0, "a short buffer renders nothing");
    }
    Test_Check(skin_pixels(theme, MWUI_SKIN_NONE, nullptr, 0) == 0 && skin_pixels(theme, MWUI_SKIN_COUNT, nullptr, 0) == 0,
               "a missing skin renders nothing");
}

/** The resting button is clear, the focus bar is a soft amber glow and the focus differs from rest. */
static void bar_pixels(void)
{
    const MwuiTheme *theme = mwui_theme_shared();
    enum { W = 48, H = 12 };
    uint8_t px[W * H * 4];
    Test_Check(skin_pixels(theme, MWUI_SKIN_FOCUS_BAR, px, sizeof px) == sizeof px, "the focus bar renders");
#define TEXEL(x, y) (px + ((y) * W + (x)) * 4)
    Test_Check(TEXEL(0, 0)[3] < TEXEL(20, H / 2)[3], "the focus glow fades softly toward the edge");
    Test_Check(TEXEL(20, H / 2)[0] > TEXEL(20, H / 2)[2] * 2 && TEXEL(20, H / 2)[3] > 0 && TEXEL(20, H / 2)[3] < 128,
               "the focus bar is a translucent warm amber glow");
#undef TEXEL
    uint8_t other[W * H * 4];
    Test_Check(skin_pixels(theme, MWUI_SKIN_BUTTON, other, sizeof other) == 0, "the button is 48 by 24 and not 48 by 12");
    uint8_t button[48 * 24 * 4], focus[48 * 24 * 4];
    Test_Check(skin_pixels(theme, MWUI_SKIN_BUTTON, button, sizeof button) == sizeof button &&
                   skin_pixels(theme, MWUI_SKIN_BUTTON_FOCUS, focus, sizeof focus) == sizeof focus,
               "the button and the focused button render");
    Test_Check(button[3] == 0 && button[(12 * 48 + 24) * 4 + 3] == 0, "the resting button draws no opaque box");
    Test_Check(memcmp(button, focus, sizeof button) != 0, "the focused button differs from the resting one");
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
 * Counts the frames and clips of the bundles of a converted world.
 * @param world The converted world.
 * @param frames Receives the frame count.
 * @param clips Receives the clip count.
 */
static void model_census(const InstCartWorld *world, size_t *frames, size_t *clips)
{
    const InstCartBuffer *models = &world->group[0];
    const size_t bundles = inst_cart_section_count(models->bytes, models->size);
    *frames = *clips = 0;
    for (size_t i = 0; i < bundles; ++i) {
        const uint8_t *bundle, *list;
        size_t bundle_size, list_size;
        Test_Check(!inst_cart_section(models->bytes, models->size, (uint32_t)i, &bundle, &bundle_size), "a bundle");
        Test_Check(!inst_cart_section(bundle, bundle_size, 1, &list, &list_size), "the frames of a bundle");
        *frames += inst_cart_section_count(list, list_size);
        Test_Check(!inst_cart_section(bundle, bundle_size, 2, &list, &list_size), "the clips of a bundle");
        *clips += inst_cart_section_count(list, list_size);
    }
}

/**
 * Exports the world slice of a real USA rev 1 ROM and counts each product.
 * @param world The slice.
 * @param size Its length.
 */
static void real_world(const uint8_t *world, size_t size)
{
    size_t written = 0, levels = 0, objects = 0, models = 0, none = 0, normals_as_colours = 0;
    (void)mkdir("export_work", 0755);
    Test_Check(!inst_images_export("export_work", world, size, count_write, &written) && written > 400, "the ROM's textures export");
    InstCartWorld converted;
    const int convert_bad = inst_cart_world_convert(world, size, &converted);
    Test_Check(!convert_bad, inst_cart_error());
    capture_reset();
    Test_Check(!inst_level_write_all("export_work", &converted, capture_write, &levels) && levels == 37, "37 levels export");
    Test_Check(!inst_level_write_roots("export_work", &converted, capture_write), "24 root groups export");
    Test_Check(check_bins(levels) == 24 + 37 * 13, "24 root files and 37 times 13 level files hold the contract");
    capture_reset();
    size_t frames, clips;
    model_census(&converted, &frames, &clips);
    const size_t bundles = inst_cart_section_count(converted.group[0].bytes, converted.group[0].size);
    const size_t texture_entries = inst_cart_section_count(converted.group[3].bytes, converted.group[3].size);
    const size_t sprites = inst_cart_section_count(converted.group[16].bytes, converted.group[16].size);
    const size_t bloodlust = inst_cart_section_count(converted.group[21].bytes, converted.group[21].size);
    size_t non_empty = 0;
    for (uint32_t i = 0; i < texture_entries; ++i) {
        const uint8_t *entry;
        size_t entry_size;
        Test_Check(!inst_cart_section(converted.group[3].bytes, converted.group[3].size, i, &entry, &entry_size), "a texture entry");
        non_empty += entry_size > 0;
    }
    Test_Check(bundles == 347 && frames == 386 && clips == 408, "347 bundles, 386 frames and 408 clips");
    Test_Check(texture_entries == 507 && sprites == 69 && bloodlust == 36, "507 texture entries, 69 sprites and 36 bloodlust levels");
    Test_Check(non_empty == 507, "all 507 texture entries hold a texture");
    /* measured on the US rev 1 ROM by the first green run of this test */
    Test_Check(converted.census.streams == 2050 && converted.census.rebuilt == 1120 && converted.census.plane_leaves == 669 &&
                   converted.census.padding_bytes == 2182,
               "the census holds 2050 streams, 1120 rebuilt directories, 669 plane leaves and 2182 padding bytes");
    printf("convert: %zu streams, %zu rebuilt, %zu directories, %zu records, %zu plane leaves, %zu references, %zu padding bytes, "
           "%zu non empty textures\n",
           converted.census.streams, converted.census.rebuilt, converted.census.directories, converted.census.records,
           converted.census.plane_leaves, converted.census.references, converted.census.padding_bytes, non_empty);
    inst_cart_world_free(&converted);
    size_t whoosh = 0;
    Test_Check(!inst_images_export_whoosh("export_work", world, size, count_write, &whoosh) && whoosh == 12, "12 whoosh frames export");
    size_t sprites_written = 0;
    Test_Check(!inst_images_export_sprites("export_work", world, size, count_write, &sprites_written) && sprites_written == 286,
               "every frame of the 68 other sprite bundles exports");
    capture_reset();
    Test_Check(!inst_images_export_font("export_work", world, size, capture_write), "the game font exports");
    Test_Check(!capture_find("/fonts/font.png") && !capture_find("/data/ui_font_widths.bin"),
               "the sprite 2 export writes no menu font");
    const CapturedFile *hud_font = capture_find("/fonts/hud_font.png");
    const CapturedFile *widths = capture_find("/data/ui_hud_font_widths.bin");
    Test_Check(hud_font && hud_font->size > 2000 && !memcmp(hud_font->bytes, "\x89PNG", 4) && hud_font->bytes[18] == 1 &&
                   hud_font->bytes[19] == 0x80 && hud_font->bytes[22] == 0 && hud_font->bytes[23] == 0x90,
               "the HUD banner font is a 384 by 144 PNG");
    Test_Check(widths && widths->size == 96, "ui_hud_font_widths.bin holds 96 bytes");
    size_t inked = 0;
    for (size_t i = 0; widths && i < 96; ++i) {
        Test_Check(widths->bytes[i] <= 24, "no glyph is wider than its cell");
        inked += widths->bytes[i] != 0;
    }
    Test_Check(widths && widths->bytes['I' - 32] > 0 && widths->bytes['I' - 32] < widths->bytes['M' - 32] &&
                   widths->bytes[0] == 0,
               "an I is narrower than an M and the space has no glyph");
    printf("font widths: %zu of 96 characters have a glyph, H %d O %d I %d M %d\n", inked, widths ? widths->bytes['H' - 32] : 0,
           widths ? widths->bytes['O' - 32] : 0, widths ? widths->bytes['I' - 32] : 0, widths ? widths->bytes['M' - 32] : 0);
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
            /* A vertex drawn with no normal and a colour that is a unit signed vector is a normal read as a colour: the
             * rainbow walls of CPU lit parts. The cartridge stores none of those as colours. */
            const char *vertices_at = strstr(json, "\"count\":");
            Test_Check(vertices_at != nullptr, "the position accessor has a count");
            const size_t vertex_count = (size_t)strtoul(vertices_at + 8, nullptr, 10);
            const float *normals = (const float *)(bin + vertex_count * 12);
            const uint8_t *colours = bin + vertex_count * 32;
            for (size_t v = 0; v < vertex_count; ++v) {
                if (normals[v * 3] != 0.0f || normals[v * 3 + 1] != 0.0f || normals[v * 3 + 2] != 0.0f)
                    continue;
                float length = 0.0f;
                for (int k = 0; k < 3; ++k) {
                    const float c = (float)(int8_t)colours[v * 4 + k];
                    length += c * c;
                }
                normals_as_colours += length >= 118.0f * 118.0f && length <= 132.0f * 132.0f;
            }
            if (i == 226) {
                /* Verify Expansion Pak (oid 226): untextured part 0 keeps prim 0x171717ff in its material, and its
                 * vertices, like those of the textured parts, stay white (never signed normals). UVs normalize into [0, 1]
                 * rather than 2x2 tiling. */
                const char *count_pos = strstr(json, "\"count\":");
                Test_Check(count_pos != nullptr, "expansion pak position accessor count");
                const size_t vcount = (size_t)strtoul(count_pos + 8, nullptr, 10);
                Test_Check(vcount > 40, "expansion pak has vertices");
                const size_t uv_off = (size_t)(vcount * 24);
                const size_t col_off = (size_t)(vcount * 32);
                const float *uvs = (const float *)(bin + uv_off);
                const uint8_t *cols = bin + col_off;
                Test_Check(cols[0] == 255 && cols[1] == 255 && cols[2] == 255 && cols[3] == 255 &&
                               strstr(json, "\"extras\":{\"blend_mode\":0,\"prim\":[23,23,23,255],") != nullptr,
                           "untextured casing keeps its material primary color");
                bool saw_textured = false;
                for (size_t v = 22; v < vcount; ++v) {
                    if (cols[v * 4] == 255 && cols[v * 4 + 1] == 255 && cols[v * 4 + 2] == 255) {
                        saw_textured = true;
                        Test_Check(uvs[v * 2] >= -0.01f && uvs[v * 2] <= 1.01f &&
                                       uvs[v * 2 + 1] >= -0.01f && uvs[v * 2 + 1] <= 1.01f,
                                   "expansion pak UVs fit [0, 1] without 2x2 tiling");
                    }
                }
                Test_Check(saw_textured, "expansion pak textured vertices carry white RGB");
            }
            free(json);
            free(glb);
            ++models;
        } else {
            Test_Check(errno == ENOENT, "an object either has a model or none, never a damaged one");
            ++none;
        }
    }
    printf("export: %zu images, %zu levels, %zu models, %zu objects without one, %zu normals drawn as colours\n", written,
           levels, models, none, normals_as_colours);
    Test_Check(models == 347 && none == 0, "all 347 objects have a model");
    Test_Check(normals_as_colours == 0, "no model vertex draws its normal as a colour");
}

/** The first image and the wanted one of a texture of ten variations. */
typedef struct {
    char first[INST_GLB_IMAGE_BYTES], wanted[INST_GLB_IMAGE_BYTES];
} Dress;

/**
 * Names two images of every world texture of ten frames in ten palettes from the texture itself.
 * @param world The world slice.
 * @param size Its length.
 * @param want The wanted variation.
 * @param out Receives the names.
 * @param capacity Room in out.
 * @return The number of such textures.
 */
static size_t dresses(const uint8_t *world, size_t size, size_t want, Dress *out, size_t capacity)
{
    size_t textures = 0, found = 0;
    Test_Check(!inst_world_group_count(world, size, INST_WORLD_GROUP_TEXTURES, &textures), "the textures count");
    for (size_t t = 0; t < textures; ++t) {
        uint8_t *owned = nullptr;
        const uint8_t *texture = nullptr;
        size_t length = 0;
        InstWorldTexture shape = {0};
        Test_Check(!inst_world_texture_block(world, size, t, &owned, &texture, &length) &&
                       !inst_world_texture_shape(texture, length, &shape),
                   "a texture reads");
        if (shape.frames == 10 && shape.palettes == 10 && inst_world_paletted(shape.format)) {
            Test_Check(found < capacity, "room for the textures of ten variations");
            const size_t number[2] = {0, want};
            char *const name[2] = {out[found].first, out[found].wanted};
            for (int i = 0; i < 2; ++i) {
                const uint8_t *palette = nullptr;
                size_t bytes = 0;
                uint64_t key = 0;
                Test_Check(!inst_world_texture_frame_key(texture, length, number[i], &key) &&
                               !inst_world_texture_palette(texture, length, number[i], &palette, &bytes),
                           "a variation has a frame and a palette");
                snprintf(name[i], INST_GLB_IMAGE_BYTES, INST_IMAGES_DIR "/" INST_IMAGES_NAME, (unsigned long long)key,
                         (unsigned long long)inst_world_palette_key(palette, bytes));
            }
            ++found;
        }
        free(owned);
    }
    return found;
}

/**
 * Checks the dress of one arena: which texture variation its props ask for, and that the model of a wall of ten
 * variations lists the frame and the palette of that variation, read straight from the texture, at that place. Some
 * textures repeat an image, so not every wall differs from the first variation, but walls of each arena must.
 * @param world The world slice.
 * @param size Its length.
 * @param arena The level number.
 * @param want The variation most of its props name.
 */
static void arena_dress(const uint8_t *world, size_t size, size_t arena, int want)
{
    enum { LEVELS = 5, SETS = 5, INTELLIGENCE = 1, OBJECT_AT = 8, RECORD_AT = 14, MODEL_AT = 14, VARIATION_AT = 18 };
    uint8_t *level_owned = nullptr, *records_owned = nullptr;
    const uint8_t *level = nullptr, *sets = nullptr, *packed = nullptr, *records = nullptr;
    size_t level_size = 0, sets_size = 0, packed_size = 0, records_size = 0, props = 0, dressed = 0, walls = 0, changed = 0;
    static Dress known[32];
    const size_t known_count = dresses(world, size, (size_t)want, known, sizeof known / sizeof *known);
    Test_Check(!inst_world_group_entry(world, size, LEVELS, arena, &level_owned, &level, &level_size) &&
                   !inst_world_pack_section(level, level_size, SETS, &sets, &sets_size) &&
                   !inst_world_pack_section(world, size, INTELLIGENCE, &packed, &packed_size) &&
                   (records = inst_rnc_unpack_block(packed, packed_size, &records_owned, &records_size)) != nullptr,
               "an arena and the prop records unpack");
    for (size_t s = 0; s < inst_world_pack_count(sets, sets_size); ++s) {
        uint8_t *set_owned = nullptr;
        const uint8_t *set = nullptr, *placed = nullptr;
        size_t set_size = 0, placed_size = 0;
        Test_Check(!inst_world_pack_section(sets, sets_size, s, &packed, &packed_size) &&
                       (set = inst_rnc_unpack_block(packed, packed_size, &set_owned, &set_size)) != nullptr,
                   "a set of placed models unpacks");
        if (inst_world_pack_section(set, set_size, 0, &placed, &placed_size)) {
            free(set_owned);
            continue; /* a sector with no placed model */
        }
        /* the records lie in byte planes: byte k of record p is at k times the count plus p */
        const size_t count = (size_t)placed[4] << 24 | (size_t)placed[5] << 16 | (size_t)placed[6] << 8 | placed[7];
        for (size_t p = 0; p < count; ++p) {
            const uint8_t *b = placed + 8 + p, *record = nullptr;
            const size_t object = (size_t)b[OBJECT_AT * count] << 8 | b[(OBJECT_AT + 1) * count];
            const size_t number = (size_t)b[RECORD_AT * count] << 8 | b[(RECORD_AT + 1) * count];
            size_t record_size = 0, models = 0, glb_size = 0;
            Test_Check(!inst_world_pack_section(records, records_size, number, &record, &record_size) && record_size == 40,
                       "a prop names its record");
            const int variation = (int8_t)record[VARIATION_AT];
            ++props;
            dressed += variation == want;
            if (variation != want) continue;
            uint8_t *glb = nullptr;
            char *json, listed[INST_GLB_IMAGE_BYTES], first[INST_GLB_IMAGE_BYTES];
            const uint8_t *bin;
            size_t bin_size;
            Test_Check(!inst_model_variant_count(world, size, object, &models) && models &&
                           !inst_model_build_variant(world, size, object, record[MODEL_AT] % models, &glb, &glb_size),
                       "the model of a prop builds");
            glb_open(glb, glb_size, &json, &bin, &bin_size);
            size_t length = 0;
            while (!variation_of(json, length, listed)) ++length;
            if (length == 10) {
                Test_Check(!variation_of(json, 0, first) && !variation_of(json, (size_t)want, listed), "a wall lists both images");
                bool matched = false;
                for (size_t k = 0; !matched && k < known_count; ++k)
                    matched = !strcmp(first, known[k].first) && !strcmp(listed, known[k].wanted);
                Test_Check(matched, "a wall lists the frame and the palette its texture holds for the variation");
                changed += strcmp(first, listed) != 0;
                ++walls;
            }
            free(json);
            free(glb);
        }
        free(set_owned);
    }
    printf("arena %zu: %zu of %zu props wear variation %d, %zu of them walls of ten, %zu unlike variation 0\n", arena, dressed,
           props, want, walls, changed);
    Test_Check(dressed * 2 > props && walls && changed, "most props of the arena wear its own variation");
    free(records_owned);
    free(level_owned);
}

/**
 * Checks the two colours of every two colour part of the ROM: the model of an object names the colours its material record
 * holds, read here from the record itself, and enough of them have a coloured dark end to be told from a grey picture.
 * @param world The world slice.
 * @param size Its length.
 */
static void material_colours(const uint8_t *world, size_t size)
{
    enum { DUOTONE = 0x400, DUOTONES = 19 };
    size_t objects = 0, found = 0, coloured = 0;
    Test_Check(!inst_model_count(world, size, &objects), "the objects count");
    for (size_t o = 0; o < objects; ++o) {
        size_t variants = 0;
        if (inst_model_variant_count(world, size, o, &variants)) continue;
        for (size_t v = 0; v < variants; ++v) {
            uint8_t *entry_owned = nullptr, *pack_owned = nullptr, *glb = nullptr;
            const uint8_t *entry, *resource, *stream, *pack, *parts;
            size_t entry_size, resource_size, stream_size, pack_size, parts_size, glb_size;
            char *json = nullptr;
            if (inst_world_group_entry(world, size, INST_MODEL_GROUP, o, &entry_owned, &entry, &entry_size)) continue;
            if (!inst_world_pack_section(entry, entry_size, 1, &resource, &resource_size) &&
                !inst_world_pack_section(resource, resource_size, v, &stream, &stream_size) && stream_size > 4 &&
                !memcmp(stream, "RNC", 3) &&
                (pack = inst_rnc_unpack_block(stream, stream_size, &pack_owned, &pack_size)) != nullptr &&
                !inst_world_pack_section(pack, pack_size, 2, &parts, &parts_size)) {
                for (size_t p = 0; p < inst_world_pack_count(parts, parts_size); ++p) {
                    const uint8_t *part, *m;
                    size_t part_size, m_size;
                    char want[96];
                    if (inst_world_pack_section(parts, parts_size, p, &part, &part_size) ||
                        inst_world_pack_section(part, part_size, 0, &m, &m_size) || m_size < 24 || !(m[6] << 8 & DUOTONE))
                        continue;
                    const uint8_t *bin;
                    size_t bin_size;
                    if (!json) {
                        Test_Check(!inst_model_build_variant(world, size, o, v, &glb, &glb_size), "a two colour model builds");
                        glb_open(glb, glb_size, &json, &bin, &bin_size);
                    }
                    snprintf(want, sizeof want, "\"prim\":[%u,%u,%u,%u],\"env\":[%u,%u,%u,%u]", m[12], m[13], m[14], m[15],
                             m[16], m[17], m[18], m[19]);
                    Test_Check(strstr(json, want) != nullptr, "a two colour part keeps both colours of its record");
                    coloured += m[16] != m[17] || m[17] != m[18];
                    ++found;
                }
            }
            free(json);
            free(glb);
            free(pack_owned);
            free(entry_owned);
        }
    }
    printf("two colour parts: %zu, %zu with a coloured dark end\n", found, coloured);
    Test_Check(found == DUOTONES && coloured > DUOTONES / 2, "the ROM holds its nineteen two colour parts");
}

/**
 * Checks how far Turok's arms move towards his chest in his bust. A move past a third of the first one pinches his shoulders.
 */
static void turok_shoulders(void)
{
    const uint64_t turok = 0xF1D019690BF30ACEu;
    static const struct {
        uint32_t bone;
        float inward; /* the way the bone moves across: 1 for the right arm, -1 for the left one */
    } arms[] = {{9, 1.0f}, {10, 1.0f}, {11, -1.0f}, {12, -1.0f}};
    float across[sizeof arms / sizeof *arms] = {0};
    for (size_t i = 0; i < sizeof arms / sizeof *arms; ++i) {
        float delta[3] = {0};
        Test_Check(inst_model_bone_shift(turok, arms[i].bone, delta), "an arm bone of Turok moves");
        across[i] = delta[0] * arms[i].inward;
        Test_Check(across[i] > 0.0f && across[i] <= 3.0f, "Turok's arm stays clear of his chest");
        Test_Check(fabsf(delta[1]) <= 1.0f && fabsf(delta[2]) <= 1.0f, "Turok's arm keeps its height and depth");
    }
    Test_Check(fabsf(across[0] - across[2]) <= 0.1f && fabsf(across[1] - across[3]) <= 0.1f, "Turok's arms move alike");
    float delta[3] = {0};
    Test_Check(!inst_model_bone_shift(turok, 2, delta), "Turok's chest stays");
    Test_Check(!inst_model_bone_shift(turok + 1u, 9, delta), "no other model moves");
}

/**
 * Checks the exporters on generated data. No ROM is read.
 */
static void synthetic_checks(void)
{
    layout_tables();
    model_scale();
    glb_writer();
    vertex_look();
    voice_record();
    song_header();
    cue_table();
    hostile_audio_slice();
    synthetic_exports();
    model_alpha();
    synthetic_ui();
    cursor_export();
    synthetic_archive();
    archive_fonts();
    glyph_trim();
    theme_table();
    bar_pixels();
    turok_shoulders();
}

/**
 * Checks which fighters' busts take a fill, by the vertex and index counts of their models.
 *
 * @param world The world slice.
 * @param size Its length.
 */
static void fighter_fills(const uint8_t *world, size_t size)
{
    static const struct {
        size_t object;
        unsigned corners;
        const char *what;
    } rows[] = {{144, 3 * (563 + 2 * 20), "Turok's arms run on"},
                {141, 3 * (446 + 2 * 5), "Syra's sleeve is closed"},
                {137, 3 * (619 + 2 * 6), "the Lord of the Dead's shoulders are closed"},
                {143, 3 * 686, "Tal Set is as the cartridge has him"},
                {128, 3 * 490, "Adon is as the cartridge has her"}};
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        uint8_t *glb = nullptr;
        size_t glb_size = 0, bin_size;
        char *json;
        const uint8_t *bin;
        Test_Check(!inst_model_build(world, size, rows[i].object, &glb, &glb_size), "a fighter's model");
        glb_open(glb, glb_size, &json, &bin, &bin_size);
        unsigned corners = 0, count;
        for (const char *at = json; (at = strstr(at, "\"componentType\":5123,")) != nullptr; ++at) {
            const char *field = strstr(at, "\"count\":");
            int end = 0; /* set only when the whole accessor matches, so a vertex attribute is not counted */
            if (field && sscanf(field, "\"count\":%u,\"type\":\"SCALAR\"%n", &count, &end) == 1 && end) corners += count;
        }
        if (corners != rows[i].corners) fprintf(stderr, "object %zu draws %u corners\n", rows[i].object, corners);
        Test_Check(corners == rows[i].corners, rows[i].what);
        free(json);
        free(glb);
    }
}

/**
 * Checks the exporters on a real ROM.
 *
 * @param path The path of a big endian USA rev 1 ROM, or empty to use RAGE_TEST_ROM.
 * @return 0 when every check holds, 77 when no ROM is available.
 */
static int rom_checks(const char *path)
{
    if (!path[0]) path = getenv("RAGE_TEST_ROM");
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
    material_colours(rom + 0x50f768, 0x7a0ae8 - 0x50f768);
    fighter_fills(rom + 0x50f768, 0x7a0ae8 - 0x50f768);
    static const struct {
        size_t level;
        int variation;
    } arenas[] = {{0, 8}, {8, 3}, {12, 3}, {27, 8}}; /* Proving Grounds, Prey, Tempered, Hopeless */
    for (size_t i = 0; i < sizeof arenas / sizeof *arenas; ++i)
        arena_dress(rom + 0x50f768, 0x7a0ae8 - 0x50f768, arenas[i].level, arenas[i].variation);
    capture_reset();
    Test_Check(!inst_images_export_boot("export_work", rom, (size_t)size, capture_write), "the logo and rock pictures export");
    const CapturedFile *rock = capture_find("/textures/ui/rock.png");
    const CapturedFile *rock_inset = capture_find("/textures/ui/rock_inset.png");
    Test_Check(rock && rock_inset && !capture_find("/textures/ui/legal.png"), "the rock and its inset export and legal is gone");
    Test_Check(!capture_find("/fonts/font.png") && !capture_find("/data/ui_font_widths.bin"),
               "the boot export writes no sprite 2 menu font");
    const CapturedFile *mfont = capture_find("/fonts/menu_font.png");
    const CapturedFile *mmetrics = capture_find("/data/ui_menu_font.bin");
    Test_Check(mfont && mfont->size > 500 && !memcmp(mfont->bytes, "\x89PNG", 4) && mmetrics && mmetrics->size == 200 &&
                   mmetrics->bytes[198] >= 1 && mmetrics->bytes[198] <= 8 && mmetrics->bytes[194] > 0,
               "archive menu font 0 and its 200 byte metrics export");
    font_fill(mfont);
    printf("menu font: %d banks, line height %d, spacing %d, vertical offset %d\n", mmetrics ? mmetrics->bytes[198] : 0,
           mmetrics ? mmetrics->bytes[194] : 0, mmetrics ? (int8_t)mmetrics->bytes[192] : 0,
           mmetrics ? (int8_t)mmetrics->bytes[196] : 0);
    const CapturedFile *pfont = capture_find("/fonts/prompt_font.png");
    const CapturedFile *pwidths = capture_find("/data/ui_prompt_font.bin");
    Test_Check(pfont && pfont->size > 500 && !memcmp(pfont->bytes, "\x89PNG", 4) && pwidths && pwidths->size == 200 &&
                   pwidths->bytes['P' - 32] == 7 && pwidths->bytes['O' - 32] == 9,
               "archive prompt font 1 and its 200 byte metrics export");
    Test_Check(rock && rock->size > 1000 && !memcmp(rock->bytes, "\x89PNG", 4) && rock->bytes[18] == 0x01 &&
                   rock->bytes[19] == 0x1C,
               "the rock is the 284 pixel wide archive record 1");
    /* The survey probe: the size of every archive texture record, which names the frame, button and highlight candidates. */
    for (size_t record = 0; record < 32; ++record) {
        uint32_t rw = 0, rh = 0;
        uint8_t *pixels = inst_images_archive_texture(rom, (size_t)size, record, &rw, &rh);
        if (pixels) printf("archive record %zu: %u by %u\n", record, rw, rh);
        free(pixels);
    }
    capture_reset();
    free(rom);
    return 0;
}

/**
 * Runs the synthetic checks, or the real ROM checks when an argument is given.
 *
 * @param argc One for the synthetic checks, two for the ROM checks.
 * @param argv The ROM path of rom_checks.
 * @return 0 when every check holds, 77 when the ROM checks have no ROM.
 */
int main(int argc, char **argv)
{
    if (argc > 1) return rom_checks(argv[1]);
    synthetic_checks();
    return 0;
}
