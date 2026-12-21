/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The load time model converter (render/native_model.h) on a model pack built by hand: the vertices a load takes, the
 * bone each keeps, triangles and double triangles, a texture coordinate change that leaves earlier triangles alone, the
 * packs it refuses, the fixed point matrix and the CPU pose. */
#include "render/native_model.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static uint8_t pack[1024];
static size_t pack_at;

static void put_word(size_t at, int32_t v) { memcpy(pack + at, &v, 4); }

/* A pack of sections laid out one after another from offset begin, each 4 byte aligned. */
static size_t lay_pack(size_t begin, const uint8_t *const *sections, const size_t *sizes, int count) {
    size_t head = 4 + ((size_t)count + 1) * 4, at = (head + 3) & ~(size_t)3;
    put_word(begin, count);
    for (int i = 0; i < count; ++i) {
        put_word(begin + 4 + (size_t)i * 4, (int32_t)at);
        memcpy(pack + begin + at, sections[i], sizes[i]);
        at = (at + sizes[i] + 3) & ~(size_t)3;
    }
    put_word(begin + 4 + (size_t)count * 4, (int32_t)at);
    return at;
}

static void record(uint8_t *out, int16_t x, int16_t y, int16_t z, int16_t s, int16_t t, uint8_t shade) {
    memset(out, 0, 16);
    memcpy(out, &x, 2);
    memcpy(out + 2, &y, 2);
    memcpy(out + 4, &z, 2);
    memcpy(out + 8, &s, 2);
    memcpy(out + 10, &t, 2);
    out[12] = out[13] = out[14] = shade;
    out[15] = 255;
}

/* One model of one part: three records, bone 1, a triangle, a texture coordinate change of slot 1, a double triangle. */
static size_t build_model(const uint8_t *commands, size_t command_bytes, size_t records) {
    uint8_t vertices[8 + 16 * 4] = {0};
    for (size_t i = 0; i < records; ++i)
        record(vertices + 8 + i * 16, (int16_t)(i * 10), (int16_t)(i * 20), (int16_t)(i * 30), (int16_t)(i * 32), 0,
               (uint8_t)(i * 50));
    const uint8_t material[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    uint8_t part[256], list[512];
    const uint8_t *part_sections[2] = {material, commands};
    const size_t part_sizes[2] = {sizeof material, command_bytes};
    memset(pack, 0, sizeof pack);
    const size_t part_bytes = lay_pack(0, part_sections, part_sizes, 2);
    memcpy(part, pack, part_bytes);
    memset(pack, 0, sizeof pack);
    const uint8_t *list_sections[1] = {part};
    const size_t list_sizes[1] = {part_bytes};
    const size_t list_bytes = lay_pack(0, list_sections, list_sizes, 1);
    memcpy(list, pack, list_bytes);
    memset(pack, 0, sizeof pack);
    const uint8_t bones[4] = {0};
    const uint8_t *sections[3] = {vertices, bones, list};
    const size_t sizes[3] = {8 + 16 * records, sizeof bones, list_bytes};
    pack_at = lay_pack(0, sections, sizes, 3);
    return pack_at;
}

static void test_decode(void) {
    const uint8_t commands[] = {
        0x40, 0x01,                         /* bone 1 */
        0x20, 0x03,                         /* load 3 records into slots 0, 1, 2 */
        0x80, 0x22,                         /* triangle 0 1 2 */
        0x61, 0x00, 0x00, 0x40, 0x00, 0x80, /* slot 1 st = 64, 128 */
        0x88, 0x20, 0x80, 0x22,             /* triangles 2 1 0 and 0 1 2 */
        0x00};
    const size_t bytes = build_model(commands, sizeof commands, 3);
    N64cModel model = {0};
    check(n64c_model_decode(pack, bytes, &model) == N64C_MODEL_OK, "the model decodes");
    check(model.part_count == 1 && model.parts[0].material_bytes == 8 && model.parts[0].material[0] == 1,
          "the part keeps its material record");
    check(model.vertex_count == 4 && model.records_used == 3, "three loads and one changed copy");
    check(model.index_count == 9 && model.parts[0].index_count == 9, "three triangles");
    const uint32_t want[9] = {0, 1, 2, 2, 3, 0, 0, 3, 2};
    check(model.index_count == 9 && memcmp(model.indices, want, sizeof want) == 0,
          "triangles after the change use the changed copy and the one before keeps the loaded vertex");
    check(model.vertex_count == 4 && model.vertices[1].st[0] == 32 && model.vertices[1].st_final == 0 &&
              model.vertices[3].st[0] == 64 && model.vertices[3].st[1] == 128 && model.vertices[3].st_final == 1 &&
              model.vertices[3].pos[0] == 10,
          "the changed copy has the new st and the old position");
    check(model.bone_count == 2 && model.vertices[0].bone == 1 && model.vertices[3].bone == 1, "vertices keep their bone");
    n64c_model_free(&model);
}

static void test_refusals(void) {
    N64cModel model = {0};
    const uint8_t unloaded[] = {0x80, 0x22, 0x00};
    check(n64c_model_decode(pack, build_model(unloaded, sizeof unloaded, 3), &model) == N64C_MODEL_UNLOADED_SLOT &&
              model.vertices == NULL,
          "a triangle on an empty slot is refused and leaves nothing");
    const uint8_t past[] = {0x20, 0x04, 0x00};
    check(n64c_model_decode(pack, build_model(past, sizeof past, 3), &model) == N64C_MODEL_PAST_RECORDS,
          "a load past the records is refused");
    const uint8_t cut[] = {0x61, 0x00, 0x00};
    check(n64c_model_decode(pack, build_model(cut, sizeof cut, 3), &model) == N64C_MODEL_TRUNCATED,
          "a change that runs off its bytes is refused");
    check(n64c_model_decode(pack, 6, &model) == N64C_MODEL_BAD_PACK, "a pack too short for its offsets is refused");
}

static void test_matrix_and_skin(void) {
    uint32_t words[16] = {0};
    words[0] = 1u << 16;            /* m[0] = 1 */
    words[2] = 1u;                  /* m[5] = 1 */
    words[5] = 1u << 16;            /* m[10] = 1 */
    words[7] = 1u;                  /* m[15] = 1 */
    words[6] = 0xFFFDu << 16;       /* m[12] integer half -3 */
    words[8 + 6] = 0x8000u << 16;   /* m[12] fraction half 0.5 */
    uint8_t rec[64];
    memcpy(rec, words, sizeof rec);
    float m[16];
    n64c_model_matrix_from_fixed(rec, m);
    check(m[0] == 1.0f && m[5] == 1.0f && m[10] == 1.0f && m[15] == 1.0f && m[12] == -2.5f && m[1] == 0.0f,
          "the fixed point record is the matrix");
    N64cModelVertex v[2] = {{{1, 2, 3}, {0, 0}, {0}, 0, 0}, {{4, 5, 6}, {0, 0}, {0}, 7, 0}};
    N64cModel model = {0};
    model.vertices = v;
    model.vertex_count = 2;
    float out[2][3];
    float posed[1][16];
    memcpy(posed[0], m, sizeof m);
    check(n64c_model_skin(&model, (const float (*)[16])posed, 1, out) == 2, "every vertex is posed");
    check(fabsf(out[0][0] + 1.5f) < 1e-6f && out[0][1] == 2.0f && out[0][2] == 3.0f, "a vertex moves by its bone");
    check(out[1][0] == 4.0f && out[1][1] == 5.0f && out[1][2] == 6.0f, "a bone past the frame's keeps the position");
}

int main(void) {
    test_decode();
    test_refusals();
    test_matrix_and_skin();
    if (failures)
        return 1;
    puts("native model: ok");
    return 0;
}
