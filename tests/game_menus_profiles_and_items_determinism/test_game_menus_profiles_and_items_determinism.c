/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu, frontend, item menu, HUD and native table units give the same bytes on every run. Each
 * case fills the game records it touches, the stack and every arena block with a poison byte, sets
 * its own inputs and hashes its outputs. All cases run forward and backward over several poison
 * bytes and must repeat the first digest. The renderer, the clock, the options and the arena are
 * stand ins. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "COMMON/CONTROL.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/VECTOR4F.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "ONSCRN/HUD_DRAW.H"
#include "TYPES.H"
#include "input/in_pakfmt.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "renderer/r_draw.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"
#include "test_check.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"

extern FrontendVideoDimensions g_frontendRegionVideoModes[2][5];
extern void *g_cinemaSequenceState;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

extern s32 Player_FormatPlayerResultScore(LayeredText *field, struct MenuRules *holder);
extern s32 Player_FormatPlayerRewardScore(LayeredText *field, MenuBuildState *holder);
extern s32 Player_FormatPlayerResultHalfword(LayeredText *field, struct MenuRules *holder);
extern s32 Items_FormatPackedGameOption(LayeredText *field);
extern s32 Menu_AdjustValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum,
                            s32 wrap);
extern s32 Menu_StepValue(MenuBuildState *menu, s32 value, s32 step, s32 minimum, s32 maximum,
                          s32 wrap);
extern s32 Items_CycleSceneMask(void);
extern s32 Items_AdjustPlayerOption7B(void *first, MenuBuildState *holder);
extern s32 Items_AdjustPlayerOption7C(void *first, MenuBuildState *holder);
extern s32 Items_AdjustPlayerOption7D(void *first, MenuBuildState *holder);
extern s32 Items_AdjustPlayerOption7E(void *first, MenuBuildState *holder);
extern void ItemMenu_UpdateToggleMenu(ToggleMenu *menu, SharedPlayer *input);
extern void ItemMenu_DrawEntries(ToggleMenu *menu, SharedPlayer *player);
extern void OnScreen_UpdateMoverScript(COverlay *mover);
extern void Track_DrawLetterboxBorder(s32 inset);
extern void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
extern void Random_SetupRandomTeams(void);
extern s32 Random_AddStageOpponent(u8 *request);
extern void Join_ResetJoinRequestEntries(void);
extern s32 Join_CycleJoinRequestRank(s32 a, s32 b, u32 c, s32 d);
extern u32 Note_Crc32(u8 *data, u32 byteCount, u32 initialCrc);
extern u32 Note_BytesToPakPages(u32 bytes);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern void ItemMenu_ResetEntries(CItemMenu *menu);
extern void Track_DrawLetterboxBands(void);
extern void OnScreen_DrawBevelBox(s32 x0, s32 y0, s32 x1, s32 y1, s32 border, s32 invert, s32 red,
                                  s32 green, s32 blue, s32 alpha);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern s32 Join_GetJoinRequestRank(void);
extern s32 ItemMenu_SetEntry(char *menu, s32 value, s32 key, s32 image, s32 frame, f32 restore,
                             s32 extra, void *select, void *update);
extern s32 ItemMenu_AdvanceSelection(ToggleMenu *menu, s32 backward);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 mode, s32 selection);
extern void ScenarioSetup_SetCupCategory(s32 value);
extern void ScenarioSetup_SetCupStageCount(s32 value);
extern s32 ScenarioSetup_IsCupSelected(void);
extern s32 ScenarioSetup_IsCupComplete(void);
extern void ScenarioSetup_ClearFlagBits(void);
extern void Random_ReplaceTextOccurrences(char *text, char *find, char *replacement);
extern void Frontend_AccumulatePlayerStatistics(void);
extern int use_hd_weapon_models(int player_weapon_class_mode);
extern int use_hd_actor_weapon_models(int computer, int player_weapon_class_mode);
extern void G_PictureShown(void);
extern int G_HudFrameRate(void);

/* The texel formats of Hud_ImageDecode, as HUD_DRAW.c numbers them. */
enum { HUD_PIXEL_CI4 = 4, HUD_PIXEL_CI8 = 8, HUD_PIXEL_RGBA16 = 16 };

/* The fixed texts of the packed option, which the cartridge data holds. */
void *g_packedGameOptionZeroText[1];
void *g_packedGameOptionSixteenText[1];
void *g_packedGameOptionValueText[1];

/* Data of the option pages the linked unit names beside the scene mask and the options used here.
 */
s32 g_controllerPakProbeState;
u8 g_sceneMaskLabelTable8[1];
u8 g_sceneMaskLabelTable0x10[1];
u8 g_sceneMaskLabelTable0x20[1];
char g_gameOptionOneFZeroText;
char g_gameOptionOneFOneText;

/* ---- digest and poison
 * ------------------------------------------------------------------------------------------- */

static uint64_t s_digest;
static uint8_t s_poison;

static void mix(const void *data, size_t size) {
    const uint8_t *bytes = data;
    for (size_t i = 0; i < size; i++) {
        s_digest = (s_digest ^ bytes[i]) * UINT64_C(0x100000001b3);
    }
}

#define MIX(value)                                                                                 \
    do {                                                                                           \
        const __typeof__((value) + 0) mixed_ = (value);                                            \
        mix(&mixed_, sizeof mixed_);                                                               \
    } while (0)

static void mix_text(const char *text) {
    mix(text, strlen(text) + 1);
}

__attribute__((noinline)) static void poison_stack(void) {
    volatile uint8_t scratch[16384];
    for (size_t i = 0; i < sizeof scratch; i++) {
        scratch[i] = s_poison;
    }
}

/* ---- stand ins
 * ---------------------------------------------------------------------------------------------------
 */

static uint32_t s_targetWidth, s_targetHeight;
static int s_weaponModels, s_showFps;
static uint64_t s_clock, s_clockStep;
static int s_playerIndex;
static int s_imageWidth, s_imageHeight;

enum { BLOCKS = 64 };
static void *s_blocks[BLOCKS];
static int s_live;

void *Cache_AllocateMemory(s32 size) {
    for (int i = 0; i < BLOCKS; i++) {
        if (s_blocks[i] == nullptr) {
            s_blocks[i] = malloc((size_t)size);
            Test_Check(s_blocks[i] != nullptr, "arena block");
            memset(s_blocks[i], s_poison, (size_t)size);
            s_live++;
            return s_blocks[i];
        }
    }
    Test_Check(false, "arena full");
    return nullptr;
}

void Cache_FreeMemory(void *allocation) {
    for (int i = 0; i < BLOCKS; i++) {
        if (s_blocks[i] == allocation) {
            free(allocation);
            s_blocks[i] = nullptr;
            s_live--;
            return;
        }
    }
    Test_Check(false, "free of an unknown block");
}

static void arena_drop(void) {
    for (int i = 0; i < BLOCKS; i++) {
        if (s_blocks[i] != nullptr) {
            Cache_FreeMemory(s_blocks[i]);
        }
    }
}

s32 Player_GetPlayerIndex(void *pool, void *player) {
    (void)pool;
    (void)player;
    return s_playerIndex;
}

uint64_t Game_ClockTicks(void) {
    s_clock += s_clockStep;
    return s_clock;
}

MoTechEngine *Sys_Engine(void) {
    return nullptr;
}

MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return nullptr;
}

int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    *value = strcmp(name, "r_showFps") == 0 ? s_showFps : s_weaponModels;
    return MOTECH_OK;
}

bool Sys_SetRenderSize(uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    return true;
}

bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = s_targetWidth;
    *height = s_targetHeight;
    return true;
}

int R_FrameBegin(uint32_t width, uint32_t height) {
    MIX(width);
    MIX(height);
    return MOTECH_OK;
}

int R_FrameEnd(R_FramePacket *packet) {
    (void)packet;
    return MOTECH_OK;
}

void R_FramePacketFree(R_FramePacket *packet) {
    (void)packet;
}

int R_HudBegin(int player, const R_Viewport *view) {
    MIX(player);
    MIX(view->x);
    MIX(view->y);
    MIX(view->width);
    MIX(view->height);
    return MOTECH_OK;
}

int R_HudEnd(void) {
    return MOTECH_OK;
}

int R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4]) {
    MIX(x0);
    MIX(y0);
    MIX(x1);
    MIX(y1);
    mix(rgba, 4);
    return MOTECH_OK;
}

R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    MIX(width);
    MIX(height);
    mix(rgba8, (size_t)width * height * 4u);
    return 1;
}

int R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4],
               R_BlendMode blend) {
    MIX(texture);
    mix(quad, sizeof *quad);
    mix(rgba, 4);
    MIX((int)blend);
    return MOTECH_OK;
}

int R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) {
    return R_HudImage(texture, quad, rgba, R_BLEND_ALPHA);
}

void OnScreen_GetImageDimensions(s32 resourceId, s32 imageIndex, s32 *widthOut, s32 *heightOut) {
    MIX(resourceId);
    MIX(imageIndex);
    *widthOut = s_imageWidth;
    *heightOut = s_imageHeight;
}

s32 OnScreen_DrawSpriteResource(s32 resourceId, s32 index, f32 x, f32 y, f32 scaleX, f32 scaleY,
                                s32 scaled, u32 rgba) {
    /* Doubles hold every one of these values exactly. */
    const double drawn[] = {resourceId, index, x, y, scaleX, scaleY, scaled, rgba};
    mix(drawn, sizeof drawn);
    return 0;
}

/* ---- inputs
 * ------------------------------------------------------------------------------------------------------
 */

static const struct {
    uint32_t width, height;
} SIZES[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}, {480, 360}};
static const int RATES[] = {1, 37, 60, 984};
enum { SIZE_COUNT = sizeof SIZES / sizeof SIZES[0], RATE_COUNT = sizeof RATES / sizeof RATES[0] };

static void reference_set(uint32_t width, uint32_t height) {
    g_hudReferenceViewportWidth = (s32)width;
    g_hudReferenceViewportHeight = (s32)height;
}

static void frame_open(int size) {
    s_targetWidth = SIZES[size].width;
    s_targetHeight = SIZES[size].height;
    Hud_FrameOpen();
}

static uint32_t noise(uint32_t *state) {
    *state ^= *state << 13u;
    *state ^= *state >> 17u;
    *state ^= *state << 5u;
    return *state;
}

/** Writes one input line into a text field. */
static void line_set(char *out, size_t size, const char *line) {
    Test_Text(out, size, "%s", line);
}

static void noise_fill(void *out, size_t size, uint32_t seed) {
    uint32_t state = seed;
    for (size_t i = 0; i < size; i++) {
        ((uint8_t *)out)[i] = (uint8_t)noise(&state);
    }
}

static void records_poison(void) {
    memset(&g_gameSettings, s_poison, sizeof g_gameSettings);
    memset(&g_localPlayerProfiles, s_poison, sizeof g_localPlayerProfiles);
    memset(&g_combinedControllerProfile, s_poison, sizeof g_combinedControllerProfile);
    memset(g_joinRequestEntries, s_poison, sizeof g_joinRequestEntries);
    memset(&g_scenarioCupProgress, s_poison, sizeof g_scenarioCupProgress);
    memset(&g_currentResultMode, s_poison, sizeof g_currentResultMode);
}

/* ---- cases
 * -------------------------------------------------------------------------------------------------------
 */

static void case_scores(void) {
    static const int values[] = {-999, -1, 0, 1, 9, 10, 99, 100, 999, 1000, 9999};
    char text[32];
    char *line = text;
    LayeredText field;
    MenuBuildState holder;
    union {
        max_align_t align;
        uint8_t bytes[512];
    } rules = {0};
    memset(&field, s_poison, sizeof field);
    memset(&holder, s_poison, sizeof holder);
    holder.selectionPlayer = (void *)&g_gameSettings;
    ((struct MenuRules *)rules.bytes)->player = (void *)&g_gameSettings;
    field.mode = 0;
    field.text = (void *)&line;
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        s_playerIndex = (int)(i % 8u);
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[s_playerIndex];
        record->resultScore = (s16)values[i];
        record->score = (s16)values[(i + 3) % 11];
        record->unknown02 = (s16)values[(i + 7) % 11];
        line_set(text, sizeof text, "SCORE 0000");
        Player_FormatPlayerResultScore(&field, (struct MenuRules *)rules.bytes);
        mix_text(text);
        line_set(text, sizeof text, "SCORE 0000");
        Player_FormatPlayerRewardScore(&field, &holder);
        mix_text(text);
        line_set(text, sizeof text, "SCORE 0000");
        Player_FormatPlayerResultHalfword(&field, (struct MenuRules *)rules.bytes);
        mix_text(text);
    }
    s_playerIndex = 0;
    g_gameSettings.playerSettings[0].resultScore = 42;
    line_set(text, sizeof text, "SCORE 0000");
    Player_FormatPlayerResultScore(&field, (struct MenuRules *)rules.bytes);
    Test_Check(strcmp(text, "SCORE 0042") == 0, "a score pads to four columns");
}

static void case_packed_option(void) {
    static const int values[] = {0, 1, 7, 15, 16, 17, 42, 99};
    static const char *const lines[] = {"", "X", "00", "GAMES 00", "GAMES 00\nREST"};
    char text[32];
    for (size_t l = 0; l < sizeof lines / sizeof lines[0]; l++) {
        for (size_t v = 0; v < sizeof values / sizeof values[0]; v++) {
            LayeredText field;
            memset(&field, s_poison, sizeof field);
            memset(text, 0, sizeof text);
            line_set(text, sizeof text, lines[l]);
            g_packedGameOptionValueText[0] = text;
            field.mode = 0;
            g_gameSettings.packedOptions = (s32)((u32)values[v] << 4u);
            Items_FormatPackedGameOption(&field);
            const int which = field.text == (void *)g_packedGameOptionZeroText      ? 0
                              : field.text == (void *)g_packedGameOptionSixteenText ? 16
                                                                                    : 1;
            MIX(which);
            mix(text, sizeof text);
        }
    }
}

static void case_spinners(void) {
    static const u32 buttons[] = {0, 0x20000, 0x200, 2, 0x40000, 0x100, 1, 0x60002};
    static const s32 ranges[][4] = {{0, 1, 0, 1}, {5, 1, 0, 9}, {-3, 2, -3, 3}, {100, 25, 0, 100}};
    MenuBuildState menu;
    memset(&menu, s_poison, sizeof menu);
    menu.input = &g_combinedControllerProfile;
    menu.selectionPlayer = nullptr;
    g_gameSettings.sceneMask = 8;
    g_gameSettings.defaults.profileMode = 0;
    g_gameSettings.defaults.remap = 0;
    g_gameSettings.defaults.pitchMode = 0;
    g_gameSettings.defaults.aimActive = 0;
    for (size_t step = 0; step < 64; step++) {
        g_combinedControllerProfile.buttonState = buttons[step % 8u];
        g_combinedControllerProfile.pressedButtons = step % 5u == 0 ? 0x8000u : 0;
        for (size_t r = 0; r < sizeof ranges / sizeof ranges[0]; r++) {
            const s32 *range = ranges[r];
            for (int wrap = 0; wrap < 2; wrap++) {
                MIX(Menu_AdjustValue(&menu, range[0], range[1], range[2], range[3], wrap));
                MIX(Menu_StepValue(&menu, range[0], range[1], range[2], range[3], wrap));
            }
        }
        Items_CycleSceneMask();
        Items_AdjustPlayerOption7B(nullptr, &menu);
        Items_AdjustPlayerOption7C(nullptr, &menu);
        Items_AdjustPlayerOption7D(nullptr, &menu);
        Items_AdjustPlayerOption7E(nullptr, &menu);
        MIX(g_gameSettings.sceneMask);
        MIX((u8)g_gameSettings.defaults.profileMode);
        MIX(g_gameSettings.defaults.remap);
        MIX(g_gameSettings.defaults.pitchMode);
        MIX(g_gameSettings.defaults.aimActive);
    }
}

static void mix_item_menu(const CItemMenu *menu) {
    MIX(menu->active);
    MIX(menu->m_ModePos);
    MIX(menu->m_LastItemPos);
    MIX(menu->m_ItemAlphaFade);
    MIX(menu->m_FrameCount);
    for (int i = 0; i < 4; i++) {
        const CItem *item = &menu->entries[i];
        MIX(item->active);
        MIX(item->state);
        MIX(item->generation);
        MIX(item->transitionStep);
        MIX(item->transitionFrame);
        if (item->active != 0) {
            MIX(item->key);
            MIX(item->resource);
        }
        if (item->state != 0) {
            MIX(item->value);
            MIX(item->extra);
        }
    }
}

static void case_item_menu(void) {
    static CItemMenu menu;
    static SharedPlayer player;
    static GameplayCamera camera;
    for (int size = 0; size < SIZE_COUNT; size++) {
        const int rate = RATES[size % RATE_COUNT];
        const int period = rate / 8 + 2;
        reference_set(SIZES[size].width, SIZES[size].height);
        frame_open(size);
        memset(&menu, s_poison, sizeof menu);
        memset(&player, s_poison, sizeof player);
        memset(&camera, s_poison, sizeof camera);
        camera.viewLeft = 0.0f;
        camera.viewTop = 0.0f;
        camera.viewWidth = (f32)SIZES[size].width;
        camera.viewHeight = (f32)SIZES[size].height;
        player.view = &camera;
        s_imageWidth = 32 + size;
        s_imageHeight = 24 + size;
        ItemMenu_ResetEntries(&menu);
        for (int key = 0; key < 5; key++) {
            MIX(ItemMenu_SetEntry((char *)&menu, 100 + key, key, 200 + key, key, 1.5f * (f32)key,
                                  10 * key, nullptr, nullptr));
        }
        MIX(ItemMenu_SetEntry((char *)&menu, 300, 2, 201, 1, 0.5f, 3, nullptr, nullptr));
        for (int tick = 0; tick < rate * 2 + 40; tick++) {
            const int phase = tick % (period * 8);
            player.inputFlags = phase >= period && phase < period * 4 ? 0x20 : 0;
            player.actionFlags = tick % 7 == 0 ? 0x100 : (tick % 11 == 0 ? 0x200 : 0);
            ItemMenu_UpdateToggleMenu((ToggleMenu *)&menu, &player);
            mix_item_menu(&menu);
            if (tick % (rate / 16 + 1) == 0) {
                ItemMenu_DrawEntries((ToggleMenu *)&menu, &player);
            }
        }
        for (int step = 0; step < 9; step++) {
            MIX(ItemMenu_AdvanceSelection((ToggleMenu *)&menu, (s32)((u32)step & 1u)));
        }
        Hud_FrameDiscard();
    }
}

static void case_hud_shapes(void) {
    static Shared_MenuContext context;
    for (int size = 0; size < SIZE_COUNT; size++) {
        const s32 w = (s32)SIZES[size].width;
        const s32 h = (s32)SIZES[size].height;
        reference_set(SIZES[size].width, SIZES[size].height);
        frame_open(size);
        memset(&context, s_poison, sizeof context);
        context.spec.aspectRatio = 16.0f / 9.0f;
        context.start = 0.5f;
        context.end = 1.5f;
        g_cinemaSequenceState = &context;
        for (int i = 0; i <= 8; i++) {
            context.time = 0.25f * (f32)i;
            Track_DrawLetterboxBands();
        }
        context.spec.aspectRatio = 0.001f;
        Track_DrawLetterboxBands();
        const s32 insets[] = {-1, 0, 1, h / 3, h / 2, h};
        for (size_t i = 0; i < sizeof insets / sizeof insets[0]; i++) {
            Track_DrawLetterboxBorder(insets[i]);
        }
        OnScreen_DrawBevelBox(-5, -7, w, h, 2, 0, 200, 100, 30, 255);
        OnScreen_DrawBevelBox(w / 4, h / 4, w / 2 + 3, h / 2 + 3, 1, 1, 10, 130, 250, 128);
        Hud_Fill(-1.0f, -1.0f, (float)w, (float)h, 1, 2, 3, 0);
        g_cinemaSequenceState = nullptr;
        Hud_FrameDiscard();
    }
}

static void case_hud_images(void) {
    static uint8_t pixels[64 * 16 * 2];
    static uint8_t opacity[64 * 16];
    static uint8_t palette[512];
    static const struct {
        int width, height;
    } shapes[] = {{1, 1}, {13, 7}, {33, 3}, {64, 16}};
    static const int types[] = {HUD_PIXEL_CI4, HUD_PIXEL_CI8, HUD_PIXEL_RGBA16};
    noise_fill(pixels, sizeof pixels, 0x1234567u);
    noise_fill(opacity, sizeof opacity, 0x7654321u);
    noise_fill(palette, sizeof palette, 0x0BADF00Du);
    reference_set(480, 360);
    for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; s++) {
        const int w = shapes[s].width;
        const int h = shapes[s].height;
        for (size_t t = 0; t < sizeof types / sizeof types[0]; t++) {
            for (unsigned flags = 0; flags < 4; flags++) {
                uint8_t *rgba = Hud_ImageDecode(pixels, palette, types[t], w, h, w,
                                                (flags & 1u) != 0, (flags & 2u) != 0);
                mix(rgba, (size_t)w * (size_t)h * 4u);
                free(rgba);
            }
        }
    }
    for (int size = 0; size < SIZE_COUNT; size++) {
        const uint8_t corners[4][4] = {
            {255, 0, 0, 255}, {0, 255, 0, 200}, {0, 0, 255, 100}, {9, 8, 7, 6}};
        frame_open(size);
        Hud_Tile(pixels, nullptr, 13, 7, 3.0f, 4.0f, 26.0f, 14.0f, 0xFFFFFF80u);
        Hud_Tile(pixels, opacity, 33, 3, 100.0f, 50.0f, 33.0f, 3.0f, 0x10203040u);
        Hud_Gradient(1.0f, 2.0f, 470.0f, 350.0f, corners);
        Hud_Image(pixels, 8, 8, 0.0f, 0.0f, 480.0f, 360.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0x89ABCDEFu);
        Hud_FlashTile(pixels, 33, 3, -4.0f, -2.0f, 3.0f, 5.0f, 0.0f, 0.0f, 40.0f, 9.0f,
                      0xFF0000FFu);
        const float aspect = Hud_TextAspectScale();
        MIX(aspect);
        MIX(Hud_TargetX(240.0f));
        MIX(Hud_TargetY(180.0f));
        Hud_FrameDiscard();
    }
}

static void case_movers(void) {
    for (int size = 0; size < SIZE_COUNT; size++) {
        for (int r = 0; r < RATE_COUNT; r++) {
            const s32 rate = RATES[r];
            s32 script[] = {1, 10, 20, 3, 200, 100, rate, 2, rate / 4 + 1, 5, 4096, 4, 8192,
                            1, 0,  0,  3, 5,   5,   1,    6};
            COverlay mover;
            memset(&mover, s_poison, sizeof mover);
            mover.active = 0;
            mover.script = script;
            mover.state = 2;
            mover.wait = 0;
            mover.x = mover.y = mover.targetX = mover.targetY = 0.0f;
            mover.velX = mover.velY = mover.accelX = mover.accelY = mover.rate = 0.0f;
            reference_set(SIZES[size].width, SIZES[size].height);
            for (int tick = 0; tick < rate * 4 + 64; tick++) {
                OnScreen_UpdateMoverScript(&mover);
                MIX(mover.active);
                MIX(mover.state);
                MIX(mover.wait);
                MIX(mover.x);
                MIX(mover.y);
                MIX(mover.velX);
                MIX(mover.velY);
            }
        }
    }
}

static void case_splines(void) {
    CVector3 points[8];
    f32 weights[8];
    union {
        Spline spline;
        uint8_t bytes[sizeof(Spline) + 8 * sizeof(SplineNode)];
    } out;
    for (int count = 1; count <= 8; count++) {
        for (int i = 0; i < count; i++) {
            points[i].x = 10.0f * (f32)i;
            points[i].y = (f32)(i * i) - 3.0f;
            points[i].z = (f32)((i * 7) % 5);
            weights[i] = i == 3 ? 2.0f : (f32)i * 0.5f;
        }
        memset(&out, s_poison, sizeof out);
        Track_BuildWeightedSpline(count, points, weights, &out.spline);
        MIX(out.spline.nodeSize);
        MIX(out.spline.count);
        const SplineNode *nodes = out.spline.nodes;
        for (int i = 0; i < count; i++) {
            mix(&nodes[i].p, sizeof nodes[i].p);
            mix(&nodes[i].d2p, sizeof nodes[i].d2p);
            MIX(nodes[i].w);
            MIX(nodes[i].d2s);
            /* A one point spline writes no arc length. */
            if (count > 1) {
                MIX(nodes[i].s);
            }
        }
        if (count > 1) {
            Test_Check(s_live == 0, "a spline frees its scratch");
        }
        arena_drop();
    }
}

static void case_join(void) {
    g_gameSettings.language = 0;
    for (uint64_t seed = 1; seed <= 12; seed++) {
        Com_RngReseed(seed);
        for (int count = 1; count <= 3; count++) {
            for (int level = 0; level < 5; level++) {
                Join_ResetJoinRequestEntries();
                Join_RandomizeJoinRequestEntries(count, level);
                for (int i = 0; i < 3; i++) {
                    MIX(g_joinRequestEntries[i].id);
                    MIX(g_joinRequestEntries[i].variant);
                    MIX(g_joinRequestEntries[i].word8);
                    MIX(g_joinRequestEntries[i].variantC);
                    if (i < count) {
                        mix_text(g_joinRequestEntries[i].name);
                    }
                }
                MIX(Join_CountUsedSlots());
                MIX(Join_ScoreJoinRequestEntries());
                MIX(Join_GetJoinRequestRank());
                for (int row = -1; row <= 3; row++) {
                    UI_SelectStateGet()->bot = row;
                    MIX(Join_CycleJoinRequestRank(0, 0, 0, 0));
                }
                MIX(g_joinRequestEntries[0].word8);
            }
        }
    }
}

static void mix_seat(const Shared_PlayerSettingsRecord *player) {
    MIX(player->enabled);
    MIX(player->locked);
    MIX((u8)player->character);
    MIX(player->team);
    MIX(player->variant);
    mix_text((const char *)player->name);
}

static void case_random_teams(void) {
    for (uint64_t seed = 1; seed <= 48; seed++) {
        Com_RngReseed(seed * 2654435761u);
        records_poison();
        g_gameSettings.language = 0;
        Random_SetupRandomTeams();
        int seated = 0;
        for (int i = 0; i < 8; i++) {
            const Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[i];
            MIX(player->enabled);
            MIX(player->locked);
            MIX(player->active);
            MIX(player->controlMode);
            if (player->enabled == 1) {
                mix_seat(player);
                seated++;
            }
        }
        Test_Check(seated >= 2 && seated <= 4, "a demo seats two to four");
        MIX(g_gameSettings.counters.transitionActive);
        MIX(g_gameSettings.local);
        MIX(g_gameSettings.mode1E);
        MIX((u8)g_gameSettings.laps);
        MIX((u8)g_gameSettings.players);
        MIX(g_currentResultMode.kind);
        MIX(g_currentResultMode.goal);
        for (int i = 0; i < COM_SEAT_MAX; i++) {
            g_gameSettings.playerSettings[i].enabled = 0;
            g_gameSettings.playerSettings[i].character = 1;
        }
        for (int join = 0; join <= COM_SEAT_MAX; join++) {
            u8 request[3] = {(u8)(join == 2 ? 20 : join + 1), (u8)(join % 4), (u8)(join % 5)};
            const s32 slot = Random_AddStageOpponent(request);
            MIX(slot);
            Test_Check((slot < 0) == (join == COM_SEAT_MAX), "every seat is taken and no more");
            if (slot >= 0) {
                mix_seat(&g_gameSettings.playerSettings[slot]);
                MIX(g_gameSettings.playerSettings[slot].rank);
            }
        }
    }
}

static void case_cup(void) {
    for (int category = 0; category < 4; category++) {
        const int count = ScenarioSetup_GetCategoryEntryCount(category);
        for (int entry = -1; entry <= count; entry++) {
            MIX(ScenarioSetup_ResolveArenaFromSelection(category, entry));
        }
        MIX(ScenarioSetup_CategoryToList(category));
        Com_RngReseed(77u + (uint64_t)category);
        ScenarioSetup_ClearFlagBits();
        ScenarioSetup_SetCupCategory(category);
        ScenarioSetup_SetCupStageCount(0);
        int stages = 0;
        while (ScenarioSetup_StartRandomCupStage() != 0) {
            MIX(g_currentResultMode.kind);
            MIX(g_currentResultMode.goal);
            MIX(g_selectedLevelId);
            Test_Check(++stages < 20, "a cup ends");
        }
        Test_Check(stages == count - 1 && ScenarioSetup_IsCupComplete(), "a cup plays its stages");
        mix(g_scenarioCupProgress.played, sizeof g_scenarioCupProgress.played);
    }
    ScenarioSetup_SetCupCategory(-1);
    MIX(ScenarioSetup_IsCupSelected());
    MIX(ScenarioSetup_IsCupComplete());
}

static void case_statistics(void) {
    for (int r = 0; r < RATE_COUNT; r++) {
        memset(&g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
        for (int i = 0; i < 4; i++) {
            g_localPlayerProfiles[i].player = (s8)(i == 2 ? -1 : i);
            g_localPlayerProfiles[i].kills = i == 1 ? 99990 : i * 11;
            g_localPlayerProfiles[i].deaths = i == 3 ? 99999 : i * 5;
            g_gameSettings.playerSettings[i].score = (s16)(3 * i + 1);
            g_gameSettings.playerSettings[i].unknown02 = (s16)(2 * i + 1);
        }
        for (int match = 0; match < RATES[r]; match++) {
            Frontend_AccumulatePlayerStatistics();
        }
        for (int player = 0; player < BADGES_PLAYERS; player++) {
            static const int stats[] = {BADGES_STAT_KILLS, BADGES_STAT_DEATHS, BADGES_STAT_WINS,
                                        BADGES_STAT_MEDALS, BADGES_STAT_ICONS};
            for (size_t s = 0; s < sizeof stats / sizeof stats[0]; s++) {
                int value = -1;
                MIX(G_BadgesStat(player, stats[s], &value));
                MIX(value);
            }
        }
        mix(&g_localPlayerProfiles, sizeof g_localPlayerProfiles);
    }
}

static void case_text_replace(void) {
    static char *const cases[][3] = {{"HELLO WORLD", "O", "00"}, {"aaaa", "aa", "a"},
                                     {"ABAB", "AB", "ABAB"},     {"none", "zz", "y"},
                                     {"keep", "", "y"},          {"drop drop", "drop", ""}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char text[256];
        memset(text, s_poison, sizeof text);
        line_set(text, sizeof text, cases[i][0]);
        Random_ReplaceTextOccurrences(text, cases[i][1], cases[i][2]);
        mix_text(text);
    }
}

static void case_pak_codec(void) {
    static uint8_t data[IN_PAKFMT_PLAYER_BYTES];
    uint8_t check[] = "123456789";
    Test_Check(Note_Crc32(check, 9, 0) == 0xCBF43926u, "the note checksum is CRC-32");
    Test_Check(in_pakfmt_crc32(check, 9, 0) == 0xCBF43926u, "the card checksum is CRC-32");
    noise_fill(data, sizeof data, 0xC0FFEEu);
    for (u32 size = 0; size <= sizeof data; size += 67) {
        MIX(Note_Crc32(data, size, 7));
        MIX(in_pakfmt_crc32(data, size, 4));
        MIX(Note_BytesToPakPages(size));
    }
    for (size_t round = 0; round < 3; round++) {
        uint8_t packet[IN_PAKFMT_PLAYER_BYTES];
        memcpy(packet, data, sizeof packet);
        if (round == 2) {
            for (unsigned p = 0; p < IN_PAKFMT_PROFILES; p++) {
                in_pakfmt_profile_blank(packet + (size_t)p * IN_PAKFMT_PROFILE_BYTES);
            }
        }
        in_pakfmt_players_encode(packet);
        mix(packet, sizeof packet);
        packet[round * 100u] ^= 1u;
        Test_Check(in_pakfmt_players_decode(packet) == IN_PAKFMT_BAD,
                   "a damaged packet is refused");
        packet[round * 100u] ^= 1u;
        Test_Check(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART, "a sealed packet decodes");
        mix(packet, sizeof packet);
        uint8_t control[IN_PAKFMT_CONTROL_BYTES];
        memcpy(control, data + round * 24u, sizeof control);
        in_pakfmt_control_encode(control);
        mix(control, sizeof control);
        Test_Check(in_pakfmt_control_decode(control) == IN_PAKFMT_CART, "a control record decodes");
        mix(control, sizeof control);
    }
}

static void case_options(void) {
    for (s_weaponModels = 0; s_weaponModels < 3; s_weaponModels++) {
        for (int mode = 0; mode < 3; mode++) {
            MIX(use_hd_weapon_models(mode));
            MIX(use_hd_actor_weapon_models(0, mode));
            MIX(use_hd_actor_weapon_models(1, mode));
        }
    }
    for (int r = 0; r < RATE_COUNT; r++) {
        s_showFps = 0;
        G_PictureShown();
        MIX(G_HudFrameRate());
        s_showFps = 1;
        s_clock = 1000;
        s_clockStep = 1000000000u / (uint64_t)RATES[r];
        int rate = -1;
        for (int frame = 0; frame < RATES[r] * 3 + 4; frame++) {
            G_PictureShown();
            rate = G_HudFrameRate();
            MIX(rate);
        }
        Test_Check(rate >= RATES[r] && rate <= RATES[r] + 1 + RATES[r] / 8 + 1,
                   "the counter reads the tick rate");
    }
    s_showFps = 0;
    G_PictureShown();
}

static void case_native_tables(void) {
    mix(g_frontendRegionVideoModes, sizeof g_frontendRegionVideoModes);
    mix(g_rewardScoreBudgets, sizeof g_rewardScoreBudgets);
    mix(g_frontendKeyEntries, sizeof g_frontendKeyEntries);
}

/* ---- runner
 * ------------------------------------------------------------------------------------------------------
 */

static const struct {
    const char *name;
    void (*run)(void);
} CASES[] = {
    {"scores", case_scores},
    {"packed option", case_packed_option},
    {"spinners", case_spinners},
    {"item menu", case_item_menu},
    {"hud shapes", case_hud_shapes},
    {"hud images", case_hud_images},
    {"movers", case_movers},
    {"splines", case_splines},
    {"join", case_join},
    {"random teams", case_random_teams},
    {"cup", case_cup},
    {"statistics", case_statistics},
    {"text replace", case_text_replace},
    {"pak codec", case_pak_codec},
    {"options", case_options},
    {"native tables", case_native_tables},
};
enum { CASE_COUNT = sizeof CASES / sizeof CASES[0] };

static uint64_t run_case(int which) {
    s_digest = UINT64_C(0xcbf29ce484222325);
    records_poison();
    poison_stack();
    CASES[which].run();
    return s_digest;
}

int main(void) {
    static const uint8_t poisons[] = {0x00, 0xA5, 0xFF, 0x5A};
    uint64_t first[CASE_COUNT];
    for (size_t p = 0; p < sizeof poisons; p++) {
        for (int backward = 0; backward < 2; backward++) {
            s_poison = poisons[p];
            for (int i = 0; i < CASE_COUNT; i++) {
                const int which = backward ? CASE_COUNT - 1 - i : i;
                const uint64_t digest = run_case(which);
                if (p == 0 && backward == 0) {
                    first[which] = digest;
                } else if (digest != first[which]) {
                    (void)fprintf(stderr, "FAIL: %s differs with poison 0x%02X %s\n",
                                  CASES[which].name, (unsigned)s_poison,
                                  backward ? "backward" : "forward");
                    return EXIT_FAILURE;
                }
            }
        }
    }
    return EXIT_SUCCESS;
}
