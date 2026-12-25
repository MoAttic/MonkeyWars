/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Controller Pak units against ports, notes and sizes no card holds, and against a directory of
 * garbage bytes. Every output buffer is a heap block of exactly the documented size, so the address
 * sanitizer sees one byte too many. */
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/pak_pages.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

extern void *g_controllerPakNoteLists;

extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, u8 *name, u8 *ext, s32 *size,
                             u8 *company, u8 *code);
extern s32 Note_DeleteNote(s32 ch, s32 index);
extern s32 Note_SaveNote(s32 ch, s32 size, void *data, u8 *name, u8 *ext, u8 *code);
extern s32 Note_FindNoteByName(void *name, s32 channel, s32 *noteIndex);
extern s32 Note_ReadNoteData(s32 slot, s32 noteIndex, void *destination, s32 length);
extern s32 Note_CountFreeNotes(s32 ch, s32 *count);
extern int Note_GetFreePages(int slot, int *score);
extern s32 Note_RepairIdIfNeeded(s32 channel);
extern s32 Note_RepairId(s32 channel);
extern s32 Note_GetNoteGameName(s32 index, s32 entry, char **out);
extern s32 Note_GetNoteExtension(s32 index, s32 entry, char **out);
extern s32 Note_GetNotePageCount(s32 index, s32 entry, s32 *out);
extern s32 Note_RefreshNotes(s32 ch);
extern s32 Note_UpdateStatus(s32 ch);
extern s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no,
                                   u8 *ext_name, u8 *company, u8 *code);
extern void Note_ProbeStatus(s32 kind);
extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);
extern s32 Note_FindFreeNoteExtension(s32 ch, u8 *ext);
extern s32 Note_NeedsIdRepair(s32 index);
extern s32 Note_ProbeAccessoryPresence(s32 channel);
extern void Note_DecodeNoteText(u8 *encodedText, u8 *noteText, s32 characterCount);
extern void Note_EncodeNoteText(u8 *text, s8 *encodedText, s32 characterCount);
extern s32 Note_ContainsInvalidNameByte(u8 *text, s32 count);
extern u32 Note_BytesToPakPages(u32 bytes);
extern u32 Note_Crc32(u8 *data, u32 byteCount, u32 initialCrc);

enum { PORTS = 4, NOTES = 16, NAME_CODES = 16, CARD_BYTES = 123 * 256 };

static const s32 k_bad_ports[] = {INT_MIN, -1000, -1, PORTS, PORTS + 1, 1337, INT_MAX};
static const s32 k_bad_entries[] = {INT_MIN, -1, NOTES, NOTES + 1, 419, INT_MAX};
static const s32 k_bad_sizes[] = {INT_MIN, -1, 0, CARD_BYTES + 1, 0x10000, INT_MAX - 0xFF, INT_MAX};

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static void *block(size_t bytes, int fill) {
    void *memory = malloc(bytes);
    Test_Check(memory != NULL, "the test has memory");
    memset(memory, fill, bytes);
    return memory;
}

static void set_ports(int state, int status) {
    for (int port = 0; port < PORTS; ++port) {
        g_controllerPakChannelStates[port] = state;
        g_controllerPakChannelStatuses[port] = status;
    }
}

/** Every entry point refuses a port that does not exist and writes nothing. */
static void check_bad_ports(PakDirectory *directories) {
    set_ports(3, 0);
    g_controllerPakNoteLists = directories;
    for (size_t i = 0; i < COUNT_OF(k_bad_ports); ++i) {
        const s32 port = k_bad_ports[i];
        s32 word = 77, other = 78, third = 79;
        u8 bytes[32] = {0};
        char *text = NULL;

        Test_Check(Note_ReadNoteInfo(port, 0, &word, bytes, bytes, &other, bytes, bytes) == -2,
                   "info: no such port");
        Test_Check(Note_DeleteNote(port, 0) == -2, "delete: no such port");
        Test_Check(Note_SaveNote(port, 16, bytes, bytes, bytes, bytes) == -2, "save: no such port");
        Test_Check(Note_FindNoteByName("A", port, &word) == 0, "find: no such port");
        Test_Check(Note_ReadNoteData(port, 0, bytes, 16) == -2, "read: no such port");
        Test_Check(Note_CountFreeNotes(port, &word) == -2, "count: no such port");
        Test_Check(Note_GetFreePages(port, &word) == -2, "pages: no such port");
        Test_Check(Note_RepairIdIfNeeded(port) == -2 && Note_RepairId(port) == -2,
                   "repair: no such port");
        Test_Check(Note_GetNoteGameName(port, 0, &text) == -2, "name: no such port");
        Test_Check(Note_GetNoteExtension(port, 0, &text) == -2, "extension: no such port");
        Test_Check(Note_GetNotePageCount(port, 0, &word) == -2, "page count: no such port");
        Test_Check(Note_RefreshNotes(port) == -2, "refresh: no such port");
        Test_Check(Note_UpdateStatus(port) == 0, "status update: no such port");
        Test_Check(Note_CreateAndWriteNote(port, 16, bytes, bytes, &third, bytes, bytes, bytes) ==
                       -2,
                   "create: no such port");
        Note_ProbeStatus(port);
        Test_Check(Note_GetStatus(port) == -2, "status: no such port");
        Test_Check(Note_IsChannelReady(port) == 0, "ready: no such port");
        Test_Check(Note_FindFreeNoteExtension(port, bytes) == -2, "free extension: no such port");
        Test_Check(Note_NeedsIdRepair(port) == 0, "id repair: no such port");
        Test_Check(Note_ProbeAccessoryPresence(port) == 0, "accessory: no such port");
        Test_Check(word == 77 && other == 78 && third == 79 && text == NULL && bytes[0] == 0,
                   "a refused port writes nothing");
    }
}

/** A card that is not ready, an entry outside the directory and a directory that was never claimed.
 */
static void check_bad_entries(PakDirectory *directories) {
    u8 bytes[32] = {0};
    s32 word = 5;
    char *text = NULL;

    for (int state = -1; state <= 4; ++state) {
        if (state == 3)
            continue;
        set_ports(state, 0);
        Test_Check(Note_ReadNoteInfo(0, 0, &word, bytes, bytes, &word, bytes, bytes) == -2,
                   "info: card not ready");
        Test_Check(Note_DeleteNote(0, 0) == -2 && Note_GetStatus(0) == -2,
                   "delete and status: card not ready");
        Test_Check(Note_IsChannelReady(0) == (state == 2), "only state two waits for its setup");
    }
    set_ports(3, 0);
    for (size_t i = 0; i < COUNT_OF(k_bad_entries); ++i) {
        const s32 entry = k_bad_entries[i];
        Test_Check(Note_ReadNoteInfo(0, entry, &word, bytes, bytes, &word, bytes, bytes) == -2,
                   "info: no such note");
        Test_Check(Note_DeleteNote(0, entry) == -1, "delete: no such note");
        Test_Check(Note_ReadNoteData(0, entry, bytes, 16) == -1, "read: no such note");
        Test_Check(Note_GetNoteGameName(0, entry, &text) == -2, "name: no such note");
        Test_Check(Note_GetNoteExtension(0, entry, &text) == -2, "extension: no such note");
        Test_Check(Note_GetNotePageCount(0, entry, &word) == -2, "page count: no such note");
    }
    for (size_t i = 0; i < COUNT_OF(k_bad_sizes); ++i) {
        const s32 size = k_bad_sizes[i];
        s32 file = 9;
        Test_Check(Note_SaveNote(0, size, NULL, NULL, NULL, NULL) == -1,
                   "save: no card holds the size");
        Test_Check(Note_ReadNoteData(0, 0, NULL, size) == -1, "read: no card holds the size");
        Test_Check(Note_CreateAndWriteNote(0, size, NULL, NULL, &file, NULL, NULL, NULL) == -1 &&
                       file == 9,
                   "create: no card holds the size");
    }
    g_controllerPakNoteLists = NULL;
    Test_Check(Note_ReadNoteInfo(0, 0, &word, bytes, bytes, &word, bytes, bytes) == -2,
               "info: no directory");
    Test_Check(Note_DeleteNote(0, 0) == -1 && Note_FindNoteByName("", 0, NULL) == 0,
               "delete and find: no directory");
    Test_Check(Note_CountFreeNotes(0, &word) == -2 && Note_GetFreePages(0, &word) == -2,
               "counts: no directory");
    Test_Check(Note_RefreshNotes(0) == -2, "refresh: no directory");
    Test_Check(Note_FindFreeNoteExtension(0, bytes) == -1, "free extension: no directory");
    g_controllerPakNoteLists = directories;
}

/** Reads the note through heap blocks of the documented sizes. */
static s32 read_info(s32 port, s32 note, char name[17], char ext[4], s32 *size) {
    u8 *name_out = block(NAME_CODES + 1, 'x'), *ext_out = block(4, 'x'), *company = block(3, 'x'),
       *code = block(5, 'x');
    s32 exists = -1;

    Test_Check(Note_ReadNoteInfo(port, note, &exists, name_out, ext_out, size, company, code) == 0,
               "the note reads");
    if (exists) {
        Test_Check(company[2] == 0 && code[4] == 0, "the two codes end");
        memcpy(name, name_out, NAME_CODES + 1);
        memcpy(ext, ext_out, 4);
    }
    free(name_out);
    free(ext_out);
    free(company);
    free(code);
    return exists;
}

/** A directory of all ones and one of all zeroes: every field stays inside its buffer. */
static void check_corrupt_directory(PakDirectory *directories) {
    char name[17], ext[4];
    s32 size = 0, word = 0, pages = 0;
    u8 *free_ext = block(4, 0);

    set_ports(3, 0);
    memset(directories, 0xFF, PORTS * sizeof *directories);
    Test_Check(read_info(3, NOTES - 1, name, ext, &size) == 1, "a note of ones exists");
    Test_Check(strcmp(name, "~~~~~~~~~~~~~~~~") == 0 && strcmp(ext, "~~~") == 0,
               "codes past the alphabet read as tildes");
    Test_Check(size == 0x00FFFFFF, "the size is whole blocks of an unsigned word");
    Test_Check(Note_GetNotePageCount(0, 0, &pages) == 0 && pages == 0x01000000,
               "the page count rounds up");
    Test_Check(Note_CountFreeNotes(0, &word) == 0 && word == 0, "a full card has no free note");
    Test_Check(Note_FindNoteByName("~~~~~~~~~~~~~~~~", 0, &word) == 1 && word == 0,
               "the first of equal names");
    Test_Check(Note_FindNoteByName("~~~~~~~~~~~~~~~~~", 0, &word) == 0,
               "a longer name matches no note");
    Test_Check(Note_FindFreeNoteExtension(0, free_ext) == 0 && strcmp((char *)free_ext, "A") == 0,
               "extensions of other programs take no letter");
    directories[0].free = INT_MIN;
    Test_Check(Note_GetFreePages(0, &word) == 0 && word == INT_MIN / 256,
               "a negative free count divides");

    memset(directories, 0, PORTS * sizeof *directories);
    Test_Check(read_info(0, 0, name, ext, &size) == 0, "a note of zeroes is empty");
    Test_Check(Note_CountFreeNotes(0, &word) == 0 && word == NOTES,
               "an empty card has every note free");
    directories[0].notes[0].file_size = 1;
    Test_Check(read_info(0, 0, name, ext, &size) == 1 && name[0] == 0 && ext[0] == 0 && size == 0,
               "blank names of a one byte note are empty");

    g_controllerPakChannelStatuses[0] = -4;
    word = 99;
    Test_Check(Note_CountFreeNotes(0, &word) == -4 && word == 0, "a broken card counts nothing");
    Test_Check(Note_GetFreePages(0, &word) == -4 && word == 0, "a broken card has no pages");
    Test_Check(Note_NeedsIdRepair(0) == 1, "status minus four asks for the repair");
    free(free_ext);
}

/** All sixteen extension letters taken, one by one. */
static void check_extension_letters(PakDirectory *directories) {
    u8 *ext = block(4, 0);
    u8 letter[1];
    s8 code[1];

    set_ports(3, 0);
    memset(directories, 0, PORTS * sizeof *directories);
    for (int note = 0; note < NOTES; ++note) {
        Test_Check(Note_FindFreeNoteExtension(0, ext) == 0 && ext[0] == 'A' + note && ext[1] == 0,
                   "the next letter");
        letter[0] = ext[0];
        Note_EncodeNoteText(letter, code, 1);
        directories[0].notes[note].file_size = 256;
        directories[0].notes[note].ext_name[0] = (char)code[0];
    }
    Test_Check(Note_FindFreeNoteExtension(0, ext) == -1, "no letter is left");
    free(ext);
}

/** The text codec, the name check, the page rounding and the checksum at their ends. */
static void check_codec(void) {
    static const s32 lengths[] = {1, 3, 16, 419};

    for (size_t i = 0; i < COUNT_OF(lengths); ++i) {
        const s32 n = lengths[i];
        u8 *codes = block((size_t)n, 0xFF), *text = block((size_t)n, 'x');

        Note_DecodeNoteText(codes, text, n);
        Test_Check(text[n - 1] == 0, "a decoded text ends inside its buffer");
        Test_Check(n == 1 || text[0] == '~', "a code past the alphabet is a tilde");
        for (s32 at = 0; at < n; ++at)
            text[at] = (u8)(at * 37 + 1);
        Note_EncodeNoteText(text, (s8 *)codes, n);
        for (s32 at = 0; at < n; ++at)
            Test_Check(codes[at] < 66, "every byte encodes inside the alphabet");
        free(codes);
        free(text);
    }
    u8 untouched = 'q';
    Note_DecodeNoteText(NULL, &untouched, 0);
    Note_DecodeNoteText(NULL, &untouched, -1);
    Note_DecodeNoteText(NULL, &untouched, INT_MIN);
    Note_EncodeNoteText(NULL, NULL, INT_MIN);
    Test_Check(untouched == 'q', "no characters write nothing");
    Test_Check(Note_ContainsInvalidNameByte(NULL, -1) == 0 &&
                   Note_ContainsInvalidNameByte(NULL, INT_MIN) == 0,
               "no bytes hold no tilde");
    Test_Check(Note_ContainsInvalidNameByte((u8 *)"~", 0) == 1 &&
                   Note_ContainsInvalidNameByte((u8 *)"a", 0) == 0,
               "a count of zero checks one byte");

    Test_Check(Note_BytesToPakPages(0) == 0 && Note_BytesToPakPages(1) == 1 &&
                   Note_BytesToPakPages(256) == 1 && Note_BytesToPakPages(257) == 2 &&
                   Note_BytesToPakPages(UINT32_MAX) == 0x01000000u,
               "pages round up without wrapping");
    u8 digits[] = "123456789";
    Test_Check(Note_Crc32(digits, 9, 0) == 0xCBF43926u, "the check value of the polynomial");
    Test_Check(Note_Crc32(digits + 4, 5, Note_Crc32(digits, 4, 0)) == 0xCBF43926u,
               "the checksum continues");
    Test_Check(Note_Crc32(NULL, 0, 0) == 0 && Note_Crc32(NULL, 0, UINT32_MAX) == UINT32_MAX,
               "no bytes keep the running value");
}

/** The router of the card pages refuses a missing action, another owner and a kind it has no row
 * for. */
static void check_pak_router(void) {
    static const int owners[] = {INT_MIN, -1, 0, 18, 20, 28, 30, INT_MAX};
    MwuiAction action = {0};

    Test_Check(G_MenuPakAction(PAK_OWNER_PAGES, NULL) == MOTECH_ERR_INVALID, "no action");
    for (size_t i = 0; i < COUNT_OF(owners); ++i)
        Test_Check(G_MenuPakAction(owners[i], &action) == MOTECH_ERR_NOT_FOUND,
                   "no card page of that owner");
    action.kind = MWUI_ACT_NONE;
    action.id = INT_MIN;
    Test_Check(G_MenuPakAction(PAK_OWNER_DIALOG, &action) == MOTECH_OK, "nothing to do");
    action.kind = MWUI_ACT_LEVEL;
    Test_Check(G_MenuPakAction(PAK_OWNER_PAGES, &action) == MOTECH_ERR_INVALID,
               "no row of the card has a level");
    action.kind = 1337;
    Test_Check(G_MenuPakAction(PAK_OWNER_PAGES, &action) == MOTECH_ERR_INVALID, "no such kind");
}

int main(void) {
    PakDirectory *directories = block(PORTS * sizeof *directories, 0);

    check_bad_ports(directories);
    check_bad_entries(directories);
    check_corrupt_directory(directories);
    check_extension_letters(directories);
    check_codec();
    check_pak_router();
    g_controllerPakNoteLists = NULL;
    free(directories);
    return 0;
}
