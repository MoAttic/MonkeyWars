/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The archive node ids the Enhanced edition names for its menu pointer and its options screens, checked against the
 * five cartridges' own menu archives. Two tables are read: the pointer ids (PORT/MENU_POINTER_IDS.H) and the
 * Player Options selector of each cart (code/ui/native_options_carts.h). Usage: test_menu_pointer_ids ROM_DIR,
 * where ROM_DIR holds baserom.<id>.z64 for us-rev1, us, eu, eu-x and de. An empty ROM_DIR skips the test (exit 77). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/MENU_POINTER_IDS.H"
#include "assets/ui_archive.h"

/* What native_options_carts.h needs from native_options.c, enough to read its selector table. */
typedef int16_t s16;
typedef uint8_t u8;
typedef struct OptLook { int unused; } OptLook;
static const OptLook k_main_look, k_main_look_de, k_main_look_eux;
enum { GAME_PAGE_SOUND = 6 };
static const char *test_cart_id;
static int test_cart_running(void) { return 0; }
static const char *base_version_id(int version) { (void)version; return test_cart_id; }
#define base_version_running test_cart_running
#include "../../code/ui/native_options_carts.h"

enum { ARCHIVE_ROM = 0x200000, ROM_BYTES = 0x800000 };
enum { SCREEN_PLAYER = 5, SCREEN_CHARACTER = 7, SCREEN_EQUIPMENT = 8, SCREEN_BOT = 23 };
enum { TYPE_IMAGE = 3, TYPE_TEXT = 4, TYPE_ELEMENT = 9, UNNAMED = 0xFFFF };

static int failures;
static void check(int ok, const char *cart, const char *what)
{
    if (!ok) ++failures;
    printf("%s %s: %s\n", ok ? "ok  " : "FAIL", cart, what);
}

/* The cartridge in z64 byte order, as baserom.<id>.z64 holds it: a file in another order is refused. */
static uint8_t *read_rom(const char *path)
{
    FILE *file = fopen(path, "rb");
    uint8_t *rom = malloc(ROM_BYTES);
    size_t got = file && rom ? fread(rom, 1, ROM_BYTES, file) : 0;
    if (file) fclose(file);
    if (got != ROM_BYTES || rom[0] != 0x80) {
        free(rom);
        return NULL;
    }
    return rom;
}

static const NativeUiWidget *find_id(const NativeUiArchive *archive, unsigned screen, unsigned id, unsigned *count)
{
    const NativeUiWidget *found = NULL;
    *count = 0;
    for (uint32_t i = 0; i < archive->screens[screen].widgetCount; ++i) {
        if (archive->screens[screen].widgets[i].id == id) {
            if (!found) found = &archive->screens[screen].widgets[i];
            ++*count;
        }
    }
    return found;
}

/* Each id the cart's set names is one image of its screen. */
static void image_once(const NativeUiArchive *archive, const char *cart, unsigned screen, int id, const char *what)
{
    unsigned count;
    const NativeUiWidget *node = find_id(archive, screen, (unsigned)id, &count);
    char name[96];
    snprintf(name, sizeof name, "%s is an image of screen %u", what, screen);
    check(node && node->type == TYPE_IMAGE, cart, name);
}

/* The bot screen repeats its rank images in every bot row: the id is an image and no other kind. */
static void images_only(const NativeUiArchive *archive, const char *cart, unsigned screen, int id, const char *what)
{
    int found = 0, other = 0;
    char name[96];
    for (uint32_t i = 0; i < archive->screens[screen].widgetCount; ++i) {
        const NativeUiWidget *node = &archive->screens[screen].widgets[i];
        if (node->id != id) continue;
        ++found;
        other += node->type != TYPE_IMAGE;
    }
    snprintf(name, sizeof name, "%s is an image in every row of screen %u", what, screen);
    check(found > 0 && !other, cart, name);
}

static const NativeUiWidget *child_at(const NativeUiWidget *row, int place)
{
    const NativeUiWidget *child = row->child;
    for (; child && place > 0; --place) child = child->next;
    return child;
}

/* The selector row is an element whose caption text is the cart's label and whose children at the table's places are
 * the two unnamed arrowheads, the left one to the left of the right one. */
static void selector_matches(const NativeUiArchive *archive, const char *cart, const OptSelectorIds *ids)
{
    unsigned count;
    const NativeUiWidget *row = find_id(archive, SCREEN_PLAYER, (unsigned)ids->row, &count);
    const NativeUiWidget *label = row ? child_at(row, 0) : NULL;
    const NativeUiWidget *left = row ? child_at(row, ids->arrow_left) : NULL;
    const NativeUiWidget *right = row ? child_at(row, ids->arrow_right) : NULL;
    check(row && count == 1 && row->type == TYPE_ELEMENT, cart, "the selector row is one element of the player screen");
    check(label && label->type == TYPE_TEXT && label->id == (unsigned)ids->label, cart,
          "the selector's first child is its caption text of the table's id");
    check(left && right && left != right && left->type == TYPE_IMAGE && right->type == TYPE_IMAGE &&
              left->id == UNNAMED && right->id == UNNAMED && left->rect[0] < right->rect[0],
          cart, "the selector's two arrow places hold unnamed images, the left one left of the right");
}

/* Every Back row named by the cart's table is an element of its screen with an unnamed caption text child, in each of
 * its copies: Screen 19 repeats two of its four Back rows four times, and the port captions every copy (at most 8). */
static void backs_match(const NativeUiArchive *archive, const char *cart, const OptCart *table)
{
    for (size_t i = 0; i < table->back_count; ++i) {
        const unsigned screen = (unsigned)table->backs[i].screen;
        const unsigned id = (unsigned)table->backs[i].row;
        unsigned copies = 0, good = 0;
        for (uint32_t w = 0; w < archive->screens[screen].widgetCount; ++w) {
            const NativeUiWidget *row = &archive->screens[screen].widgets[w];
            if (row->id != id) continue;
            ++copies;
            const NativeUiWidget *caption = NULL;
            for (const NativeUiWidget *c = row->child; c && !caption; c = c->next)
                if (c->type == TYPE_TEXT && c->id == UNNAMED) caption = c;
            good += row->type == TYPE_ELEMENT && caption != NULL;
        }
        char name[112];
        snprintf(name, sizeof name, "screen %u Back row %u is an element with an unnamed caption text in all %u copies",
                 screen, id, copies);
        check(copies >= 1 && copies <= 8 && good == copies, cart, name);
    }
}

static void check_cart(const char *rom_dir, const char *id, const MenuPointerIds *pointer)
{
    char path[512];
    snprintf(path, sizeof path, "%s/baserom.%s.z64", rom_dir, id);
    uint8_t *rom = read_rom(path);
    NativeUiArchive *archive = rom ? native_ui_archive_decode(rom + ARCHIVE_ROM, ROM_BYTES - ARCHIVE_ROM) : NULL;
    check(archive != NULL, id, "the menu archive decodes");
    if (!archive) {
        free(rom);
        return;
    }
    image_once(archive, id, SCREEN_CHARACTER, pointer->skin_cue, "the character skin cue");
    image_once(archive, id, SCREEN_EQUIPMENT, pointer->default_cue, "the equipment default cue");
    images_only(archive, id, SCREEN_BOT, pointer->rank_image, "the bot rank image");
    images_only(archive, id, SCREEN_BOT, pointer->rank_frame, "the bot rank frame");
    test_cart_id = id;
    const OptCart *table = running_cart("test");
    selector_matches(archive, id, table->selector);
    backs_match(archive, id, table);
    native_ui_archive_free(archive);
    free(rom);
}

int main(int argc, char **argv)
{
    static const MenuPointerIds us = MENU_POINTER_IDS_US, eux = MENU_POINTER_IDS_EU_X, de = MENU_POINTER_IDS_DE;
    static const struct { const char *id; const MenuPointerIds *ids; } carts[] = {
        {"us-rev1", &us}, {"us", &us}, {"eu", &us}, {"eu-x", &eux}, {"de", &de},
    };
    if (argc < 2 || !argv[1][0]) {
        printf("skip: no ROM_DIR\n");
        return 77;
    }
    for (size_t i = 0; i < sizeof carts / sizeof *carts; ++i) check_cart(argv[1], carts[i].id, carts[i].ids);
    return failures ? 1 : 0;
}
