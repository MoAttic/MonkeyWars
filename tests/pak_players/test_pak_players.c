/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The player note of a Controller Pak is the cartridge's note, byte for byte. The real PAKInterface_ReadRecordsNote and
   PAKInterface_SavePlayerRecords run over a pak file; only the note layer under them is faked: it hands out the note
   payload of the file and keeps the payload the game asks to save.

   Fixtures (tests/pak_players/fixtures, each a 32 KiB .mpk):
     oracle-<version>.mpk  a pak the original cartridge wrote with one player, made on the CakeTaste64 oracle.
     legacy-owner.mpk      a pak the port wrote before the notes kept the cartridge's order (the owner's, one player A). */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/NAME.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FRONTEND/PAKMENU.H"
#include "input/in_pakfmt.h"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern s32 PAKInterface_ReadRecordsNote(s32 player, s32 channel);
extern s32 PAKInterface_SavePlayerRecords(s32 channel);
extern void PAKInterface_ScrollNoteList(s32 player, s32 direction);

#define GUEST_BASE 0x80100000u
#define NOTE_BYTES 1608
#define EXPECT_OK 1

static struct {
    struct PakMenuController menu;
    char strings[64];
    struct MenuWidget label_widget[3];
    struct MenuWidget list_widget;
} arena;

void *guest_pointer(unsigned int word)
{
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena)
        return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host)
{
    if (host == 0)
        return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

N64cGuestPtr g_pakProfileScreenState;
N64cGuestPtr g_pakProfileGameNameFixed, g_pakLegacySnapshotGameNameFixed;

static s32 last_widget_id;

/* The note layer: one payload to read, and what the game asked to write or rewrite. */
static unsigned char note_payload[1792];
static int note_present;
static int deleted, rewritten_calls, panel_refreshes;
static unsigned char saved[1792], rewritten[1792];
static int saved_size, saved_calls;
static char saved_name[16], saved_code[8];

s32 Note_ReadNoteData(s32 slot, s32 noteIndex, s32 destination, s32 length)
{
    (void)slot;
    (void)noteIndex;
    if (!note_present)
        return -1;
    memcpy(guest_pointer((unsigned int)destination), note_payload, (size_t)length);
    return 0;
}
s32 Note_DeleteNote(s32 ch, s32 index)
{
    (void)ch;
    (void)index;
    deleted++;
    return 0;
}
s32 Note_RewriteNoteData(s32 ch, s32 noteIndex, s32 length, void *data)
{
    (void)ch;
    (void)noteIndex;
    memcpy(rewritten, data, (size_t)length);
    rewritten_calls++;
    return 0;
}
s32 Note_FindNoteByName(void *name, s32 channel, s32 *noteIndex)
{
    (void)name;
    (void)channel;
    (void)noteIndex;
    return 0;
}
s32 Note_GetFreePages(s32 ch, s32 *pages)
{
    (void)ch;
    *pages = 100;
    return 0;
}
s32 Note_CountFreeNotes(s32 ch, s32 *notes)
{
    (void)ch;
    *notes = 5;
    return 0;
}
u32 Note_BytesToPakPages(u32 bytes) { return (bytes + 0xFF) >> 8; }
s32 Note_FindFreeNoteExtension(s32 ch, char *extension)
{
    (void)ch;
    strcpy(extension, "A");
    return 0;
}
s32 Note_SaveNote(s32 ch, s32 size, void *data, char *name, char *ext, char *code)
{
    (void)ch;
    (void)ext;
    assert(size <= (s32)sizeof saved);
    memcpy(saved, data, (size_t)size);
    saved_size = size;
    saved_calls++;
    strncpy(saved_name, name, sizeof saved_name - 1);
    strncpy(saved_code, code, sizeof saved_code - 1);
    return 0;
}
char *XPlus_CopyString(char *dst, char *src) { return strcpy(dst, src); }
void *XPlus_CopyBytes(void *dst, const void *src, s32 bytes) { return memcpy(dst, src, (size_t)bytes); }
void PAKInterface_RefreshPlayerPanel(s32 player)
{
    (void)player;
    panel_refreshes++;
}
int PAKInterface_GetRecordsNoteSize(void) { return NOTE_BYTES; }
struct MenuWidget *Node_FindWidgetByResourceId(void *root, s32 identifier)
{
    (void)root;
    last_widget_id = identifier;
    return &arena.list_widget;
}

/* A pak file: the note table, the page chain and the payload of the player note (the one of the cartridge game codes
   of the five versions, publisher 51, whose chain is seven pages). */
static int load_pak_note(const char *name)
{
    static const char *const codes[] = {"NRWE", "NRWD", "NRWP", "NT2X", "NRWX"};
    char path[512];
    unsigned char *pak;
    FILE *file;
    int found = 0;

    snprintf(path, sizeof path, "%s/%s", PAK_FIXTURES, name);
    file = fopen(path, "rb");
    if (!file) {
        printf("FAIL cannot open %s\n", path);
        exit(1);
    }
    pak = malloc(0x8000);
    assert(fread(pak, 1, 0x8000, file) == 0x8000);
    fclose(file);
    memset(note_payload, 0, sizeof note_payload);
    for (int n = 0; n < 16 && !found; n++) {
        const unsigned char *note = pak + 0x300 + n * 32;
        int match = 0, pages = 0;
        unsigned page = (unsigned)((note[6] << 8) | note[7]);
        for (size_t c = 0; c < sizeof codes / sizeof codes[0]; c++)
            match |= memcmp(note, codes[c], 4) == 0;
        if (!match || memcmp(note + 4, "51", 2) != 0 || note[8] == 0)
            continue;
        while (page != 1 && pages < 7) {
            memcpy(note_payload + pages * 256, pak + page * 256, 256);
            page = (unsigned)((pak[0x100 + page * 2] << 8) | pak[0x100 + page * 2 + 1]);
            pages++;
        }
        found = pages == 7 && page == 1;
    }
    free(pak);
    note_present = found;
    return found;
}

static struct PakMenuController *menu(void) { return &arena.menu; }

extern unsigned char g_controllerPakFilenameAlphabet[];

/* The note name the game writes is its title through the character table (Note_EncodeUppercaseFilename): the byte
   of each letter is its index in the table. The cartridge names its note with the same bytes, so a host that reads the
   table at the other end of its halfwords writes a name the cartridge does not find. */
static void note_name_is_the_cartridge_name(const char *fixture)
{
    char path[512];
    unsigned char pak[0x8000], name[16], card[16];
    const char *title = "RAGE WARS";
    FILE *file;
    snprintf(path, sizeof path, "%s/%s", PAK_FIXTURES, fixture);
    file = fopen(path, "rb");
    assert(file && fread(pak, 1, sizeof pak, file) == sizeof pak);
    fclose(file);
    memcpy(card, pak + 0x300 + 0x10, 16);
    memset(name, 0, sizeof name);
    for (int i = 0; title[i]; i++) {
        int j;
        for (j = 0; j < 66; j++)
            if ((unsigned char)title[i] == g_controllerPakFilenameAlphabet[j]) {
                name[i] = (unsigned char)j;
                break;
            }
    }
    if (memcmp(name, card, 16) != 0) {
        printf("FAIL note name differs from the cartridge's in %s\n", fixture);
        exit(1);
    }
    printf("%s: note name equals the cartridge's\n", fixture);
}

static void reset(void)
{
    memset(&arena, 0, sizeof arena);
    g_pakProfileScreenState.gword = GUEST_BASE;
    strcpy(arena.strings, "RAGE WARS");
    strcpy(arena.strings + 16, "NRWE");
    g_pakProfileGameNameFixed.gword = n64c_guest_word(arena.strings);
    g_pakLegacySnapshotGameNameFixed.gword = n64c_guest_word(arena.strings + 16);
    deleted = rewritten_calls = panel_refreshes = saved_calls = 0;
    memset(saved, 0, sizeof saved);
    memset(rewritten, 0, sizeof rewritten);
}

static u32 word_be(const unsigned char *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }

/* The cartridge's player note loads: its players are found, no note is deleted, nothing is written back. */
static void reads_cartridge_pak(const char *fixture)
{
    const unsigned char *card;
    reset();
    assert(load_pak_note(fixture));
    card = note_payload;
    assert(word_be(card + 0x644) == in_pakfmt_crc32(card, 1600, 7));
    assert(PAKInterface_ReadRecordsNote(0, 0) == EXPECT_OK);
    assert(deleted == 0 && rewritten_calls == 0);
    assert(menu()->players[0].state != 2);
    /* the record the cartridge made: its first profile carries a name and the chosen profile id as the cartridge stored it */
    assert(menu()->players[0].records[0].name[0] != 0);
    assert((u32)menu()->players[0].profile == word_be(card + 0x640));
    assert((u32)menu()->players[0].records[0].time == word_be(card + 8));
    printf("%s: players found, profile id %u\n", fixture, (unsigned)menu()->players[0].profile);
}

/* The port's own earlier note (host byte order) is read once and written back in the cartridge's order. */
static void converts_legacy_pak(void)
{
    reset();
    assert(load_pak_note("legacy-owner.mpk"));
    assert(PAKInterface_ReadRecordsNote(0, 0) == EXPECT_OK);
    assert(deleted == 0);
    assert(menu()->players[0].records[0].name[0] == 'A');
    assert((u32)menu()->players[0].profile == 9669582u && (u32)menu()->players[0].records[0].time == 9669582u);
    assert(rewritten_calls == 1);
    assert(word_be(rewritten + 0x644) == in_pakfmt_crc32(rewritten, 1600, 7));
    assert(word_be(rewritten + 0x640) == 9669582u && word_be(rewritten + 8) == 9669582u);
    /* a second read of the rewritten bytes is the cartridge's own and needs no more writing */
    memcpy(note_payload, rewritten, sizeof note_payload);
    rewritten_calls = 0;
    assert(PAKInterface_ReadRecordsNote(0, 0) == EXPECT_OK && rewritten_calls == 0 && deleted == 0);
    printf("legacy-owner.mpk: converted\n");
}

/* A note whose checksum fits neither order is damaged: it is deleted and the player panel returns to its error state. */
static void deletes_damaged_note(void)
{
    reset();
    assert(load_pak_note("legacy-owner.mpk"));
    note_payload[20] ^= 0x40;
    assert(PAKInterface_ReadRecordsNote(0, 0) == 0);
    assert(deleted == 1 && menu()->players[0].state == 2);
    printf("damaged note: deleted\n");
}

/* The port saves the very bytes the cartridge saved for the same four records. */
static void saves_cartridge_bytes(const char *fixture)
{
    unsigned char card[1792];
    reset();
    assert(load_pak_note(fixture));
    memcpy(card, note_payload, sizeof card);
    assert(PAKInterface_ReadRecordsNote(0, 0) == EXPECT_OK);
    memset(&menu()->packet, 0, sizeof menu()->packet);
    assert(PAKInterface_SavePlayerRecords(0) == 1);
    assert(saved_calls == 1 && saved_size == NOTE_BYTES);
    assert(memcmp(saved, card, NOTE_BYTES) == 0);
    assert(strcmp(saved_name, "RAGE WARS") == 0);
    printf("%s: saved bytes equal the cartridge's\n", fixture);
}

/* The pak the port writes: the owner's player A from the port's earlier pak is read, saved again through the real
   writer and laid into the cartridge's card (the note table and page chain of the oracle's pak), the title encoded
   through the real character table. PAK_WRITE_OUT names the file; the oracle loads it in the proof run. */
static void writes_port_pak(const char *out_path)
{
    unsigned char pak[0x8000], name[16];
    char path[512];
    FILE *file;
    unsigned page;
    int pages = 0;
    reset();
    assert(load_pak_note("legacy-owner.mpk"));
    assert(PAKInterface_ReadRecordsNote(0, 0) == EXPECT_OK);
    assert(PAKInterface_SavePlayerRecords(0) == 1 && saved_size == NOTE_BYTES);
    snprintf(path, sizeof path, "%s/oracle-us-rev1.mpk", PAK_FIXTURES);
    file = fopen(path, "rb");
    assert(file && fread(pak, 1, sizeof pak, file) == sizeof pak);
    fclose(file);
    memset(name, 0, sizeof name);
    for (int i = 0; saved_name[i]; i++)
        for (int j = 0; j < 66; j++)
            if ((unsigned char)saved_name[i] == g_controllerPakFilenameAlphabet[j]) {
                name[i] = (unsigned char)j;
                break;
            }
    memcpy(pak + 0x300 + 0x10, name, 16);
    page = (unsigned)((pak[0x300 + 6] << 8) | pak[0x300 + 7]);
    while (page != 1 && pages < 7) {
        unsigned char *dst = pak + page * 256;
        memset(dst, 0, 256);
        if (pages * 256 < NOTE_BYTES)
            memcpy(dst, saved + pages * 256, (NOTE_BYTES - pages * 256) < 256 ? (size_t)(NOTE_BYTES - pages * 256) : 256);
        page = (unsigned)((pak[0x100 + page * 2] << 8) | pak[0x100 + page * 2 + 1]);
        pages++;
    }
    assert(pages == 7);
    file = fopen(out_path, "wb");
    assert(file && fwrite(pak, 1, sizeof pak, file) == sizeof pak);
    fclose(file);
    printf("port pak written: %s\n", out_path);
}

static unsigned int word_in_arena(const void *host)
{
    return (unsigned int)((__UINTPTR_TYPE__)host - (__UINTPTR_TYPE__)&arena) + GUEST_BASE;
}

/* One step of the note list cursor and its window, then the three row labels and the code of the entry under the
   cursor. The window keeps the cursor in its three rows and starts at 13 at the most. */
struct note_step {
    int player, direction, slot, scroll, want_slot, want_scroll;
};

static void step_note_list(struct note_step step)
{
    const int player = step.player, slot = step.slot, scroll = step.scroll;
    const int want_slot = step.want_slot, want_scroll = step.want_scroll;
    struct PakProfilePanelState *panel = &menu()->players[player];
    const PakDisplayName *names = (const PakDisplayName *)(const void *)panel->noteTexts; /* 16 entries, slot 15 reads the last */
    int row;
    panel->slot = slot;
    panel->scroll = scroll;
    for (row = 0; row < 3; row++) {
        panel->labels[row].gword = word_in_arena(&arena.label_widget[row]);
        arena.label_widget[row].alpha = 0;
    }
    panel->menuWidget.gword = word_in_arena(&arena.list_widget);
    last_widget_id = 0;
    PAKInterface_ScrollNoteList(player, step.direction);
    assert(panel->slot == want_slot && panel->scroll == want_scroll);
    for (row = 0; row < 3; row++) {
        assert(arena.label_widget[row].alpha == 0xFF);
        assert(arena.label_widget[row].text.gword == word_in_arena(names[want_scroll + row].text));
    }
    assert(last_widget_id == 726);
    assert(arena.list_widget.text.gword == word_in_arena(names[want_slot].code));
}

static void scrolls_note_list(void)
{
    g_pakProfileScreenState.gword = GUEST_BASE;
    /* player, direction, slot, scroll, then the slot and scroll wanted */
    step_note_list((struct note_step){1, 1, 0, 0, 1, 0});    /* forward inside the window */
    step_note_list((struct note_step){1, 1, 2, 0, 3, 1});    /* forward past the window scrolls it */
    step_note_list((struct note_step){1, 1, 14, 11, 15, 12});
    step_note_list((struct note_step){1, 1, 15, 12, 15, 12}); /* the last slot stays */
    step_note_list((struct note_step){2, 1, 14, 12, 15, 13}); /* the window stops at 13 */
    step_note_list((struct note_step){1, -1, 0, 0, 0, 0});    /* back at the first slot stays */
    step_note_list((struct note_step){1, -1, 3, 3, 2, 2});    /* back past the window scrolls it */
    step_note_list((struct note_step){3, -1, 5, 3, 4, 3});    /* back inside the window */
    step_note_list((struct note_step){3, 0, 1, 1, 0, 0});     /* any direction but 1 is back */
}

int main(void)
{
    static const char *const oracle[] ={"oracle-us-rev1.mpk", "derived-us.mpk", "derived-eu.mpk",
                                         "derived-eu-french.mpk", "derived-eu-x.mpk", "derived-de.mpk"};
    for (size_t i = 0; i < sizeof oracle / sizeof oracle[0]; i++) {
        note_name_is_the_cartridge_name(oracle[i]);
        reads_cartridge_pak(oracle[i]);
        saves_cartridge_bytes(oracle[i]);
    }
    scrolls_note_list();
    converts_legacy_pak();
    deletes_damaged_note();
    if (getenv("PAK_WRITE_OUT"))
        writes_port_pak(getenv("PAK_WRITE_OUT"));
    printf("pak players passed\n");
    return 0;
}
