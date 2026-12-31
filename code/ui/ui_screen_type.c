/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The declarations of the screen types and their check.
 */
#include "ui/ui_screen_type.h"

#include "motech/status.h"
#include "ui/design.h"

#define UI_SLOTS(list) .slots = (list), .slot_count = sizeof(list) / sizeof(list)[0]

static const UI_ScreenSlot boot_slots[] = {
    {"words", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FIXED, 200.0f, 50.0f}}};
static const UI_ScreenSlot backdrop_slots[] = {
    {"logo", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FIXED, 160.0f, 84.0f}}};
static const UI_ScreenSlot prompt_slots[] = {
    {"logo", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FIXED, 160.0f, 84.0f}},
    {"prompt", MOTECH_UI_REGION_BOTTOM, {MOTECH_UI_REGION_FIXED, 136.0f, 8.5f}}};
static const UI_ScreenSlot menu_slots[] = {
    {"rows", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FILL, 136.0f, 120.0f}}};
static const UI_ScreenSlot console_slots[] = {
    {"left_bay", MOTECH_UI_REGION_LEFT, {MOTECH_UI_REGION_FIXED, DESIGN_RAIL_W, DESIGN_RAIL_H}},
    {"glass", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FILL, 80.0f, DESIGN_ROCK_H}},
    {"right_bezel", MOTECH_UI_REGION_RIGHT, {MOTECH_UI_REGION_FIXED, DESIGN_BEZEL_W, DESIGN_BEZEL_H}}};
static const UI_ScreenSlot dialog_slots[] = {
    {"question", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FIXED, 160.0f, 64.0f}}};
static const UI_ScreenSlot cover_slots[] = {
    {"sweep", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FILL, DESIGN_MENU_W, DESIGN_MENU_H}}};

/* The frame of every steel console: the slots, the borders and the slide are one, the sounds differ. */
#define UI_CONSOLE_FRAME                                                                                                \
    .borders = {DESIGN_RAIL_W, DESIGN_ROCK_Y, DESIGN_BEZEL_W, DESIGN_MENU_H - DESIGN_ROCK_Y - DESIGN_ROCK_H},             \
    UI_SLOTS(console_slots), .in_anim = &MENU_ANIM_DOORS_IN, .out_anim = &MENU_ANIM_DOORS_OUT

/* The slide of a console that is heard both ways. */
#define UI_CONSOLE_SOUNDS .in_sound = MENU_SOUND_SLIDE, .land_sound = MENU_SOUND_LAND, .out_sound = MENU_SOUND_SLIDE

/* The slide of a console where the thud is kept for a fighter or its weapons that are locked in, so its steel lands in silence. */
#define UI_LOCKING_CONSOLE_SOUNDS .in_sound = MENU_SOUND_SLIDE, .out_sound = MENU_SOUND_SLIDE

/* A pane that grows and folds. */
#define UI_GLASS_FRAME .in_anim = &MENU_ANIM_SPRING_IN, .out_anim = &MENU_ANIM_FOLD_OUT

/* The fold of a pane that is heard both ways. */
#define UI_GLASS_SOUNDS .in_sound = MENU_SOUND_OPEN, .out_sound = MENU_SOUND_CLOSE

/* The rows of a list. */
#define UI_LIST_SOUNDS                                                                                                  \
    .move_sound = MENU_SOUND_TICK, .turn_sound = MENU_SOUND_TURN, .strap_sound = MENU_SOUND_STRAP

const UI_ScreenType UI_SCREEN_BOOT = {.name = "boot", UI_SLOTS(boot_slots), UI_GLASS_FRAME};
const UI_ScreenType UI_SCREEN_BACKDROP = {.name = "backdrop", UI_SLOTS(backdrop_slots), UI_GLASS_FRAME};
const UI_ScreenType UI_SCREEN_PROMPT = {
    .name = "prompt", .borders = {0.0f, 0.0f, 0.0f, 28.0f}, UI_SLOTS(prompt_slots), UI_GLASS_FRAME};
const UI_ScreenType UI_SCREEN_MENU = {
    .name = "menu", UI_SLOTS(menu_slots), UI_GLASS_FRAME, UI_GLASS_SOUNDS, UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_MAIN = {.name = "main",
                                      UI_SLOTS(menu_slots),
                                      .in_anim = &MENU_ANIM_MAIN_IN,
                                      .out_anim = &MENU_ANIM_MAIN_OUT,
                                      UI_GLASS_SOUNDS,
                                      UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_OPTIONS = {
    .name = "options", UI_SLOTS(menu_slots), UI_GLASS_FRAME, UI_GLASS_SOUNDS, UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_OPTIONS_STEEL = {
    .name = "options steel", UI_CONSOLE_FRAME, UI_CONSOLE_SOUNDS, UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_RESULTS = {.name = "results",
                                         UI_SLOTS(menu_slots),
                                         .in_anim = &MENU_ANIM_CALM_IN,
                                         .out_anim = &MENU_ANIM_FOLD_OUT,
                                         UI_GLASS_SOUNDS,
                                         UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_PAUSE = {.name = "pause",
                                       UI_SLOTS(menu_slots),
                                       .in_anim = &MENU_ANIM_STILL,
                                       .out_anim = &MENU_ANIM_STILL,
                                       UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_PAUSE_DIALOG = {.name = "pause dialog",
                                              UI_SLOTS(dialog_slots),
                                              .in_anim = &MENU_ANIM_STILL,
                                              .out_anim = &MENU_ANIM_STILL,
                                              UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_CONSOLE = {.name = "console", UI_CONSOLE_FRAME, UI_CONSOLE_SOUNDS, UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_FIGHTERS = {.name = "fighters",
                                          UI_CONSOLE_FRAME,
                                          UI_LOCKING_CONSOLE_SOUNDS,
                                          .move_sound = MENU_SOUND_FIGHTER,
                                          .turn_sound = MENU_SOUND_FIGHTER,
                                          .strap_sound = MENU_SOUND_STRAP};
const UI_ScreenType UI_SCREEN_RACKS = {.name = "racks",
                                       UI_CONSOLE_FRAME,
                                       UI_LOCKING_CONSOLE_SOUNDS,
                                       .move_sound = MENU_SOUND_ITEM,
                                       .turn_sound = MENU_SOUND_ITEM,
                                       .strap_sound = MENU_SOUND_STRAP};
const UI_ScreenType UI_SCREEN_MAP = {.name = "map",
                                     UI_CONSOLE_FRAME,
                                     UI_CONSOLE_SOUNDS,
                                     .move_sound = MENU_SOUND_PLACE,
                                     .turn_sound = MENU_SOUND_PLACE,
                                     .strap_sound = MENU_SOUND_STRAP};
const UI_ScreenType UI_SCREEN_MEDALS = {.name = "medals",
                                        UI_CONSOLE_FRAME,
                                        UI_CONSOLE_SOUNDS,
                                        .move_sound = MENU_SOUND_MEDAL,
                                        .turn_sound = MENU_SOUND_TURN,
                                        .strap_sound = MENU_SOUND_STRAP};
const UI_ScreenType UI_SCREEN_CAREER = {.name = "career",
                                        UI_CONSOLE_FRAME,
                                        UI_CONSOLE_SOUNDS,
                                        .strap_sound = MENU_SOUND_STRAP};
const UI_ScreenType UI_SCREEN_DIALOG = {
    .name = "dialog", UI_SLOTS(dialog_slots), UI_GLASS_FRAME, UI_GLASS_SOUNDS, UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_NOTICE = {.name = "notice",
                                        UI_SLOTS(dialog_slots),
                                        UI_GLASS_FRAME,
                                        .in_sound = MENU_SOUND_OPEN,
                                        .out_sound = MENU_SOUND_WHOOSH,
                                        UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_NOTICE_STEEL = {.name = "notice steel",
                                              UI_CONSOLE_FRAME,
                                              .in_sound = MENU_SOUND_SLIDE,
                                              .land_sound = MENU_SOUND_LAND,
                                              .out_sound = MENU_SOUND_WHOOSH,
                                              UI_LIST_SOUNDS};
const UI_ScreenType UI_SCREEN_COVER = {
    .name = "cover", UI_SLOTS(cover_slots), .in_anim = &MENU_ANIM_STILL, .out_anim = &MENU_ANIM_STILL};

/**
 * Tells whether every border of a frame has a size that is a number and not negative.
 * @param borders The borders.
 * @return True for such a frame.
 */
static bool borders_known(MoTechInsets borders)
{
    const bool sides = borders.left >= 0.0f && borders.right >= 0.0f;
    return sides && borders.top >= 0.0f && borders.bottom >= 0.0f;
}

/**
 * Tells whether a content slot names a region that holds it, a policy that never stretches and a size above zero.
 * @param slot The slot.
 * @return True for such a slot.
 */
static bool slot_known(const UI_ScreenSlot *slot)
{
    const MoTechUiRegionContent content = slot->content;
    if (!slot->name || (unsigned)slot->region >= MOTECH_UI_REGION_COUNT)
        return false;
    if ((unsigned)content.policy >= MOTECH_UI_REGION_STRETCH)
        return false;
    return content.w > 0.0f && content.h > 0.0f;
}

int UI_ScreenTypeCheck(const UI_ScreenType *type)
{
    if (!type || !type->name || type->name[0] == '\0')
        return MOTECH_ERR_INVALID;
    if (!borders_known(type->borders))
        return MOTECH_ERR_INVALID;
    if (!type->slots || type->slot_count == 0)
        return MOTECH_ERR_INVALID;
    for (size_t i = 0; i < type->slot_count; ++i)
        if (!slot_known(&type->slots[i]))
            return MOTECH_ERR_INVALID;
    if (!type->in_anim || !type->out_anim)
        return MOTECH_ERR_INVALID;
    return type->in_anim->frame == type->out_anim->frame ? MOTECH_OK : MOTECH_ERR_INVALID;
}

int UI_ScreenTypeRegions(const UI_ScreenType *type, float width, float height, MoTechRect out[MOTECH_UI_REGION_COUNT])
{
    const bool sized = width > 0.0f && height > 0.0f;
    if (!out || !sized || UI_ScreenTypeCheck(type) != MOTECH_OK)
        return MOTECH_ERR_INVALID;
    const float across = width / (float)DESIGN_MENU_W, down = height / (float)DESIGN_MENU_H;
    const float scale = across < down ? across : down;
    const MoTechInsets b = type->borders;
    return motech_ui_region_layout(width, height,
                                   (MoTechInsets){b.left * scale, b.top * scale, b.right * scale, b.bottom * scale}, out);
}
