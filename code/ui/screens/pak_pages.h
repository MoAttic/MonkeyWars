/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak pages: the UI_Scene trees of screens 19 and 29 over the per player card store of the Input plugin.
 *
 * Every page wears one frame: the rock, a steel bar across the middle of the whole window, a steel square on the bar with the
 * warm lined rock inside it, the boxed icon of the page above the square and nothing in the corners of the window. Screen 19
 * carries the menu (load, create, copy and delete players, manage the pak), the player list, the name entry, the copy target,
 * the notes of the pak and the notice of a pak that is missing, damaged or full. Screen 29 is the dialog layer over it: every
 * question and the result of a failed action. The player strip at the foot of the square tells whose pak is shown. One cursor
 * serves every controller, but only the one that opened a name or a question is heard until it closes. The model under the
 * pages reads and writes the card only through IN_PakRead and IN_PakWrite.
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

/** The pages. The ones from PAK_PAGE_ASK on belong to the dialog screen. */
typedef enum PakPage {
    PAK_PAGE_MENU = 0, /* the five things a pak is for */
    PAK_PAGE_LIST,     /* the four players of the pak, to load, create, copy or delete */
    PAK_PAGE_NAME,     /* the seven letters of a new player */
    PAK_PAGE_TARGET,   /* the controller a player is copied to */
    PAK_PAGE_MANAGE,   /* the notes of the pak */
    PAK_PAGE_NOTICE,   /* a pak that is missing, damaged or full */
    PAK_PAGE_ASK,      /* a question */
    PAK_PAGE_RESULT,   /* what went wrong with the last action */
    PAK_PAGE_COUNT
} PakPage;

/** What the player list is for. */
typedef enum PakVerb { PAK_VERB_LOAD = 0, PAK_VERB_CREATE, PAK_VERB_COPY, PAK_VERB_DELETE } PakVerb;

/** What a question is about. */
typedef enum PakAsk {
    PAK_ASK_CREATE = 0, /* create the new player of this name */
    PAK_ASK_ANOTHER,    /* create one more */
    PAK_ASK_NONE_FOUND, /* the pak holds no player: create one */
    PAK_ASK_COPY,
    PAK_ASK_DELETE,
    PAK_ASK_NOTE,       /* delete a note of the pak */
    PAK_ASK_REPAIR
} PakAsk;

/** Why the notice is up. */
typedef enum PakNotice { PAK_NOTICE_ABSENT = 0, PAK_NOTICE_DAMAGED, PAK_NOTICE_FULL } PakNotice;

/** Counts of the card. */
enum {
    PAK_SLOTS = 4,
    PAK_PROFILES = IN_PAKFMT_PROFILES,
    PAK_NAME_FIELD = 8,    /* the name bytes of a profile record */
    PAK_NAME_CHARS = 7,    /* the letters the name entry types */
    PAK_NAME_BYTES = 17,
    PAK_NOTE_TEXT = 24,    /* room for the name of a note with its extension */
    PAK_NOTES = IN_CPAK_NOTES,
    PAK_NOTE_ROWS = 3,     /* the notes the manage page shows at once */
    PAK_PLAYER_NOTE_PAGES = 7,
    PAK_ANY_SEAT = -1      /* no name and no question is up, so every controller is heard */
};

/** The ids of the focusable rows. Each is unique across the pages so one action handler reads them all. */
enum {
    PAK_ID_NONE = 0,
    PAK_ID_BACK = 1,
    PAK_ID_CONTINUE = 2,          /* a one player trial: on to character select with no player loaded */
    PAK_ID_SEAT = 4,              /* + slot, 4 ids: a cell of the player strip */
    PAK_ID_DELETE = 33,           /* menu: delete players */
    PAK_ID_COPY = 34,             /* menu: copy players */
    PAK_ID_MANAGE = 35,           /* menu: manage the pak */
    PAK_ID_LOAD = 31,             /* menu: load players */
    PAK_ID_ROW = 40,              /* + profile, 4 ids: a row of the player list */
    PAK_ID_DONE = 44,
    PAK_ID_TARGET = 45,           /* + slot, 4 ids: the controller to copy to */
    PAK_ID_NOTE = 50,             /* + visible row, PAK_NOTE_ROWS ids */
    PAK_ID_NOTE_UP = 53,          /* up from the first visible note: the list scrolls */
    PAK_ID_NOTE_DOWN = 54,
    PAK_ID_NOTE_DELETE = 55,
    PAK_ID_NAME_SLOT = 60,        /* the letter being typed: left and right move it and a press is done */
    PAK_ID_NAME_UP = 61,          /* up from the letter: the next letter of the order */
    PAK_ID_NAME_DOWN = 62,
    PAK_ID_NAME_ARROW_UP = 63,    /* the drawn arrows, for the pointer */
    PAK_ID_NAME_ARROW_DOWN = 64,
    PAK_ID_OK = 92,
    PAK_ID_CREATE = 93,           /* menu: create players */
    PAK_ID_NO = 95,               /* no, cancel or done of a question */
    PAK_ID_YES = 96,
    PAK_ID_RETRY = 97,
    PAK_ID_REPAIR = 98,
    PAK_ID_UNSAVED = 99,          /* continue without saving */
    PAK_ID_OPEN_MANAGE = 100
};

/** The state the pages show. */
typedef struct PakState {
    PakPage page;
    PakPage return_page;
    PakVerb verb;
    PakAsk ask;
    PakNotice notice;
    int slot;                    /* the controller whose pak is shown */
    int profile;                 /* the player of the pak a name, a question or a copy is about */
    int target;                  /* the controller a player is copied to */
    bool present;                /* the slot holds a card or something in the place of one */
    bool unusable;               /* what it holds is no Controller Pak that can be used */
    bool full;                   /* the card has no player note and no room for one */
    char profile_names[PAK_PROFILES][PAK_NAME_BYTES];
    int players;
    int players_note;            /* the card note that holds the profiles, or a negative status */
    char note_names[PAK_NOTES][PAK_NOTE_TEXT]; /* empty for a free note */
    int note_pages[PAK_NOTES];
    int free_pages;
    int note;                    /* the note the manage page has chosen */
    int note_top;                /* the first note it shows */
    char name[PAK_NAME_BYTES];   /* the name being typed, ended by the first letter never visited */
    int cursor;
    int focus;
    int row;                     /* the menu row the menu was left from, which has the cursor when it comes back */
    int seat;                    /* the one controller a name or a question listens to, or PAK_ANY_SEAT */
    char message[96];
    bool finished;
    bool trials;                 /* a one player trial opened the pages, so they offer Continue */
} PakState;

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
 * Turns the name bytes of a profile into text.
 * @param bytes The profile record.
 * @param out Receives PAK_NAME_BYTES characters.
 * @return True when every character is one the name entry types, false for a damaged name.
 */
bool Pak_NameText(const uint8_t *bytes, char out[PAK_NAME_BYTES]);

/**
 * Gives the letter after or before one in the order of the name entry: A to Z, the space, then the marks and digits of
 * ASCII up to @, and A again.
 * @param letter A character of the order.
 * @param delta Plus one for the next, minus one for the one before.
 * @return The letter, or A for a character outside the order.
 */
char Pak_LetterStep(char letter, int delta);

/**
 * Gives the state the pages show.
 * @return The one state.
 */
PakState *Pak_State(void);

/**
 * Starts the pages at the menu of the first player.
 */
void Pak_Begin(void);

/**
 * Starts the pages for a one player trial, which goes on with the player loaded from a pak, or with a new one from Continue.
 * @param seat Zero based seat that asked for the trial, whose pak is shown first.
 */
void Pak_BeginTrials(int seat);

/**
 * Reads the card of a slot into the state: its players, its notes and whether it has room for a player note. A player note
 * that cannot be read holds no player, as the cartridge has it.
 * @param slot Zero based slot.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a slot with no card, MOTECH_ERR_CONTRACT for one that IN_PakCheck calls unusable, or
 *         the error of the read.
 */
int Pak_Load(int slot);

/**
 * Reads the record of a player of the card now shown. A refused card opens the result page, which leads back to the menu.
 * @param profile Zero based profile.
 * @param record Receives IN_PAKFMT_PROFILE_BYTES bytes in host order.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad argument, or the error of the card.
 */
int Pak_ProfileRead(int profile, uint8_t record[IN_PAKFMT_PROFILE_BYTES]);

/**
 * Marks the player of the card now shown that the game has loaded on its controller.
 * @param profile Zero based profile.
 */
void Pak_Tick(int profile);

/**
 * Tells whether a profile of the card now shown is the player the game has loaded on its controller.
 * @param profile Zero based profile.
 * @return True while the card still holds that player under the same name.
 */
bool Pak_Ticked(int profile);

/**
 * Gives the name of the player a controller has loaded.
 * @param slot Zero based slot.
 * @return The name, or nullptr for none.
 */
const char *Pak_LoadedName(int slot);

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
 * Tells whether a controller has a cell of the strip the pointer can go to.
 * @param slot Zero based slot.
 * @return True for the first player, and for one with a controller or anything in the slot of the card.
 */
bool Pak_SeatOffered(int slot);

/**
 * Shows the pak of another controller from the menu.
 * @param slot Zero based slot.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a slot that is not offered.
 */
int Pak_SeatShow(int slot);

/**
 * Tells whether a row of the page now up can be used. The page greys any other row and a press on it is refused.
 * @param id A PAK_ID value.
 * @return True for a row that does something.
 */
bool Pak_Can(int id);

/**
 * Takes the move of the cursor to a row. The rows above and below a name letter or a list of notes change the letter or
 * scroll the list and leave the cursor where it was.
 * @param id The row.
 */
void Pak_Focus(int id);

/**
 * Takes one action of a page and moves to the next page. Loading a player is the action of the game (PAK_ACTION.c).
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

#ifdef __cplusplus
}
#endif

#endif
