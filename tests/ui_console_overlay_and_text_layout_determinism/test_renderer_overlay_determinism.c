/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The renderer's console drawer and a HUD notice line slid open and shut at each odd size and tick
 * rate, the finished frame packets digested in fresh processes poisoned 0xA5 and 0x5A. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../test_text.h"
#include "renderer/r_console.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "uco_support.h"

enum { SKIN_QUADS = 6 };

static const char console_text[] = "first line 0123\n\n\001\002\t{|}~\x7f\xff\n"
                                   "a long line that runs far past the right edge of every narrow "
                                   "drawer and keeps going on and on and on\n"
                                   "4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n> map "
                                   "e1m1_\nPAST THE PROMPT ROW\nAND FURTHER";

/* The fake window: the size of the frame being built. */
static UcoSize g_target = {640, 480};

static bool fake_size(uint32_t *w, uint32_t *h) {
    *w = g_target.width;
    *h = g_target.height;
    return true;
}

static bool fake_set_size(uint32_t w, uint32_t h) {
    g_target = (UcoSize){w, h};
    return true;
}

static bool fake_resources(const R_Mesh *resources, size_t keep) {
    (void)resources;
    (void)keep;
    return true;
}

static bool fake_render(const R_CommandList *commands) {
    return R_Validate(commands);
}

static bool fake_present(void) {
    return true;
}

static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) {
    (void)rgb;
    (void)w;
    (void)h;
    return false;
}

static void fake_free_capture(unsigned char *rgb) {
    (void)rgb;
}

/* Field by field: a draw state has padding, which holds whatever the memory held. */
static void hash_state(uint64_t *digest, const R_DrawState *s) {
    const uint32_t words[] = {s->depth_test,     s->depth_write,    s->cull_mode,
                              s->blend_mode,     s->alpha_compare,  s->combiner_mode,
                              s->sampler.wrap_u, s->sampler.wrap_v, s->sampler.filter,
                              s->tile_shift_s,   s->tile_shift_t,   s->two_cycle};
    uco_hash_words(digest, words, sizeof words / sizeof *words);
    uco_hash_floats(digest, &s->alpha_cutoff, 1);
    uco_hash_floats(digest, &s->glyph_shadow_strength, 1);
    uco_hash_floats(digest, s->tint_color, 3);
    uco_hash_floats(digest, &s->tint_amount, 1);
    uco_hash_floats(digest, s->prim_color, 4);
    uco_hash_floats(digest, s->env_color, 4);
    uco_hash_words(digest, s->combine, R_COMBINE_SLOTS);
}

/* The digest of a registered texture, read once: the registry never rewrites the texels it holds.
 */
static uint64_t texture_digest(const R_Texture *t) {
    enum { TEXTURES_MAX = 128 };
    static const uint8_t *seen[TEXTURES_MAX];
    static uint64_t digests[TEXTURES_MAX];
    static size_t count;
    for (size_t i = 0; i < count; ++i)
        if (seen[i] == t->rgba8)
            return digests[i];
    Test_Check(count < TEXTURES_MAX, "the cache holds every texture");
    uint64_t digest = uco_digest_seed;
    uco_hash_u32(&digest, t->width);
    uco_hash_u32(&digest, t->height);
    uco_hash(&digest, t->rgba8, (size_t)t->width * t->height * 4u);
    seen[count] = t->rgba8;
    digests[count++] = digest;
    return digest;
}

static void hash_mesh(uint64_t *digest, const R_Mesh *mesh) {
    for (size_t i = 0; i < mesh->vertex_count; ++i) {
        const R_Vertex *v = &mesh->vertices[i];
        Test_Check(isfinite(v->position[0]) && isfinite(v->position[1]), "a vertex is finite");
        uco_hash_floats(digest, v->position, 3);
        uco_hash_floats(digest, v->color, 4);
        uco_hash_floats(digest, v->uv, 2);
    }
    uco_hash_words(digest, mesh->indices, mesh->index_count);
    for (size_t i = 0; i < mesh->batch_count; ++i) {
        const R_Batch *b = &mesh->batches[i];
        const uint32_t words[] = {b->first_index, b->index_count, b->material_index,
                                  b->draw_state_index};
        uco_hash_words(digest, words, sizeof words / sizeof *words);
        const R_Material *m = &mesh->materials[b->material_index];
        const uint32_t material[] = {m->wrap_u, m->wrap_v, m->filter, m->alpha_mode};
        uco_hash_words(digest, material, sizeof material / sizeof *material);
        if (m->texture_index == R_TEXTURE_NONE) { /* a flat fill */
            uco_hash_u32(digest, R_TEXTURE_NONE);
            continue;
        }
        Test_Check(m->texture_index < mesh->texture_count, "a batch names a texture of the packet");
        const uint64_t texels = texture_digest(&mesh->textures[m->texture_index]);
        uco_hash(digest, &texels, sizeof texels);
    }
}

static size_t hash_packet(uint64_t *digest, const R_FramePacket *packet) {
    size_t quads = 0;
    for (size_t i = 0; i < packet->list.pass_count; ++i) {
        const R_Pass *pass = &packet->list.passes[i];
        const float view[] = {pass->viewport.x, pass->viewport.y, pass->viewport.width,
                              pass->viewport.height};
        uco_hash_floats(digest, view, 4);
        uco_hash_floats(digest, pass->projection.matrix, 16);
        for (size_t k = 0; k < pass->draw_state_count; ++k)
            hash_state(digest, &pass->draw_states[k]);
        if (pass->has_mesh) {
            hash_mesh(digest, &pass->mesh);
            quads += pass->mesh.index_count / 6;
        }
    }
    return quads;
}

/* One frame of the drawer and, over it, the notice line. Answers the quads drawn. */
static size_t frame(R_Console *console, UcoSize size, double now, uint64_t *digest) {
    const R_Viewport whole = {0.0f, 0.0f, (float)size.width, (float)size.height, 0.0f, 1.0f, true};
    static const uint8_t color[4] = {247, 211, 114, 255};
    R_FramePacket packet;
    memset(&packet, 0, sizeof packet);
    g_target = size;
    Test_Check(R_FrameBegin((int)size.width, (int)size.height) == MOTECH_OK &&
                   R_HudBegin(0, &whole) == MOTECH_OK,
               "the frame opens");
    Test_Check(R_ConsoleEmit(console, whole.width, whole.height, now) == MOTECH_OK,
               "the console draws");
    Test_Check(R_HudText("SAVED 100", whole.width * 0.25f, whole.height * 0.75f,
                         whole.height / 240.0f, color) == MOTECH_OK,
               "the notice draws");
    Test_Check(R_HudEnd() == MOTECH_OK && R_FrameEnd(&packet) == MOTECH_OK, "the frame closes");
    Test_Check(R_Validate(&packet.list), "the packet is valid");
    const size_t quads = hash_packet(digest, &packet);
    R_FramePacketFree(&packet);
    return quads;
}

/* The glyph quads of the open drawer: 19 rows, each cut at the last whole column. */
static size_t open_glyphs(UcoSize size) {
    R_ConsoleLayout lay;
    R_ConsoleText text;
    Test_Check(R_ConsoleBuildLayout((float)size.width, (float)size.height, 1.0f, &lay) &&
                   R_ConsoleTextMetrics(&lay, 4, 4, &text),
               "the drawer has metrics");
    size_t glyphs = 0;
    unsigned row = 0;
    float x = text.x0;
    for (const char *p = console_text; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '\n') {
            ++row;
            x = text.x0;
            continue;
        }
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        const float at = x;
        x += text.advance;
        glyphs += row <= R_CONSOLE_ROWS && c > ' ' && c <= '_' && at + text.advance <= text.x1;
    }
    return glyphs;
}

/* Slides open, then shut, at one tick rate. Answers the digest of the settled open frame. */
static uint64_t slide(UcoSize size, unsigned hz, uint64_t *digest) {
    R_Console *console = R_ConsoleOpen();
    Test_Check(console != nullptr, "a console");
    const unsigned frames = hz / 5 + 1; /* a fifth of a second, longer than one slide */
    R_ConsoleSet(true, console_text);
    for (unsigned k = 0; k < frames; ++k)
        (void)frame(console, size, (double)k / hz, digest);
    uint64_t settled = uco_digest_seed;
    const size_t notice = 8;
    const size_t quads = frame(console, size, (double)frames / hz, &settled);
    Test_Check(quads == SKIN_QUADS + 1 + open_glyphs(size) + notice,
               "the skin, the divider, the glyphs that fit and the notice");
    R_ConsoleSet(false, nullptr);
    size_t last = quads;
    for (unsigned k = 1; k <= frames; ++k)
        last = frame(console, size, (double)(frames + k) / hz, digest);
    Test_Check(last == notice && !R_ConsoleWanted(), "shut, only the notice is left");
    R_ConsoleClose(console);
    return settled;
}

/* The surface size of this run. */
static UcoSize g_size;

static uint64_t scenario(void) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_size,
                           .update_resources = fake_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_size};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    const uint8_t texels[8] = {0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f, 0xf0, 0x0f};
    for (unsigned code = 0x21; code <= 0x5f; ++code)
        R_FontRemember(0, code, texels, 4, 4);
    R_FontLanguageSet(0);

    uint64_t digest = uco_digest_seed;
    uint64_t settled = 0;
    for (size_t r = 0; r < UCO_RATE_COUNT; ++r) {
        const uint64_t open = slide(g_size, uco_rates[r], &digest);
        Test_Check(r == 0 || open == settled, "the settled drawer is the same at every tick rate");
        settled = open;
    }
    uco_hash(&digest, &settled, sizeof settled);
    R_PluginShutdown();
    R_FontClear();
    return digest;
}

/* One surface size a run, named as WIDTHxHEIGHT, so each test stays fast. */
int main(int argc, char **argv) {
    Test_Check(argc == 5, "usage: <size> run <fill> <file>, or <size> check <file> <file>");
    bool known = false;
    for (size_t s = 0; s < UCO_SIZE_COUNT; ++s) {
        char name[32];
        Test_Text(name, sizeof name, "%ux%u", uco_sizes[s].width, uco_sizes[s].height);
        if (!strcmp(argv[1], name)) {
            g_size = uco_sizes[s];
            known = true;
        }
    }
    Test_Check(known, "the argument names a surface size of the suite");
    if (strcmp(argv[2], "check") == 0) {
        const uint64_t digest = uco_same_digest(
            argv[3], argv[4], "the frame packets are bit identical whatever memory held before");
        printf("renderer overlay digest %016llx\n", (unsigned long long)digest);
        return 0;
    }
    Test_Check(strcmp(argv[2], "run") == 0, "the mode is run or check");
    uco_poisoned_run((unsigned char)strtoul(argv[3], nullptr, 0), scenario, argv[4]);
    return 0;
}
