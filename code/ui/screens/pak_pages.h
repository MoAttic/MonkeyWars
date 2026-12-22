/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages: nine UI_Scene trees for screens 19 and 29 over the card store of the Input plugin.
 *
 * Screen 19 holds the slot list, the profile list, the name entry and the note list. Screen 29 is the dialog layer over
 * it: the note menu, the erase confirmation, the DexDrive page, the result notice and the no players page. The model
 * under the pages reads and writes the card only through IN_PakRead and IN_PakWrite.
 */
#ifndef PAK_PAGES_H
#define PAK_PAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "input/in_cpak.h"
#include "input/in_pakfmt.h"
#include "ui/mwui_input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The screen owner ids of the Controller Pak. */
enum { PAK_OWNER_PAGES = 19, PAK_OWNER_DIALOG = 29 };

/** The nine pages. */
typedef enum PakPage {
    PAK_PAGE_SLOTS = 0,   /* screen 19: one row per controller slot, the DexDrive row and Back */
    PAK_PAGE_PROFILES,    /* screen 19: the four player profiles of the card */
    PAK_PAGE_NAME,        /* screen 19: the name entry of one profile */
    PAK_PAGE_NOTES,       /* screen 19: the sixteen notes of the card */
    PAK_PAGE_NOTE,        /* screen 29: one note, with Erase */
    PAK_PAGE_ERASE,       /* screen 29: the erase confirmation */
    PAK_PAGE_DEXDRIVE,    /* screen 29: save the card to its file or load it back from the file */
    PAK_PAGE_RESULT,      /* screen 29: the outcome of the last action */
    PAK_PAGE_NOPLAYERS,   /* screen 29: no players detected, with Create Player and Import Player */
    PAK_PAGE_COUNT
} PakPage;

/** Counts of the card. */
enum {
    PAK_SLOTS = 4,
    PAK_NOTES = IN_CPAK_NOTES,
    PAK_PROFILES = IN_PAKFMT_PROFILES,
    PAK_NAME_CHARS = 8,
    PAK_NAME_BYTES = 17,
    PAK_PLAYER_NOTE_PAGES = 7
};

/** The ids of the focusable rows. Each is unique across the pages so one action handler reads them all. */
enum {
    PAK_ID_NONE = 0,
    PAK_ID_BACK = 1,
    PAK_ID_SLOT = 10,        /* + slot, 4 ids */
    PAK_ID_DEXDRIVE = 20,
    PAK_ID_PROFILE = 30,     /* + profile, 4 ids */
    PAK_ID_NOTES = 40,
    PAK_ID_NAME_FIELD = 50,
    PAK_ID_NAME_LETTER = 51,
    PAK_ID_NAME_NEXT = 52,
    PAK_ID_NAME_DELETE = 53,
    PAK_ID_NAME_OK = 54,
    PAK_ID_NOTE = 60,        /* + note, 16 ids */
    PAK_ID_NOTE_ERASE = 80,
    PAK_ID_YES = 81,
    PAK_ID_NO = 82,
    PAK_ID_DEX_SAVE = 90,
    PAK_ID_DEX_LOAD = 91,
    PAK_ID_OK = 92,
    PAK_ID_CREATE = 93,
    PAK_ID_IMPORT = 94
};

/** One note of the card. */
typedef struct PakNote {
    bool used;
    uint16_t first_page;
    uint16_t pages;
    uint16_t company;
    uint32_t game_code;
    char name[PAK_NAME_BYTES];
} PakNote;

/** The state the pages show. */
typedef struct PakState {
    PakPage page;
    PakPage return_page;
    int slot;
    int profile;
    int note;
    bool present;
    uint32_t free_pages;
    PakNote notes[PAK_NOTES];
    char profile_names[PAK_PROFILES][PAK_NAME_BYTES];
    bool profile_ok;
    int players;
    int players_note;
    char name[PAK_NAME_BYTES];
    int cursor;
    int focus;
    char message[96];
    bool finished;
} PakState;

/**
 * The import seam: opens the file picker for one slot, loads the picked Controller Pak into it live and says how it went.
 * @param slot Zero based slot.
 * @param label Receives the name of the imported file, left empty when the picker was cancelled.
 * @param label_cap Capacity of label.
 * @return MOTECH_OK for a load or a cancel, a negative status for a file that is not a Controller Pak.
 */
typedef int (*PakImportFn)(int slot, char *label, size_t label_cap);

/**
 * Sets the import seam. The pages stop the process when Import Player is used before this ran.
 * @param import The seam.
 */
void Pak_ImportSet(PakImportFn import);

/**
 * Reads a whole card through IN_PakRead.
 * @param player Zero based slot.
 * @param image Receives IN_CPAK_BYTES bytes.
 * @return MOTECH_OK, or the status of the first refused read.
 */
int Pak_CardRead(int player, uint8_t image[IN_CPAK_BYTES]);

/**
 * Writes a whole card through IN_PakWrite and saves it.
 * @param player Zero based slot.
 * @param image IN_CPAK_BYTES bytes. Only the blocks that differ are written.
 * @return MOTECH_OK once every block reads back equal and IN_PakFlush saved the file, MOTECH_ERR_IO when a block did not.
 */
int Pak_CardWrite(int player, const uint8_t image[IN_CPAK_BYTES]);

/**
 * Lists the notes of a card image.
 * @param image IN_CPAK_BYTES bytes.
 * @param notes Receives PAK_NOTES entries.
 * @param free_pages Receives the pages the index table marks free, or nullptr.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a note chain that leaves the card or never ends.
 */
int Pak_NotesScan(const uint8_t image[IN_CPAK_BYTES], PakNote notes[PAK_NOTES], uint32_t *free_pages);

/**
 * Erases a note of a card image and seals the index table.
 * @param image IN_CPAK_BYTES bytes, changed in place.
 * @param note Note number.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a note that is not used, MOTECH_ERR_CONTRACT for a damaged chain.
 */
int Pak_NoteErase(uint8_t image[IN_CPAK_BYTES], int note);

/**
 * Finds the note that holds the player profiles.
 * @param notes The scanned notes.
 * @return The note number, or MOTECH_ERR_NOT_FOUND.
 */
int Pak_PlayersFind(const PakNote notes[PAK_NOTES]);

/**
 * Reads the player packet of a note in host order.
 * @param image The card image.
 * @param note Note number.
 * @param packet Receives IN_PAKFMT_PLAYER_BYTES bytes.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT for a damaged chain, a short note or a checksum that does not fit.
 */
int Pak_PlayersRead(const uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES]);

/**
 * Writes the player packet of a note in card order and seals the checksum.
 * @param image The card image, changed in place.
 * @param note Note number.
 * @param packet IN_PAKFMT_PLAYER_BYTES bytes in host order. It is encoded in place.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT for a damaged chain or a short note.
 */
int Pak_PlayersWrite(uint8_t image[IN_CPAK_BYTES], int note, uint8_t packet[IN_PAKFMT_PLAYER_BYTES]);

/**
 * Turns the eight name bytes of a profile into text.
 * @param bytes The profile record.
 * @param out Receives PAK_NAME_BYTES characters.
 * @return True when every character is a letter, a digit or a space, false for a damaged name.
 */
bool Pak_NameText(const uint8_t *bytes, char out[PAK_NAME_BYTES]);

/**
 * Changes the letter under the cursor of a name.
 * @param name PAK_NAME_BYTES characters of text.
 * @param cursor Index 0 to PAK_NAME_CHARS minus one.
 * @param delta Plus or minus one step through space, A to Z and 0 to 9.
 */
void Pak_NameStep(char name[PAK_NAME_BYTES], int cursor, int delta);

/**
 * Gives the state the pages show.
 * @return The one state.
 */
PakState *Pak_State(void);

/**
 * Starts the pages at the slot list.
 */
void Pak_Begin(void);

/**
 * Reads the card of a slot into the state: its notes, free pages and profiles.
 * @param slot Zero based slot.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a slot with no card, or the error of the read.
 */
int Pak_Load(int slot);

/**
 * Takes one action of a page and moves to the next page.
 * @param id A PAK_ID value.
 * @param delta Plus or minus one for a turned row, zero otherwise.
 * @return MOTECH_OK, or the error that was also written to the message.
 */
int Pak_Act(int id, int delta);

/**
 * Applies the keyboard keys typed on the name page to the name, once a frame.
 * @return MOTECH_OK, or the status of the page change a confirm or cancel key made.
 */
int Pak_Keys(void);

/**
 * Takes the back action of the page now up.
 * @return MOTECH_OK.
 */
int Pak_Back(void);

/**
 * Tests which screen owns a page.
 * @param page A PakPage value.
 * @return PAK_OWNER_PAGES or PAK_OWNER_DIALOG.
 */
int Pak_PageOwner(PakPage page);

/**
 * Builds the tree of the page now up.
 * @param state Unused, the pages keep one state.
 * @param focus_id Receives the first focused row.
 * @return The root node, valid until the next build.
 */
const MwuiNode *Pak_PageBuild(void *state, int *focus_id);

/**
 * Gives the words of a text key of the pages.
 * @param state Unused.
 * @param key A key the page tree names.
 * @return The text, or nullptr for a key no page names.
 */
const char *Pak_PageText(void *state, const char *key);

#ifdef __cplusplus
}
#endif

#endif
