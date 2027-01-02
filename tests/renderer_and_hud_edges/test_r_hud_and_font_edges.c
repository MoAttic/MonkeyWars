/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the font cache and layout, the HUD pass on a fake platform, the fade veil at 984 renders over 37 built
 * frames a second, and the menu grade with its edge shadow. */
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "test_check.h"
#include "ui/ui_fade.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { RENDER_HZ = 984, BUILT_HZ = 37 };

/* Four byte, three byte and two byte UTF-8 sequences: U+00E9, U+20AC and U+1F600. */
static const char *const k_wide_text = "\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
static const uint8_t k_texels[8] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
static const uint8_t k_white[4] = {255, 255, 255, 255};

static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = 640;
    *height = 360;
    return true;
}

static bool fake_set_render_size(uint32_t width, uint32_t height) {
    return width == 640 && height == 360;
}

static bool fake_update_resources(const R_Mesh *resources, size_t keep) {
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

static bool fake_capture(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    (void)rgb;
    (void)width;
    (void)height;
    return false;
}

static void fake_free_capture(unsigned char *rgb) {
    (void)rgb;
}

static int layout_count(int language, const char *text, size_t *count) {
    return R_FontLayout(language, text, 0.0f, 0.0f, 1.0f, NULL, 0, count);
}

static void check_font_cache(void) {
    R_FontClear();
    R_FontClear();
    R_FontGlyph glyph;
    Test_Check(R_FontCount() == 0 && !R_FontLookup(0, 'A', &glyph) && !R_FontLookup(0, 'A', NULL),
               "an empty cache holds nothing");
    R_FontRemember(0, 'A', NULL, 8, 2);
    R_FontRemember(0, 'A', k_texels, 0, 2);
    R_FontRemember(0, 'A', k_texels, 8, 0);
    R_FontRemember(0, 'A', k_texels, -8, 2);
    R_FontRemember(0, 'A', k_texels, 8, -2);
    Test_Check(R_FontCount() == 0, "a glyph without texels or size is not kept");

    /* Nine texels take five bytes: the buffer is exactly that long, so a longer read is a sanitizer finding. */
    uint8_t *odd = malloc(5);
    Test_Check(odd != NULL, "texels");
    memset(odd, 0x5A, 5);
    R_FontRemember(0, 'A', odd, 3, 3);
    memset(odd, 0, 5);
    free(odd);
    Test_Check(R_FontLookup(0, 'A', &glyph) && glyph.width == 3 && glyph.height == 3 && glyph.texels[0] == 0x5A &&
                   glyph.texels[4] == 0x5A,
               "the cache keeps its own copy of an odd sized glyph");
    R_FontRemember(0, 'A', k_texels, 8, 2);
    Test_Check(R_FontLookup(0, 'A', &glyph) && glyph.width == 3 && R_FontCount() == 1, "the first copy of a key stays");
    Test_Check(!R_FontLookup(1, 'A', NULL) && !R_FontLookup(-1, 'A', NULL), "a key is a language and a code");

    for (unsigned code = 0x4E00; code < 0x4E00 + 1000; ++code)
        R_FontRemember(-1, code, k_texels, 8, 2);
    Test_Check(R_FontCount() == 1001, "the cache grows with the glyphs drawn");
    for (unsigned code = 0x4E00; code < 0x4E00 + 1000; ++code)
        Test_Check(R_FontLookup(-1, code, &glyph) && glyph.width == 8 && glyph.texels[7] == 0xff,
                   "every glyph survives the growth");
    Test_Check(R_FontLookup(0, 'A', &glyph) && glyph.texels[0] == 0x5A, "the first glyph survives the growth");

    R_FontLanguageSet(-7);
    Test_Check(R_FontLanguage() == -7, "a negative language is kept as set");
    R_FontLanguageSet(0);
    R_FontClear();
    Test_Check(R_FontCount() == 0 && !R_FontLookup(-1, 0x4E00, NULL), "clear forgets every glyph");
}

static void check_font_text(void) {
    R_FontClear();
    size_t count = 99;
    Test_Check(layout_count(0, "", &count) == MOTECH_OK && count == 0, "an empty line needs no glyph");
    Test_Check(layout_count(0, NULL, &count) == MOTECH_ERR_INVALID, "no text is refused");
    Test_Check(R_FontLayout(0, "", 0.0f, 0.0f, 1.0f, NULL, 0, NULL) == MOTECH_ERR_INVALID, "no count is refused");
    Test_Check(layout_count(0, " ", &count) == MOTECH_ERR_NOT_FOUND, "a space needs the digit zero for its width");

    static const char *const control[] = {"\x01", "\t", "\n", "\x1B", "\x7F"};
    for (size_t i = 0; i < sizeof control / sizeof control[0]; ++i)
        Test_Check(layout_count(0, control[i], &count) == MOTECH_ERR_NOT_FOUND,
                   "a control byte the game never drew is refused");
    static const char *const broken[] = {
        "\x80",         "\xBF",         "\xC0\xAF",         "\xC1\x81",     "\xC3",
        "\xE2\x82",     "\xF0\x9F\x98", "\xE0\x80\x80",     "\xED\xA0\x80", "\xF0\x80\x80\x80",
        "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xFE",     "\xFF",
    };
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; ++i) {
        count = 99;
        Test_Check(layout_count(0, broken[i], &count) == MOTECH_ERR_INVALID && count == 99,
                   "bad UTF-8 is refused and the count is left alone");
    }

    R_FontRemember(0, 0xE9, k_texels, 8, 2);
    R_FontRemember(0, 0x20AC, k_texels, 8, 2);
    R_FontRemember(0, 0x1F600, k_texels, 8, 2);
    MoTechGlyphPlace places[3];
    Test_Check(R_FontLayout(0, k_wide_text, 1.0f, 2.0f, 2.0f, places, 3, &count) == MOTECH_OK && count == 3 &&
                   places[0].code == 0xE9 && places[1].code == 0x20AC && places[2].code == 0x1F600,
               "two, three and four byte sequences decode to their code");
    Test_Check(places[2].x == 33.0f && places[2].y == 2.0f && places[2].w == 16.0f && places[2].h == 4.0f,
               "wide codes advance by their cell");

    R_FontRememberCell(2, '0', k_texels, 8, 2, 0);
    R_FontRememberCell(2, 'M', k_texels, 8, 2, -5);
    Test_Check(R_FontLayout(2, "M M", 0.0f, 0.0f, 1.0f, places, 3, &count) == MOTECH_OK && count == 2 &&
                   places[1].x == 12.0f,
               "a cell width of zero or less falls back to the tile and other languages keep M at one cell");

    static const float bad_scales[] = {0.0f, -0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad_scales / sizeof bad_scales[0]; ++i) {
        const float bad = bad_scales[i];
        Test_Check(R_FontLayoutXY(2, "M", 0.0f, 0.0f, bad, 1.0f, places, 3, &count) == MOTECH_ERR_INVALID &&
                       R_FontLayoutXY(2, "M", 0.0f, 0.0f, 1.0f, bad, places, 3, &count) == MOTECH_ERR_INVALID,
                   "a scale not above zero and finite is refused");
    }
    Test_Check(R_FontLayout(2, "M", NAN, 0.0f, 1.0f, places, 3, &count) == MOTECH_ERR_INVALID &&
                   R_FontLayout(2, "M", 0.0f, -INFINITY, 1.0f, places, 3, &count) == MOTECH_ERR_INVALID,
               "an origin that is not finite is refused");
    Test_Check(R_FontLayout(2, "M", 0.0f, 0.0f, 3.0e38f, places, 3, &count) == MOTECH_ERR_INVALID,
               "a glyph wider than a float is refused");
    Test_Check(R_FontLayout(2, "M", -4.0f, -8.0f, 1.0f, places, 0, &count) == MOTECH_ERR_INVALID,
               "no room for the first glyph is refused");
}

/* Ends the open frame and hands back its packet. */
static void end_frame(R_FramePacket *packet) {
    Test_Check(R_FrameEnd(packet) == MOTECH_OK, "the frame ends");
}

static void check_hud_refusals(void) {
    const R_Quad quad = {0.0f, 0.0f, 8.0f, 8.0f, 0.0f, 0.0f, 1.0f, 1.0f};
    Test_Check(R_HudImage(R_TEXTURE_NONE, &quad, k_white, R_BLEND_ALPHA) == MOTECH_ERR_INVALID,
               "an image without a texture is refused");
    Test_Check(R_HudDepthClear() == MOTECH_ERR_CONTRACT, "a depth clear outside a pass is refused");
    Test_Check(R_HudText("1", 0.0f, 0.0f, 1.0f, k_white) == MOTECH_ERR_CONTRACT, "text outside a pass is refused");

    const R_Viewport good = {0.0f, 0.0f, 640.0f, 360.0f, 0.0f, 1.0f, false};
    R_Viewport bad[] = {good, good, good, good, good, good, good, good};
    bad[0].width = 0.0f;
    bad[1].height = -1.0f;
    bad[2].width = NAN;
    bad[3].height = INFINITY;
    bad[4].x = NAN;
    bad[5].y = -INFINITY;
    bad[6].x = 3.0e9f;
    bad[7].width = 3.0e9f;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(R_HudBegin(0, &bad[i]) == MOTECH_ERR_INVALID, "an unusable view is refused");
    Test_Check(R_HudEnd() == MOTECH_ERR_CONTRACT, "a refused view opens no pass");

    Test_Check(R_RegisterTexture(UINT32_MAX, UINT32_MAX, k_white) == R_TEXTURE_NONE &&
                   R_RegisterTexture(0, 1, k_white) == R_TEXTURE_NONE &&
                   R_RegisterTexture(1, 1, NULL) == R_TEXTURE_NONE,
               "an oversized, empty or missing texture is refused");

    R_FramePacket packet = {0};
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(3, &good) == MOTECH_OK,
               "a view not marked enabled opens for any player");
    Test_Check(R_HudFill(0.0f, 0.0f, 1.0f, 1.0f, NULL) == MOTECH_ERR_INVALID, "a fill without a color is refused");
    Test_Check(R_HudImage((R_TextureHandle)0xFFFFFFu, &quad, k_white, R_BLEND_ALPHA) == MOTECH_ERR_NOT_FOUND,
               "an unknown texture is refused");
    Test_Check(R_HudImage((R_TextureHandle)0xFFFFFFu, NULL, k_white, R_BLEND_ALPHA) == MOTECH_ERR_INVALID,
               "an image without a quad is refused");
    R_Quad stretched = quad;
    stretched.v1 = INFINITY;
    Test_Check(R_HudImage((R_TextureHandle)0xFFFFFFu, &stretched, k_white, R_BLEND_ALPHA) == MOTECH_ERR_INVALID,
               "a UV that is not finite is refused");
    Test_Check(R_HudText(NULL, 0.0f, 0.0f, 1.0f, k_white) == MOTECH_ERR_INVALID &&
                   R_HudText("1", 0.0f, 0.0f, 1.0f, NULL) == MOTECH_ERR_INVALID &&
                   R_HudText("1", 0.0f, 0.0f, NAN, k_white) == MOTECH_ERR_INVALID &&
                   R_HudTextXY("1", 0.0f, 0.0f, 1.0f, -1.0f, k_white) == MOTECH_ERR_INVALID &&
                   R_HudText("\xC3\x28", 0.0f, 0.0f, 1.0f, k_white) == MOTECH_ERR_INVALID &&
                   R_HudText("\n", 0.0f, 0.0f, 1.0f, k_white) == MOTECH_ERR_NOT_FOUND,
               "unusable text is refused");
    Test_Check(R_HudText("", 0.0f, 0.0f, 1.0f, k_white) == MOTECH_OK, "empty text draws nothing");
    Test_Check(R_HudEnd() == MOTECH_OK && R_HudEnd() == MOTECH_ERR_CONTRACT, "a pass ends once");
    end_frame(&packet);
    Test_Check(packet.list.pass_count == 0, "refused and empty draws submit no pass");

    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(0, &good) == MOTECH_OK &&
                   R_HudDepthClear() == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "a depth clear of an empty pass");
    end_frame(&packet);
    Test_Check(packet.list.pass_count == 1 && !packet.list.passes[0].has_mesh, "only the clear is submitted");
    R_FramePacketFree(&packet);
}

/* A HUD picture fades through its play with the setting on, beside the same picture standing still. */
static void check_hud_play(void) {
    const R_Quad quad = {0.0f, 0.0f, 8.0f, 8.0f, 0.0f, 0.0f, 1.0f, 1.0f};
    const R_Viewport view = {0.0f, 0.0f, 640.0f, 360.0f, 0.0f, 1.0f, false};
    const uint8_t dark[4] = {9, 9, 9, 255};
    const R_TextureHandle first = R_RegisterTexture(1, 1, k_white), second = R_RegisterTexture(1, 1, dark);
    const R_ImagePlay play = {.images = {first, second, first}, .place = 0.5f, .rate = 1.0f};
    R_ImagePlay still = play, lost = play;
    still.rate = 0.0f;
    lost.images[1] = (R_TextureHandle)0xFFFFFFu;
    for (int on = 0; on < 2; ++on) {
        R_FramePacket packet = {0};
        R_ModelTextureInterpSet(on != 0);
        Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK, "a pass opens");
        Test_Check(R_HudPicturePlay(R_TEXTURE_NONE, &play, &quad, k_white) == MOTECH_ERR_INVALID &&
                       R_HudPicturePlay(first, NULL, &quad, k_white) == MOTECH_ERR_INVALID &&
                       R_HudPicturePlay(first, &still, &quad, k_white) == MOTECH_ERR_INVALID &&
                       R_HudPicturePlay(first, &lost, &quad, k_white) == MOTECH_ERR_NOT_FOUND,
                   "a play with no picture or no clock is refused");
        Test_Check(R_HudPicture(first, &quad, k_white) == MOTECH_OK &&
                       R_HudPicturePlay(first, &play, &quad, k_white) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
                   "a picture stands and one plays");
        end_frame(&packet);
        const R_Mesh *mesh = &packet.list.passes[0].mesh;
        Test_Check(packet.list.pass_count == 1 && mesh->batch_count == (on ? 2u : 1u), "a fade is a batch of its own");
        const R_MaterialImages whole = R_MaterialShown(&mesh->materials[mesh->batches[0].material_index], 0.25f);
        const R_MaterialImages shown =
            R_MaterialShown(&mesh->materials[mesh->batches[mesh->batch_count - 1u].material_index], 0.25f);
        Test_Check(whole.texture == first && whole.share == 0.0f && shown.texture == first &&
                       (on ? shown.next_texture == second && fabsf(shown.share - 0.75f) < 1e-6f : shown.share == 0.0f),
                   "the play fades with the setting alone");
        R_FramePacketFree(&packet);
    }
    R_ModelTextureInterpSet(false);
}

static void check_hud_views(void) {
    static const float sizes[][2] = {{1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const float w = sizes[i][0], h = sizes[i][1];
        const R_Viewport view = {0.5f, 0.25f, w, h, 0.0f, 1.0f, true};
        R_FramePacket packet = {0};
        Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK, "a view opens");
        Test_Check(R_HudFill(w * 0.25f, h * 0.25f, w * 0.75f, h * 0.75f, k_white) == MOTECH_OK, "a centred fill");
        Test_Check(R_HudEnd() == MOTECH_OK, "the pass ends");
        end_frame(&packet);
        Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.vertex_count == 4, "one quad");
        const R_Pass *pass = &packet.list.passes[0];
        Test_Check(pass->scissor.x == 0 && pass->scissor.y == 0 && pass->scissor.width == (uint32_t)w &&
                       pass->scissor.height == (uint32_t)h,
                   "a view with a fractional origin covers as many pixels as it is wide and tall");
        const R_Vertex *v = pass->mesh.vertices;
        Test_Check(fabsf(v[0].position[0] + 0.5f) < 1e-6f && fabsf(v[0].position[1] - 0.5f) < 1e-6f &&
                       fabsf(v[2].position[0] - 0.5f) < 1e-6f && fabsf(v[2].position[1] + 0.5f) < 1e-6f,
                   "view pixels map to clip space by the view size");
        R_FramePacketFree(&packet);
    }
}

/* Draws the wide text in one color and returns the shadow strength of its draw state. */
static float text_shadow(const uint8_t rgba[4]) {
    const R_Viewport view = {0.0f, 0.0f, 640.0f, 360.0f, 0.0f, 1.0f, true};
    R_FramePacket packet = {0};
    Test_Check(R_FrameBegin(640, 360) == MOTECH_OK && R_HudBegin(0, &view) == MOTECH_OK &&
                   R_HudText(k_wide_text, 0.0f, 0.0f, 1.0f, rgba) == MOTECH_OK && R_HudEnd() == MOTECH_OK,
               "non-ASCII text draws");
    end_frame(&packet);
    Test_Check(packet.list.pass_count == 1 && packet.list.passes[0].mesh.vertex_count == 12, "a quad for each glyph");
    const R_Pass *pass = &packet.list.passes[0];
    const float shadow = pass->draw_states[pass->mesh.batches[0].draw_state_index].glyph_shadow_strength;
    R_FramePacketFree(&packet);
    return shadow;
}

static void check_hud_text_colors(void) {
    R_FontLanguageSet(0);
    const uint8_t black[4] = {0, 0, 0, 255};
    const uint8_t clear[4] = {255, 255, 255, 0};
    Test_Check(fabsf(text_shadow(k_white) - 0.28f) < 1e-6f, "bright text casts a shadow");
    Test_Check(text_shadow(black) == 0.0f, "black text casts none");
    Test_Check(text_shadow(clear) == 0.0f, "clear text casts none");
}

typedef struct {
    int quads;
    int status;
    MoTechQuad last;
} Recorder;

static int record_quad(void *self, const MoTechQuad *quad) {
    Recorder *recorder = self;
    recorder->quads++;
    recorder->last = *quad;
    return recorder->status;
}

/* The alpha of the veil one render draws, 0 when it draws nothing. */
static int veil_alpha(void) {
    Recorder recorder = {.status = MOTECH_OK};
    const MoTechRendererApi api = {.self = &recorder, .draw_quad = record_quad};
    Test_Check(UI_FadeEmit(&api, 1337.0f, 777.0f) == MOTECH_OK && recorder.quads <= 1, "one veil at most");
    return recorder.quads ? recorder.last.color.a : 0;
}

static void check_fade_rates(void) {
    UI_FadeReset();
    UI_FadeBuilt(0);
    int built = 0;
    int last = 0;
    for (int render = 0; render <= RENDER_HZ; ++render) {
        const int due = render * BUILT_HZ / RENDER_HZ;
        while (built < due) {
            ++built;
            UI_FadeBuilt((uint8_t)(built * 6));
        }
        UI_FadePhaseSet((double)(render * BUILT_HZ % RENDER_HZ) / RENDER_HZ);
        const int alpha = veil_alpha();
        Test_Check(alpha >= last && alpha - last <= 1, "the veil climbs smoothly between the built frames");
        last = alpha;
    }
    Test_Check(built == BUILT_HZ && last == (BUILT_HZ - 1) * 6, "the veil runs one built frame behind");

    int up = 0, down = 255;
    for (int render = 0; render <= RENDER_HZ; ++render) {
        const double phase = (double)render / RENDER_HZ;
        const int rising = UI_FadeAlphaAt(0, 255, phase), falling = UI_FadeAlphaAt(255, 0, phase);
        Test_Check(rising >= up && falling <= down && abs(rising + falling - 255) <= 1,
                   "both ramps are monotonic and mirror each other");
        up = rising;
        down = falling;
    }
    Test_Check(up == 255 && down == 0, "both ramps reach their ends");
    Test_Check(UI_FadeAlphaAt(10, 200, -INFINITY) == 10 && UI_FadeAlphaAt(10, 200, INFINITY) == 200 &&
                   UI_FadeAlphaAt(10, 200, -0.0) == 10,
               "an infinite phase is held to the ends");
}

static void check_fade_emit(void) {
    Recorder recorder = {.status = MOTECH_OK};
    MoTechRendererApi api = {.self = &recorder, .draw_quad = record_quad};
    UI_FadeReset();
    UI_FadeReset();
    Test_Check(UI_FadeEmit(&api, 640.0f, 360.0f) == MOTECH_OK && recorder.quads == 0, "no built frame, no veil");
    UI_FadeBuilt(200);
    UI_FadePhaseSet(NAN);
    Test_Check(veil_alpha() == 200, "the first built frame has no ramp to start from");

    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(UI_FadeEmit(&api, bad[i], 360.0f) == MOTECH_ERR_INVALID &&
                       UI_FadeEmit(&api, 640.0f, bad[i]) == MOTECH_ERR_INVALID,
                   "a target without a finite size is refused");
    Test_Check(UI_FadeEmit(NULL, 640.0f, 360.0f) == MOTECH_ERR_INVALID, "no renderer is refused");
    api.draw_quad = NULL;
    Test_Check(UI_FadeEmit(&api, 640.0f, 360.0f) == MOTECH_ERR_INVALID && recorder.quads == 0,
               "a renderer without quads is refused");
    api.draw_quad = record_quad;
    Test_Check(UI_FadeEmit(&api, 20000.0f, 10984.0f) == MOTECH_OK && recorder.quads == 1 &&
                   recorder.last.dst.w == 20000.0f && recorder.last.dst.h == 10984.0f && recorder.last.color.r == 0,
               "the black veil covers a huge target");
    recorder.status = MOTECH_ERR_UNSUPPORTED;
    Test_Check(UI_FadeEmit(&api, 419.0f, 1999.0f) == MOTECH_ERR_UNSUPPORTED, "the renderer status comes through");
    UI_FadeReset();
}

int main(void) {
    const R_HostSys sys = {.present = fake_present,
                           .capture_to_memory = fake_capture,
                           .free_capture = fake_free_capture,
                           .render_target_size = fake_render_target_size,
                           .update_resources = fake_update_resources,
                           .render = fake_render,
                           .set_render_size = fake_set_render_size};
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    check_font_cache();
    check_font_text();
    check_hud_refusals();
    check_hud_play();
    check_hud_views();
    check_hud_text_colors();
    check_fade_rates();
    check_fade_emit();
    R_PluginShutdown();
    R_PluginShutdown();
    R_FontClear();
    return 0;
}
