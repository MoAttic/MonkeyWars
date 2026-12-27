/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The declarations of the screen types and their check.
 */
#include "ui/ui_screen_type.h"

#include "motech/status.h"
#include "ui/design.h"
#include "ui/mwui_transition.h"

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
static const UI_ScreenSlot wipe_slots[] = {
    {"sweep", MOTECH_UI_REGION_CENTER, {MOTECH_UI_REGION_FILL, DESIGN_MENU_W, DESIGN_MENU_H}}};

const UI_ScreenType UI_SCREEN_BOOT = {.name = "boot", UI_SLOTS(boot_slots)};
const UI_ScreenType UI_SCREEN_BACKDROP = {.name = "backdrop", UI_SLOTS(backdrop_slots)};
const UI_ScreenType UI_SCREEN_PROMPT = {.name = "prompt", .borders = {0.0f, 0.0f, 0.0f, 28.0f},
                                        UI_SLOTS(prompt_slots)};
const UI_ScreenType UI_SCREEN_MENU = {.name = "menu", UI_SLOTS(menu_slots), .sounds = UI_SOUNDS_ALL};
const UI_ScreenType UI_SCREEN_PAUSE = {
    .name = "pause", UI_SLOTS(menu_slots), .sounds = UI_SOUNDS_ALL & ~UI_SOUNDS(MENU_ACT_OPEN)};
const UI_ScreenType UI_SCREEN_CONSOLE = {
    .name = "console",
    .borders = {DESIGN_RAIL_W, DESIGN_ROCK_Y, DESIGN_BEZEL_W, DESIGN_MENU_H - DESIGN_ROCK_Y - DESIGN_ROCK_H},
    UI_SLOTS(console_slots), .sounds = UI_SOUNDS_ALL};
const UI_ScreenType UI_SCREEN_DIALOG = {.name = "dialog", UI_SLOTS(dialog_slots), .sounds = UI_SOUNDS_ALL};
const UI_ScreenType UI_SCREEN_NOTICE = {
    .name = "notice", UI_SLOTS(dialog_slots), .sounds = UI_SOUNDS_ALL & ~UI_SOUNDS(MENU_ACT_OPEN), .hushed = true};
const UI_ScreenType UI_SCREEN_WIPE = {.name = "wipe", UI_SLOTS(wipe_slots), .sounds = UI_SOUNDS_ALL};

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
    return (type->sounds & ~UI_SOUNDS_ALL) == 0u ? MOTECH_OK : MOTECH_ERR_INVALID;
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

unsigned UI_ScreenTypeMuted(const UI_ScreenType *type)
{
    unsigned muted = 0;
    if ((type->sounds & UI_SOUNDS(MENU_ACT_OPEN)) == 0u)
        muted |= (unsigned)MWUI_EVENT_OPEN_SOUND;
    if ((type->sounds & UI_SOUNDS(MENU_ACT_CLOSE)) == 0u)
        muted |= (unsigned)MWUI_EVENT_CLOSE_SOUND;
    if ((type->sounds & UI_SOUNDS(MENU_ACT_MOVE)) == 0u)
        muted |= (unsigned)MWUI_EVENT_MOVE_SOUND;
    return muted;
}
