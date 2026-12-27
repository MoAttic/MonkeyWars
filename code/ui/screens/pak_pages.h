/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages: four UI_Scene trees for screens 19 and 29 over the per player card store of the Input
 * plugin.
 *
 * Every page is one square menu in the middle of the screen: the title, a tab for each player, the page itself and a foot that
 * says how the card is. Screen 19 shows one slot of the card of one player at a time beside its tick box, over the rows that load,
 * create, rename, delete and import, and the name entry with its letters. Screen 29 is the dialog layer over it: the result
 * notice and the question before a player is deleted or a card is changed for another. One cursor serves every controller, but
 * only the one that opened a name or a question is heard until it closes. The model under the pages reads and writes the card
 * only through IN_PakRead and IN_PakWrite. It shows no note, no card file and no file name.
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

/** The four pages. */
typedef enum PakPage {
    PAK_PAGE_CARD = 0,    /* screen 19: the card of one player and the players it holds */
    PAK_PAGE_NAME,        /* screen 19: the name entry of one profile */
    PAK_PAGE_RESULT,      /* screen 29: what went wrong with the last action */
    PAK_PAGE_ASK,         /* screen 29: a question before something is lost */
    PAK_PAGE_COUNT
} PakPage;

/** What a question is about. */
typedef enum PakAsk { PAK_ASK_DELETE = 0, PAK_ASK_IMPORT } PakAsk;

/** Counts of the card. */
enum {
    PAK_SLOTS = 4,
    PAK_PROFILES = IN_PAKFMT_PROFILES,
    PAK_NAME_CHARS = 8,
    PAK_NAME_BYTES = 17,
    PAK_NAME_KEYS = 36, /* the letters A to Z and the digits 0 to 9 of the name page */
    PAK_PLAYER_NOTE_PAGES = 7,
    PAK_ANY_SEAT = -1 /* no name and no question is up, so every controller is heard */
};

/** The ids of the focusable rows. Each is unique across the pages so one action handler reads them all. */
enum {
    PAK_ID_NONE = 0,
    PAK_ID_BACK = 1,
    PAK_ID_CONTINUE = 2,     /* a one player trial: on to character select with no player loaded */
    PAK_ID_PLAYER = 3,       /* the tab of the player whose card is shown, turned by left and right */
    PAK_ID_SEAT = 4,         /* + slot, 4 ids: the tab of another player, for the pointer */
    PAK_ID_SLOT = 30,        /* the slot of the card, turned by left and right */
    PAK_ID_LOAD = 31,        /* a one player trial plays on with the player of the slot */
    PAK_ID_RENAME = 32,
    PAK_ID_DELETE = 33,      /* asks first */
    PAK_ID_NAME_SPACE = 51,
    PAK_ID_NAME_ERASE = 52,
    PAK_ID_NAME_OK = 54,
    PAK_ID_OK = 92,
    PAK_ID_CREATE = 93,      /* makes a player in an empty slot */
    PAK_ID_IMPORT = 94,
    PAK_ID_NO = 95,
    PAK_ID_YES = 96,
    PAK_ID_NAME_KEY = 100    /* + key, PAK_NAME_KEYS ids */
};

/** The state the pages show. */
typedef struct PakState {
    PakPage page;
    PakPage return_page;
    int slot;
    int profile; /* the slot of the card that is shown */
    bool present;  /* the slot of the player holds a card or something in the place of one */
    bool unusable; /* what it holds is no Controller Pak that can be used */
    char profile_names[PAK_PROFILES][PAK_NAME_BYTES];
    bool profile_ok;
    bool damaged; /* the card or its players cannot be read, also when it is unusable */
    bool full;    /* the card has no player note and no room for one */
    int players;
    int players_note; /* the card note that holds the profiles, or a negative status */
    char name[PAK_NAME_BYTES];
    int cursor;
    int focus;
    int row;          /* the row the card page was left from, which has the cursor when it comes back */
    PakAsk ask;
    int seat;         /* the one controller a name or a question listens to, or PAK_ANY_SEAT */
    char message[96];
    bool finished;
    bool trials; /* a one player trial opened the pages, so they load a player and offer Continue */
} PakState;

/**
 * The import seam: opens the file picker for one slot, loads the picked Controller Pak into it live and says how it went.
 * @param slot Zero based slot.
 * @param label Receives the name of the imported file, left empty when the picker was cancelled. The pages never show it.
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
 * Finds the note that holds the player profiles.
 * @param image IN_CPAK_BYTES bytes.
 * @return The note number, or MOTECH_ERR_NOT_FOUND when the card has none.
 */
int Pak_PlayersFind(const uint8_t image[IN_CPAK_BYTES]);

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
 * Gives the state the pages show.
 * @return The one state.
 */
PakState *Pak_State(void);

/**
 * Starts the pages at the card of the first player.
 */
void Pak_Begin(void);

/**
 * Starts the pages for a one player trial, which goes on with the player chosen on a card, or with a new one from Continue.
 * @param seat Zero based seat that asked for the trial, whose card is shown first.
 */
void Pak_BeginTrials(int seat);

/**
 * Reads the card of a slot into the state: its players, whether they can be read and whether it has room for one.
 * @param slot Zero based slot.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a slot with no card, MOTECH_ERR_CONTRACT for one that IN_PakCheck calls unusable, or
 *         the error of the read.
 */
int Pak_Load(int slot);

/**
 * Reads the record of a player of the card now shown. A refused card opens the result page, which leads back to the card.
 * @param profile Zero based profile.
 * @param record Receives IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, or the error of the card.
 */
int Pak_ProfileRead(int profile, uint8_t record[IN_PAKFMT_PROFILE_BYTES]);

/**
 * Marks the player of the card now shown that the game has loaded. One player is loaded at a time.
 * @param profile Zero based profile.
 */
void Pak_Tick(int profile);

/**
 * Tells whether a profile of the card now shown is the player the game has loaded.
 * @param profile Zero based profile.
 * @return True while the card of the slot it came from still holds that player under the same name.
 */
bool Pak_Ticked(int profile);

/**
 * Writes a player back to the profile of the card it was loaded from and saves the card file.
 * @param slot Zero based slot of the card.
 * @param profile Zero based profile.
 * @param record IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK once the card file holds the record, MOTECH_ERR_INVALID for a bad argument, MOTECH_ERR_NOT_FOUND for no
 *         card or no players on it, MOTECH_ERR_CONTRACT for a damaged note or another player in that profile, which is never
 *         overwritten, or the error of the write.
 */
int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]);

/**
 * Tells whether a player has a tab the cursor can go to.
 * @param slot Zero based slot.
 * @return True for the first player, and for one with a controller or anything in the slot of the card.
 */
bool Pak_SeatOffered(int slot);

/**
 * Tells whether a row of the card page can be used now. The page greys any other row and a press on it is refused.
 * @param id A PAK_ID value of the card page.
 * @return True for a row that does something with the card and the slot now shown.
 */
bool Pak_Can(int id);

/**
 * Takes the move of the cursor to a row.
 * @param id The row.
 */
void Pak_Focus(int id);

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
 * Takes the back action of the page now up. Back from a question means no.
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
