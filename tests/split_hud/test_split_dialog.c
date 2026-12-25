/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real menu units and the real weapon wheel draw in one player's view, in all six split screen combos on a 16:9 and a 4:3
 * frame. The death dialog is the menu a match shows inside a view: its tint covers the whole view, its caption and its prompt
 * stand in the middle of it. The draws are recorded in place of the renderer. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/HUD_FIT.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/BUILD/NATIVE.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "MENU/PAK/pak_menu_entries.H"
#include "MENU/TEAMMENU.H"
#include "split_combos.h"

extern void TeamSelect_DrawWeaponIcons(CBarrel *menu, Item *items, s32 count, SharedPlayer *player);

enum { TINT_SPRITE = 901, PROMPT_SPRITE = 301, IMAGE_W = 64, IMAGE_H = 32, RECORDS = 16 };
/** The flag an entry carries while it shows. */
#define ENTRY_VISIBLE 0x800000u

/* The state the units read. */
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
struct Shared_Game g_gameSettings;
GameSession g_gameSession;
s32 g_multiplayerItemRenderState;
u32 g_gameLoopFrameCount;
const float g_menuCenterFraction = 0.5f;
float g_menuTextDefaultScale = 1.0f;
f32 g_menuTextScreenHeightScale = 0.108108111f;
f32 g_menuTextFontHeightPadding = 0.5f;
f32 g_menuTextFontHeightScale = 0.00450450461f;
f32 g_menuTextAlternateFontHeightScale = 0.00450450461f;
f32 g_menuTextScreenWidthScale = 0.00352112669f;
f32 g_menuTextAlternateScreenHeightScale = 0.00450450461f;
f32 g_menuSpriteAlphaScale = 255.0f;
TextBoundsFont g_menuFontStyles[9];

typedef struct Sprite {
    s32 id;
    f32 x, y, scaleX, scaleY;
} Sprite;

static Sprite s_sprites[RECORDS];
static int s_sprite_count;
static float s_square;
static CItemInfo s_caption, s_prompt;

float Hud_TextAspectScale(void) { return s_square; }
int IsModeThirteen(void) { return 0; }
u32 Defs_GetMemorySize(void) { return 0x800000; }
u8 *Menu_GetDynamicItemText(MenuBuildEntry *entry) { (void)entry; return NULL; }
void *Menu_GetListContext(s8 *member) { return member - offsetof(GameplayCamera, messageList); }
void OnScreen_SetupFillMode(void) {}
s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon) { (void)player; (void)weapon; return 1; }

/** Every glyph is one cell wide, so the width of a line is known without the font. */
f32 Menu_MeasureLine(u8 *text, f32 sx, f32 sy) {
    (void)sy;
    return (f32)strlen((const char *)text) * sx;
}

void OnScreen_GetImageDimensions(s32 id, s32 frame, s32 *width, s32 *height) {
    (void)id;
    (void)frame;
    *width = IMAGE_W;
    *height = IMAGE_H;
}

/** The highlight of the selected entry, which no check reads. */
void OnScreen_DrawBevelBox(s32, s32, s32, s32, s32, s32, s32, s32, s32, s32) {}

void OnScreen_DrawSpriteResource(s32 id, s32 frame, f32 x, f32 y, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba) {
    (void)frame; (void)scaled; (void)rgba;
    Test_Check(s_sprite_count < RECORDS, "the recorder holds every sprite");
    s_sprites[s_sprite_count++] = (Sprite){id, x, y, scaleX, scaleY};
}

static void record_caption(MenuBuildEntry *entry, CItemInfo *placed, CItemInfo *bounds, MenuBuildState *menu) {
    (void)entry; (void)bounds; (void)menu;
    s_caption = *placed;
}

static void record_prompt(MenuBuildEntry *entry, CItemInfo *placed, CItemInfo *bounds, MenuBuildState *menu) {
    (void)entry; (void)bounds; (void)menu;
    s_prompt = *placed;
}

static void expect(bool holds, const char *what, const SplitCombo *combo, const SplitFrame *frame, int view) {
    char text[200];
    (void)snprintf(text, sizeof text, "%s: %s, %s, view %d", what, combo->name, frame->name, view + 1);
    Test_Check(holds, text);
}

static bool near_to(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

/** Draws the death dialog of g_playerDeathDialogSlotFirst in a view and checks where its three parts land. */
static void check_dialog(const SplitCombo *combo, const SplitFrame *frame, int index, GameplayCamera *camera) {
    static char line[] = "KILLED BY PLAYER ONE";
    static char *words[] = {line};
    MenuBuildItem items[3] = {{.draw = Menu_DrawMenuOptionSprite}, {.draw = record_caption}, {.draw = record_prompt}};
    MenuBuildEntry entries[3] = {
        {.type = 1, .flags = 1342177280u | ENTRY_VISIBLE, .resource = TINT_SPRITE, .definition = &items[0]},
        {.type = 0, .flags = 1025u | ENTRY_VISIBLE, .y = 40, .resource = (intptr_t)words, .definition = &items[1]},
        {.type = 1, .flags = 536936449u | ENTRY_VISIBLE, .resource = PROMPT_SPRITE, .definition = &items[2]},
    };
    MenuBuildState menu = {.selected = 2, .entries = entries, .count = 3, .openA = 1.0f, .openB = 1.0f};
    menu.owner = &camera->messageList;
    menu.context = camera;
    for (int i = 0; i < 3; ++i) {
        entries[i].index = i;
        entries[i].menu = &menu;
    }
    s_sprite_count = 0;
    Menu_DrawMenuEntries(&menu, &camera->messageList);

    /* Menu coordinates are whole reference pixels, so an edge lands within two of its place. */
    const float middle = camera->viewLeft + camera->viewWidth * 0.5f;
    expect(s_sprite_count == 1 && s_sprites[0].id == TINT_SPRITE, "the dialog draws its tint once", combo, frame, index);
    const Sprite *tint = &s_sprites[0];
    expect(near_to(tint->x, camera->viewLeft, 2.0f) &&
               near_to(tint->x + (float)IMAGE_W * tint->scaleX * s_square, camera->viewLeft + camera->viewWidth, 2.0f),
           "the tint covers the view from edge to edge", combo, frame, index);
    expect(near_to(tint->y, camera->viewTop, 2.0f) &&
               near_to(tint->y + (float)IMAGE_H * tint->scaleY, camera->viewTop + camera->viewHeight, 2.0f),
           "the tint covers the view from top to bottom", combo, frame, index);
    const float drawn = (float)strlen(line) * g_menuFontStyles[5].width * (float)g_hudReferenceViewportWidth / 284.0f * s_square;
    expect(near_to((float)s_caption.left + drawn * 0.5f, middle, 2.0f), "the caption stands in the middle of its view", combo,
           frame, index);
    expect((float)s_caption.left >= camera->viewLeft && (float)s_caption.left + drawn <= camera->viewLeft + camera->viewWidth + 1.0f,
           "the caption stays in its view", combo, frame, index);
    expect(near_to((float)Player_GetRespawnPromptCenterX(&s_prompt), middle, 1.0f), "the prompt stands in the middle of its view",
           combo, frame, index);
}

/** Draws four wheel icons in a view and checks their shape and their centre. */
static void check_wheel(const SplitCombo *combo, const SplitFrame *frame, int index, GameplayCamera *camera, float px, float py) {
    static SharedPlayer player;
    static CBarrel barrel;
    Item icons[4] = {{.slot = 0, .position = {0.0f, -0.6f, 0.0f}}, {.slot = 2, .position = {0.6f, 0.0f, 0.0f}},
                     {.slot = 4, .position = {0.0f, 0.6f, 0.0f}},  {.slot = 6, .position = {-0.6f, 0.0f, 0.0f}}};
    float sumX = 0.0f, sumY = 0.0f;
    for (int i = 0; i < 4; ++i) {
        icons[i].icon = 700 + i;
        icons[i].width = icons[i].height = 1.0f;
    }
    player.view = (void *)camera;
    barrel.m_Alpha = 1.0f;
    s_sprite_count = 0;
    TeamSelect_DrawWeaponIcons(&barrel, icons, 4, &player);
    expect(s_sprite_count == 4, "the wheel draws every icon", combo, frame, index);
    for (int i = 0; i < 4; ++i) {
        const float width = (float)IMAGE_W * s_sprites[i].scaleX * s_square, height = (float)IMAGE_H * s_sprites[i].scaleY;
        expect(near_to(width * px / (height * py), (float)IMAGE_W / (float)IMAGE_H, 0.1f), "a wheel icon keeps its shape", combo,
               frame, index);
        sumX += s_sprites[i].x + width * 0.5f;
        sumY += s_sprites[i].y + height * 0.5f;
    }
    expect(near_to(sumX * 0.25f, camera->viewLeft + camera->viewWidth * 0.5f, 0.05f) &&
               near_to(sumY * 0.25f, camera->viewTop + camera->viewHeight * 0.5f, 0.05f),
           "the wheel stands in the middle of its view", combo, frame, index);
}

/** Checks the dialog and the wheel in every view of every combo on one frame and grid, and returns the views checked. */
static int check_frame(const SplitGrid *grid, const SplitFrame *frame) {
    static GameplayCamera camera;
    int views = 0;
    const float px = frame->width / grid->width, py = frame->height / grid->height;
    g_hudReferenceViewportWidth = (s32)grid->width;
    g_hudReferenceViewportHeight = (s32)grid->height;
    s_square = Hud_FitSquareWidth(px, py);
    for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
        Com_ViewRect rects[SPLIT_COMBO_MAX_VIEWS];
        Split_ComboRects(&split_combos[c], grid, rects);
        for (int i = 0; i < split_combos[c].views; ++i, ++views) {
            camera.viewLeft = rects[i].left;
            camera.viewTop = rects[i].top;
            camera.viewWidth = rects[i].width;
            camera.viewHeight = rects[i].height;
            check_dialog(&split_combos[c], frame, i, &camera);
            check_wheel(&split_combos[c], frame, i, &camera, px, py);
        }
    }
    return views;
}

int main(void) {
    int views = 0;
    /* Style 5 of g_menuFontStyles, the style of the FRAGGED BY caption. */
    g_menuFontStyles[5] = (TextBoundsFont){.width = 6.0f, .height = 8.4f, .scaleX = 0.25f, .scaleY = 0.25f};
    for (size_t g = 0; g < SPLIT_GRID_COUNT; ++g) {
        for (size_t f = 0; f < SPLIT_FRAME_COUNT; ++f)
            views += check_frame(&split_grids[g], &split_frames[f]);
        /* The HUD is authored for a frame at least as wide as its grid, so a narrower one is not asked to hold a line. */
        for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; ++f)
            if (split_dynamic_frames[f].width * split_grids[g].height >= split_dynamic_frames[f].height * split_grids[g].width)
                views += check_frame(&split_grids[g], &split_dynamic_frames[f]);
    }
    printf("split_dialog: the dialog and the wheel stand in the middle of %d views\n", views);
    return 0;
}
