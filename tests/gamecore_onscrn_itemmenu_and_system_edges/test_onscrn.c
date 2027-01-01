/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The on screen units: movers, status bars, sprite resources, tile grids and game text. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "COMMON/CHANNEL.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "COMMON/HUD_FIT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/FRAME_RATE_HUD.H"
#include "test_edges.h"
#include "test_onscrn_data.h"
#include "ui/hud.h"

s32 g_hudReferenceViewportWidth = 480;
s32 g_hudReferenceViewportHeight = 360;
s32 g_creditsTextDrawingEnabled;
struct FontStyle g_tutorialStatusBars;
Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
s32 g_screenImageResourcesEnabled;
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];
void *g_onScreenFontTexture;
u8 g_onScreenFontTextureStorage[144];
float g_onscreenDefaultTextScale = 1.0f;
float g_hudStatusBarTextScale = 0.7f;

static int s_cinema, s_modeThirteen = 1, s_screenMode = 1, s_sceneActive, s_missingFont;

int Cinema_IsSequenceInWindow(void) {
    return s_cinema;
}
s32 IsModeThirteen(void) {
    return s_modeThirteen;
}
s32 Frontend_GetScreenMode(void) {
    return s_screenMode;
}
bool G_FrontendActive(void) {
    return true;
}
void Geometry_InvalidateMaterialKeys(void) {}
void TextLoad_ResetTextureCache(void) {}
float Menu_GetGlyphAdvance(int c, unsigned char next, float sx, float sy) {
    (void)c;
    (void)next;
    (void)sy;
    return sx * 0.5f;
}
void *Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra) {
    (void)world;
    (void)flags;
    (void)extra;
    g_record.resource = id;
    return g_resourceTable ? (void *)&g_resourceTable : NULL;
}
void Cache_UnlockResource(void *context, void *resource) {
    (void)context;
    (void)resource;
    ++g_record.unlocks;
}
bool UI_SceneActive(void) {
    return s_sceneActive;
}
size_t R_FontMissingGlyphs(int language, char *out, size_t cap) {
    (void)language;
    Test_Text(out, cap, "%s", s_missingFont ? "0A" : "");
    return s_missingFont ? 2u : 0u;
}

void Onscrn_WarmFontCache(f32 screenWidth, f32 screenHeight);
s32 OnScreen_StartMoverScript(void *widget, s32 *script);
void OnScreen_UpdateMoverScript(COverlay *mover);
void OnScreen_InitMover(void *mover, s16 x, s16 y);
s32 OnScreen_StartFirstStatusBar(void *storage, void *owner, void *target);
void OnScreen_StartSecondStatusBar(void *storage, void *owner, void *target);
void OnScreen_SetFirstBarTarget(char *object, int value);
void OnScreen_SetSecondBarTarget(void *object, int value);
void OnScreen_DrawStatusBar(Hud *hud, s32 which);
void OnScreen_DrawStatusBars(void *hud);
void OnScreen_DrawBevelBox(s32, s32, s32, s32, s32, s32, s32, s32, s32, s32);
void OnScreen_DrawSpriteNumber(s32, f32, f32, f32, f32, s32, s32, s32, u32);
s32 OnScreen_DrawSpriteResource(s32, s32, f32, f32, f32, f32, s32, u32);
void OnScreen_DrawFlareSpriteNative(s32, s16, s16, f32, f32, const u8 env[4]);
void OnScreen_DrawFlashCorner(s32 index, const HudCorner *corner, u32 tint);
void OnScreen_LoadFontTexture(void);
u8 *OnScreen_GetFontTexture(void);
void OnScreen_GetImageDimensions(s32, s32, s32 *, s32 *);
void OnScreen_DrawTextGlyphs(u8 *, f32, f32, f32, f32, s32, s32, s32);
void OnScreen_DrawTextWithShadow(u8 *, f32, f32, f32, f32, s32, s32, s32);
void OnScreen_DrawMaskedTileGrid(u16 *, s16, s32);
void OnScreen_DrawScaledMaskedTileGrid(u16 *, f32, f32, f32, f32);
void Pickup_DrawIntensityTileGrid(u16 *, s16, s32);
void Pickup_DrawScaledIntensityTileGrid(u16 *, f32, f32, f32, f32);
void Pickup_BuildByteLookup(int, unsigned char *, int, unsigned char *);
void Pickup_SetupPickupText(void);
void Text_RememberGlyph(void *, s32, int, int);
void Text_RememberGlyphCell(void *, s32, int, int, int);
void Text_DrawTileGrid(void *, s32, s32, s16, f32, f32, s32);

enum { TICK_RATES = 3 };
static const int k_rates[TICK_RATES] = {1, 37, 984};

static void movers(void) {
    COverlay m;
    memset(&m, 0, sizeof m);
    OnScreen_InitMover(&m, INT16_MIN, INT16_MAX);
    Test_Check(m.x == -32768.0f && m.y == 32767.0f && m.handle == -1 && m.state == 0,
               "a mover starts at rest");

    s32 place[] = {1, INT32_MAX, INT32_MIN, 6};
    OnScreen_StartMoverScript(&m, place);
    Test_Check(m.state == 0 && m.script == NULL && m.x == 2147483647.0f && m.y == -2147483648.0f,
               "huge script places are stored and the script stops");

    s32 unknown[] = {INT32_MIN};
    OnScreen_StartMoverScript(&m, unknown);
    Test_Check(m.state == 1 && m.script == NULL, "an unknown command rests the mover");
    OnScreen_StartMoverScript(&m, NULL);
    Test_Check(m.state == 1, "no script rests the mover");

    s32 wait[] = {2, 37, 6};
    OnScreen_StartMoverScript(&m, wait);
    for (int tick = 0; tick < 37; ++tick) {
        OnScreen_UpdateMoverScript(&m);
    }
    Test_Check(m.state == 3, "a wait lasts its ticks");
    OnScreen_UpdateMoverScript(&m);
    Test_Check(m.state == 0, "a finished wait runs the next command");
    s32 negative[] = {2, INT32_MIN + 1, 6};
    OnScreen_StartMoverScript(&m, negative);
    OnScreen_UpdateMoverScript(&m);
    Test_Check(m.state == 0, "a negative wait is over on the next tick");

    s32 glide[] = {3, 100, -100, 2, 6};
    OnScreen_InitMover(&m, 0, 0);
    OnScreen_StartMoverScript(&m, glide);
    for (int tick = 0; tick < 984; ++tick) {
        OnScreen_UpdateMoverScript(&m);
    }
    Test_Check(m.state == 0 && m.x == 100.0f && m.y == -100.0f,
               "a glide ends exactly on its target");

    static const s32 refs[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    for (size_t i = 0; i < sizeof refs / sizeof refs[0]; ++i) {
        g_hudReferenceViewportWidth = refs[i][0];
        g_hudReferenceViewportHeight = refs[i][1];
        for (s32 op = 4; op <= 5; ++op) {
            s32 fly[] = {op, 65536, 6};
            OnScreen_InitMover(&m, 0, 0);
            OnScreen_StartMoverScript(&m, fly);
            int ticks = 0;
            while (m.state != 0 && ticks < 1000) {
                OnScreen_UpdateMoverScript(&m);
                ++ticks;
            }
            const f32 limit = (f32)((op == 4 ? refs[i][1] : refs[i][0]) + 96);
            Test_Check(m.state == 0 && m.active == 0 && (op == 4 ? m.y : m.x) > limit,
                       "a flying mover leaves the viewport and stops");
        }
    }
    g_hudReferenceViewportWidth = 480;
    g_hudReferenceViewportHeight = 360;
}

static void status_bars(void) {
    Hud hud;
    GameplayCamera camera;
    memset(&hud, 0, sizeof hud);
    memset(&camera, 0, sizeof camera);
    camera.viewHeight = 360.0f;
    g_gameSession.players[0].active.head = (void *)&camera;
    g_gameSettings.hudFade = 255;
    static u8 label[] = "AB";

    OnScreen_StartFirstStatusBar(&hud, NULL, label);
    OnScreen_StartSecondStatusBar(&hud, &camera, label);
    Test_Check(hud.bars[0].enabled == 0 && hud.bars[1].enabled == 1 && hud.bars[0].target == 100,
               "a bar is on only with an owner");
    Test_Check(hud.bars[0].mover.x == 10.0f && hud.bars[0].mover.y == 20.0f,
               "the start script places the bar");

    g_screenImageResourcesEnabled = 0;
    g_resourceTable = NULL;
    hud.bars[0].mover.state = 1;
    hud.bars[0].mover.handle = -1;
    Test_Frame(480, 360);
    OnScreen_DrawStatusBar(&hud, 1);
    Test_Check(hud.bars[0].mover.handle == 7, "the shown amount climbs by eight");
    OnScreen_SetFirstBarTarget((char *)&hud, 50);
    for (int tick = 0; tick < 37; ++tick) {
        OnScreen_DrawStatusBar(&hud, 1);
    }
    Test_Check(hud.bars[0].mover.handle == 50, "the shown amount stops on the target");
    Test_Check(g_record.fill[0] == 90 && g_record.fill[2] == 234 && g_record.fill[1] == 60 &&
                   g_record.fill[3] == 66 && g_record.color[3] == 180,
               "half a bar fills half of its span");
    OnScreen_SetFirstBarTarget((char *)&hud, -1000);
    for (int tick = 0; tick < 984; ++tick) {
        OnScreen_DrawStatusBar(&hud, 1);
    }
    Test_Check(hud.bars[0].mover.handle == -1000,
               "the shown amount walks down to a negative target");
    Test_Reset();
    OnScreen_DrawStatusBar(&hud, 1);
    Test_Check(g_record.fills == 0, "a negative amount fills nothing");

    OnScreen_SetSecondBarTarget(&hud, 3);
    hud.bars[1].mover.state = 1;
    hud.bars[1].mover.handle = 0;
    OnScreen_DrawStatusBar(&hud, 2);
    Test_Check(hud.bars[1].mover.handle == 3, "a short step does not pass the target");

    Test_Reset();
    OnScreen_DrawStatusBar(&hud, 0);
    OnScreen_DrawStatusBar(&hud, INT32_MIN);
    OnScreen_DrawStatusBar(&hud, 3);
    s_cinema = 1;
    OnScreen_DrawStatusBar(&hud, 2);
    s_cinema = 0;
    s_modeThirteen = 0;
    OnScreen_DrawStatusBar(&hud, 2);
    s_modeThirteen = 1;
    Test_Check(g_record.fills == 0, "an unknown gauge, a cinema or another mode draws nothing");
    OnScreen_DrawStatusBars(&hud);
    Test_Check(g_record.fills == 1, "only the enabled bar draws");

    Test_Reset();
    OnScreen_DrawBevelBox(-100, -100, -1, -1, 4, 0, 255, 255, 255, 255);
    Test_Check(g_record.fills == 0, "a box left of the screen draws nothing");
    OnScreen_DrawBevelBox(10, 10, 20, 20, 2, 0, 200, 100, 50, 255);
    Test_Check(g_record.fills == 5 && g_record.color[0] == 100 && g_record.color[1] == 50,
               "a box is a face and four shaded edges");
    OnScreen_DrawBevelBox(10, 10, 20, 20, 0, 1, -1, INT32_MIN, INT32_MAX, 257);
    Test_Check(g_record.fills == 6 && g_record.color[0] == 255 && g_record.color[1] == 0 &&
                   g_record.color[3] == 1,
               "a box with no border is its face, with colours and alpha taken by their low byte");
    Test_FrameEnd();
}

/** The label and the caps of a gauge keep the shape of their art on every target, in both kinds of screen mode and in every
 * split. A label with a width of its own was a third too wide in the low resolution mode and twice as wide in a split. */
static void status_bar_shape(void) {
    static const struct {
        uint32_t width, height;
    } k_targets[] = {{640, 480}, {1920, 1080}, {3440, 1440}, {1080, 1920}};
    static const f32 k_shares[] = {1.0f, 0.5f, 1.0f / 3.0f};
    static GameplayCamera camera;
    static u8 label[] = "ADON";
    TestImage *image = TestImage_Intensity(2, 1);
    void *const head = g_gameSession.players[0].active.head;
    g_gameSession.players[0].active.head = (void *)&camera;
    g_gameSettings.hudFade = 255;
    g_screenImageResourcesEnabled = 1;
    g_resourceTable = image->table;
    for (size_t t = 0; t < sizeof k_targets / sizeof k_targets[0]; ++t) {
        for (size_t s = 0; s < sizeof k_shares / sizeof k_shares[0]; ++s) {
            for (int mode = 0; mode < 2; ++mode) {
                Hud hud = {0};
                camera.viewHeight = 360.0f * k_shares[s];
                s_screenMode = mode;
                for (int bar = 0; bar < 2; ++bar) {
                    hud.bars[bar].label = label;
                    hud.bars[bar].target = hud.bars[bar].mover.handle = 100;
                    hud.bars[bar].mover.state = 1;
                }
                Test_Frame(k_targets[t].width, k_targets[t].height);
                const f32 unit = Hud_FitUnit((f32)k_targets[t].width / 480.0f, (f32)k_targets[t].height / 360.0f, 480, 360);
                const f32 scale = k_shares[s] * (mode == 0 ? 0.75f : 1.0f) * unit;
                for (int bar = 0; bar < 2; ++bar) {
                    Test_Reset();
                    hud.bars[bar].enabled = 1;
                    hud.bars[1 - bar].enabled = 0;
                    OnScreen_DrawStatusBars(&hud);
                    Test_Check(g_record.texts == 1 && strcmp(g_record.text, "ADON") == 0, "a gauge draws its label");
                    Test_Check(fabsf(g_record.textScaleY - 0.4f * scale) < 0.001f, "the label is as tall as its gauge asks");
                    Test_Check(fabsf(g_record.textScaleX - g_record.textScaleY) < 0.001f, "the label is not stretched");
                    Test_Check(g_record.images == (bar == 0 ? 2 : 0), "the first gauge alone has caps");
                    if (bar == 0) {
                        const f32 wide = g_record.quad[2] - g_record.quad[0], tall = g_record.quad[3] - g_record.quad[1];
                        Test_Check(fabsf(wide - 8.0f * scale) < 0.01f && fabsf(tall - 3.0f * scale) < 0.01f,
                                   "a cap of 8 by 2 texels is drawn 8 by 3");
                        Test_Check(fabsf(g_record.quad[0] - g_record.fill[2] - 3.0f * scale) < 0.01f,
                                   "the right cap stands off the bar by its share");
                    }
                }
                Test_FrameEnd();
            }
        }
    }
    s_screenMode = 1;
    g_screenImageResourcesEnabled = 0;
    g_resourceTable = NULL;
    g_gameSession.players[0].active.head = head;
    TestImage_Free(image);
}

static void sprites(void) {
    s32 width = -7, height = -7;
    g_screenImageResourcesEnabled = 0;
    OnScreen_GetImageDimensions(1, 0, &width, &height);
    Test_Check(width == -7 && height == -7, "with resources off the outputs are left alone");
    g_screenImageResourcesEnabled = 1;
    g_resourceTable = NULL;
    OnScreen_GetImageDimensions(1, 0, &width, &height);
    Test_Check(width == -7 && height == -7, "a missing resource leaves the outputs alone");
    Test_Check(OnScreen_DrawSpriteResource(1, 0, 0, 0, 1, 1, 1, 0xffffffffu) == 0,
               "a missing sprite reports zero");

    TestImage *image = TestImage_Intensity(2, 1);
    TestImage *colour = TestImage_Colour(2, 2);
    g_resourceTable = image->table;
    Test_Frame(480, 360);
    OnScreen_GetImageDimensions(1, 0, &width, &height);
    Test_Check(width == 8 && height == 2, "the dimensions are those of the whole image");
    OnScreen_GetImageDimensions(1, INT32_MAX, &width, &height);
    Test_Check(width == 8, "a huge frame index wraps into the table");
    Test_Check(OnScreen_DrawSpriteResource(1, 0, 0, 0, 2, 3, 0, 0xffffffffu) == 1 &&
                   g_record.images == 1,
               "an intensity sprite draws its tiles as one picture");
    Test_Check(g_record.quad[0] == 0 && g_record.quad[2] == 8 && g_record.quad[3] == 2 &&
                   g_record.textureWidth == 8 && g_record.textureHeight == 2,
               "an unscaled sprite ignores its scale");

    Test_Reset();
    const u8 env[4] = {1, 2, 3, 255};
    OnScreen_DrawFlareSpriteNative(1, 0, 0, 1, 1, env);
    Test_Check(g_record.images == 2 && g_record.unlocks == 1 && g_record.color[2] == 3,
               "a flare draws its tiles");
    OnScreen_DrawFlareSpriteNative(1, INT16_MIN, INT16_MAX, NAN, 1, env);
    Test_Check(g_record.images == 2, "a flare with a not a number scale draws nothing");

    Test_Reset();
    static const HudCorner corner = {0, 0, 1, 1, 0, 0, 480, 360, 0};
    OnScreen_DrawFlashCorner(0, &corner, 0xffffffffu);
    Test_Check(g_record.images == 2 && g_record.unlocks == 1, "a flash corner draws its coverage");

    Test_Reset();
    static const HudCorner ending = {480, 0, 1, 1, 0, 0, 480, 360, 1};
    OnScreen_DrawFlashCorner(0, &ending, 0xffffffffu);
    Test_Check(g_record.images == 2 && g_record.quad[2] == 480, "a right corner ends its art on the side of the view");

    Test_Reset();
    void *const handle = (void *)&g_resourceTable;
    Text_DrawTileGrid(handle, 0, INT16_MAX, INT16_MIN, 1, 1, 1);
    Text_DrawTileGrid(NULL, 0, 0, 0, 1, 1, 1);
    Text_RememberGlyph(handle, 0, 1, 'A');
    Text_RememberGlyphCell(NULL, 0, 1, 'A', 12);
    Test_Check(g_record.images == 1 && g_record.cells == 1,
               "a missing handle draws and remembers nothing");

    Test_Reset();
    g_resourceTable = colour->table;
    OnScreen_DrawSpriteResource(1, 0, 0, 0, 1, 1, 1, 0xffffffffu);
    Test_Check(g_record.images == 1 && g_record.textureWidth == 8 && g_record.textureHeight == 4,
               "a colour sprite draws its rows and columns as one picture");
    OnScreen_DrawFlareSpriteNative(1, 0, 0, 1, 1, env);
    Text_RememberGlyph(handle, 0, 1, 'A');
    Test_Check(g_record.images == 1 && g_record.cells == 0,
               "a colour image is neither a flare nor a glyph");

    TestImage *font = TestImage_Font();
    g_resourceTable = font->table;
    OnScreen_LoadFontTexture();
    Test_Check(OnScreen_GetFontTexture() != NULL && OnScreen_GetFontTexture()[143] == 143,
               "the font texture is copied past its header");
    g_resourceTable = NULL;
    OnScreen_LoadFontTexture();
    Test_Check(OnScreen_GetFontTexture() == NULL, "a missing font leaves no texture");
    Test_FrameEnd();
    TestImage_Free(image);
    TestImage_Free(colour);
    TestImage_Free(font);
}

/* A two by two intensity grid whose tiles each hold one level of their own, so every texel of the picture names the
 * tile it came from. */
static void sprite_picture(void) {
    TestImage *image = TestImage_Intensity(2, 2);
    /* One table row and its count before the grid, then the grid header and each tile's size before its texels. */
    uint8_t *tiles = image->table + 16 + 8;
    for (int i = 0; i < 4; ++i) {
        memset(tiles + (size_t)i * (8u + TILE_AREA / 2u) + 8, (i + 1) * 0x11, TILE_AREA / 2u);
    }
    g_resourceTable = image->table;
    Test_Frame(480, 360);
    Test_Reset();
    OnScreen_DrawSpriteResource(1, 0, 0, 0, 1, 1, 1, 0xffffffffu);
    Test_Check(g_record.images == 1 && g_record.textures == 1, "a grid uploads one texture");
    Test_Check(g_record.pictures == 1, "a grid draws as a whole picture, which the three point filter leaves alone");
    for (size_t y = 0; y < (size_t)2 * TILE_H; ++y) {
        for (size_t x = 0; x < (size_t)2 * TILE_W; ++x) {
            const size_t tile = y / TILE_H * 2 + x / TILE_W;
            Test_Check(g_record.texels[(y * 2 * TILE_W + x) * 4] == (tile + 1) * 17,
                       "each tile lands at its place in the picture");
        }
    }
    Test_FrameEnd();
    g_resourceTable = NULL;
    TestImage_Free(image);
}

static void sprite_numbers(void) {
    TestImage *digits = TestImage_Digits();
    g_resourceTable = digits->table;
    Test_Frame(480, 360);
    static const struct {
        s32 value, minDigits, draws;
    } k_cases[] = {{0, 0, 1},         {0, 4, 4},         {9999, 0, 4}, {-9999, 4, 5},
                   {10000, 0, 0},     {-10000, 0, 0},    {1, -1, 0},   {1, 5, 0},
                   {INT32_MIN, 0, 0}, {INT32_MAX, 0, 0}, {-1, 0, 2},   {7, 2, 2}};
    for (size_t i = 0; i < sizeof k_cases / sizeof k_cases[0]; ++i) {
        for (int right = 0; right < 2; ++right) {
            Test_Reset();
            OnScreen_DrawSpriteNumber(k_cases[i].value, 100, 100, 1, 1, 1, right,
                                      k_cases[i].minDigits, 0xffffffffu);
            Test_Check(g_record.images == k_cases[i].draws,
                       "a counter draws its sign and digits or nothing");
        }
    }
    Test_Reset();
    OnScreen_DrawSpriteNumber(8, 100, 100, 0, 1, 1, 0, 0, 0xffffffffu);
    OnScreen_DrawSpriteNumber(8, 100, 100, 1, -INFINITY, 1, 0, 0, 0xffffffffu);
    Test_Check(g_record.images == 0, "a counter with no size draws nothing");
    OnScreen_DrawSpriteNumber(1, 100, 100, -5, -5, 0, 1, 0, 0xffffffffu);
    Test_Check(g_record.images == 1 && fabsf(g_record.quad[0] - 90.9f) < 0.01f,
               "an unscaled one advances seven tenths of a digit");
    Test_FrameEnd();
    g_resourceTable = NULL;
    TestImage_Free(digits);
}

static void tile_grids(void) {
    TestGrid *colour = TestGrid_Make(2, 2, 1);
    TestGrid *intensity = TestGrid_Make(2, 2, 0);
    TestGrid *empty = TestGrid_Make(0, 0, 0);
    Test_Frame(480, 360);
    OnScreen_DrawMaskedTileGrid(colour->words, 0, 0);
    Test_Check(g_record.images == 4 && g_record.quad[0] == 4 && g_record.quad[1] == 2,
               "a masked grid walks rows");
    OnScreen_DrawScaledMaskedTileGrid(colour->words, 1, 1, 2, 2);
    Test_Check(g_record.images == 8 && g_record.quad[0] == 9 && g_record.quad[1] == 5,
               "a scaled grid walks rows");
    Pickup_DrawIntensityTileGrid(intensity->words, INT16_MIN, INT32_MAX / 2);
    Pickup_DrawScaledIntensityTileGrid(intensity->words, 0, 0, 1, 1);
    Test_Check(g_record.images == 16, "intensity grids draw every tile");
    OnScreen_DrawScaledMaskedTileGrid(colour->words, 0, 0, NAN, -1);
    OnScreen_DrawMaskedTileGrid(empty->words, 0, 0);
    OnScreen_DrawScaledMaskedTileGrid(empty->words, 0, 0, 1, 1);
    Pickup_DrawIntensityTileGrid(empty->words, 0, 0);
    Pickup_DrawScaledIntensityTileGrid(empty->words, 0, 0, 1, 1);
    Test_Check(g_record.images == 16, "an empty grid or a hostile scale draws nothing");
    Test_FrameEnd();
    free(colour);
    free(intensity);
    free(empty);

    unsigned char table[256];
    unsigned char pairs[] = {0, 1, 255, 2, 0, 3};
    Pickup_BuildByteLookup(0, pairs, 3, table);
    Test_Check(table[0] == 3 && table[255] == 2 && table[1] == 0xFF, "the last pair of a key wins");
    Pickup_BuildByteLookup(INT32_MIN, NULL, INT32_MIN, table);
    Test_Check(table[0] == 0xFF && table[255] == 0xFF, "a negative count only clears the table");
}

static void text(void) {
    TestImage *font = TestImage_Intensity(2, 1);
    for (int i = 0; i < 256; ++i) {
        g_fontGlyphLookup[i] = (u8)i;
        g_fontAlternateGlyphLookup[i] = (u8)i;
    }
    static const s32 bad[] = {-1, 7, INT32_MIN, INT32_MAX};
    f32 scale = 1.0f;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        g_creditsTextDrawingEnabled = bad[i];
        Test_Check(OnScreen_GetGlyphWidth() == 0.0f, "an unknown language has no glyph width");
        Test_Check(OnScreen_FitLine((const u8 *)"A", bad[i], 100, &scale) == 0.0f,
                   "an unknown language fits nothing");
    }
    Test_Check(OnScreen_FitLine((const u8 *)"A", 4, 0, &scale) == 0.0f, "no room fits nothing");
    Test_Check(OnScreen_FitLine((const u8 *)"A", 4, -INFINITY, &scale) == 0.0f,
               "negative room fits nothing");
    Test_Check(OnScreen_FitLine(NULL, 4, 100, &scale) == 0.0f, "no text is no wider than nothing");
    Test_Check(OnScreen_FitLine((const u8 *)"AB\nCDEF", 4, 100, &scale) == 32.0f,
               "a newline ends a line");
    Test_Check(OnScreen_FitLine((const u8 *)"ABCD", 4, 32, &scale) == 32.0f && scale == 0.5f,
               "a long line shrinks to the room");
    scale = 1.0f;
    Test_Check(OnScreen_FitLine((const u8 *)"%%%A", 1, 1, &scale) == 0.0f,
               "text beside icons wider than the room fits nothing");

    g_resourceTable = font->table;
    Test_Frame(480, 360);
    g_creditsTextDrawingEnabled = 4;
    u8 line[600];
    memset(line, 'x', sizeof line);
    line[510] = '\0';
    OnScreen_DrawTextGlyphs(line, 0, 0, 1, 1, 0, 255, 4);
    Test_Check(g_record.texts == 1 && strlen(g_record.text) == 510, "the longest line draws whole");
    line[510] = 'x';
    line[511] = '\0';
    CHECK_FATAL(OnScreen_DrawTextGlyphs(line, 0, 0, 1, 1, 0, 255, 4), "a longer line is fatal");
    Test_Reset();
    u8 high[] = "\xC3\xA9\xE4\xB8\xAD\xFF" "a\nb";
    OnScreen_DrawTextGlyphs(high, 0, 0, 1, 1, 0, -1, 4);
    Test_Check(strcmp(g_record.text, "E??a") == 0 && g_record.color[3] == 255,
               "a letter the font lacks is its plain letter or one question mark");
    Test_Reset();
    OnScreen_DrawTextGlyphs(high + 7, 0, 0, 1, 1, 0, 255, 4);
    OnScreen_DrawTextGlyphs(NULL, 0, 0, 1, 1, 0, 255, 4);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        OnScreen_DrawTextGlyphs(high, 0, 0, 1, 1, 0, 255, bad[i]);
    }
    Test_Check(g_record.texts == 0, "an empty line or an unknown language draws nothing");
    u8 word[] = "ok";
    OnScreen_DrawTextWithShadow(word, 0, 0, 1, 1, 1, 255, 0);
    Test_Check(g_record.texts == 2, "a shadowed line draws twice");
    Test_Reset();
    g_tutorialStatusBars.width = 1;
    g_tutorialStatusBars.height = 1;
    Onscrn_DrawTextF(word, 240, 0, 255, 1, 0, 1, 1);
    Test_Check(g_record.texts == 1, "a centred line draws");
    g_tutorialStatusBars.width = 0;
    g_tutorialStatusBars.height = 1;
    Onscrn_DrawTextF(word, 240, 0, 255, 1, 1, 1, 1);
    Test_Check(g_record.texts == 1, "a centred line of no width draws nothing");

    static const struct {
        f32 w, h;
    } screens[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
    static const s32 rates[] = {INT32_MIN, -1, 0, 1, 37, 984, 10000, INT32_MAX};
    for (size_t s = 0; s < 4; ++s) {
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
            f32 box[4];
            Onscrn_FrameRateLayout(rates[r], screens[s].w, screens[s].h, box);
            Test_Check(box[0] > 0 && box[1] > 0 && box[2] > box[0] && box[2] <= screens[s].w &&
                           box[3] > box[1] && box[3] <= screens[s].h,
                       "the frame counter stays on the screen");
        }
    }
    g_tutorialStatusBars.width = 3.0f;
    g_creditsTextDrawingEnabled = 6;
    for (int i = 0; i < TICK_RATES; ++i) {
        char expected[16];
        Test_Text(expected, sizeof expected, "%d FPS", k_rates[i]);
        Test_Reset();
        Onscrn_DrawFrameRate(k_rates[i], 480, 360, 255);
        Test_Check(g_record.texts == 2 && strcmp(g_record.text, expected) == 0,
                   "the frame counter names its rate");
    }
    Onscrn_DrawFrameRate(INT32_MAX, 480, 360, 255);
    Test_Check(strcmp(g_record.text, "9999 FPS") == 0, "a huge rate is clamped");
    Test_Check(g_tutorialStatusBars.width == 3.0f && g_creditsTextDrawingEnabled == 6,
               "the frame counter restores the text style");
    Test_Reset();
    Onscrn_DrawFrameRate(-1, 480, 360, 255);
    Onscrn_WarmFontCache(480, 360);
    Test_Check(g_record.texts == 0, "a negative rate and a full font cache draw nothing");
    s_sceneActive = s_missingFont = 1;
    Onscrn_WarmFontCache(1, 1);
    Test_Check(g_record.texts == 1 && g_record.color[3] == 0 && g_creditsTextDrawingEnabled == 6,
               "missing glyphs are drawn clear and the style restored");
    s_sceneActive = s_missingFont = 0;

    Pickup_SetupPickupText();
    Test_Check(g_creditsTextDrawingEnabled == 1 && g_tutorialStatusBars.width == 0.7f,
               "pickup text mode");
    Test_FrameEnd();
    g_resourceTable = NULL;
    TestImage_Free(font);
}

void Test_Onscrn(void) {
    movers();
    status_bars();
    status_bar_shape();
    sprites();
    sprite_picture();
    sprite_numbers();
    tile_grids();
    text();
}
