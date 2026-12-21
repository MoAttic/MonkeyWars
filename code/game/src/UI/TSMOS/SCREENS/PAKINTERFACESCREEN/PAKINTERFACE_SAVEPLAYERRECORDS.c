#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/PAKMENU.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_GETRECORDSNOTESIZE.H"

enum {
    PAK_LIST_FIELD = 726,
    NOTE_LAST_SLOT = 15,
    NOTE_VISIBLE_ROWS = 3,
    NOTE_LAST_SCROLL = 13,
    LABEL_ALPHA = 0xFF
};

/* Moves player p's note list cursor in the block g_pakProfileScreenState points to. Direction 1 steps the cursor
   forward below 15 and scrolls the window so the cursor stays in the three visible rows (the window starts at 13 at
   the most). Any other direction steps both back while the cursor is positive. Then the three row labels get alpha 0xFF
   and the texts of the display names from the scroll position, and item PAK_LIST_FIELD of the player's window gets the
   code of the entry under the cursor. */
void PAKInterface_ScrollNoteList(s32 player, s32 direction) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    struct PakProfilePanelState *panel = &menu->players[player];
    /* The union behind displayNames holds 16 entries (noteTexts), one more than displayNames, and slot 15 reads the last. */
    PakDisplayName *names = (PakDisplayName *)(void *)panel->noteTexts;
    s32 i;

    if (direction == 1) {
        if (panel->slot < NOTE_LAST_SLOT) {
            panel->slot++;
            if (panel->slot >= panel->scroll + NOTE_VISIBLE_ROWS) {
                if (panel->scroll + NOTE_VISIBLE_ROWS < NOTE_LAST_SLOT) {
                    panel->scroll++;
                } else {
                    panel->scroll = NOTE_LAST_SCROLL;
                }
            }
        }
    } else if (panel->slot > 0) {
        panel->slot--;
        if (panel->scroll > 0 && panel->slot - panel->scroll < 0) {
            panel->scroll--;
        }
    }
    for (i = 0; i < NOTE_VISIBLE_ROWS; i++) {
        MenuWidget *label = GUEST_GET(panel->labels[i], MenuWidget *);
        label->alpha = LABEL_ALPHA;
        GUEST_SET(label->text, names[panel->scroll + i].text);
    }
    GUEST_SET(Node_FindWidgetByResourceId(GUEST_GET(panel->menuWidget, void *), PAK_LIST_FIELD)->text,
              names[panel->slot].code);
}

#include "COMMON/NAME.H"
#include "COMMON/PAK_SAVE_TEXT.H"
#include "MENU/PAK/pak_note_search.H"
#include "input/in_pakfmt.h"
extern s32 Note_DeleteNote(s32, s32);
extern s32 Note_GetFreePages(s32, s32 *);
extern s32 Note_CountFreeNotes(s32, s32 *);
extern u32 Note_BytesToPakPages(u32);
extern s32 Note_FindFreeNoteExtension(s32, char *);
extern u32 Note_Crc32(void *, u32, u32);
extern char *XPlus_CopyString(char *, char *);
extern s32 Note_SaveNote(s32, s32, void *, char *, char *, char *);
extern void PAKInterface_RefreshPlayerPanel(s32);

enum { RECORDS_BYTES = 1600, RECORDS_NOTE_BYTES = 1608, NAME_BYTES = 16, FAILED_PANEL_STATE = 2 };

/* Replaces or creates the selected port's four profile Controller Pak note. The old note is deleted when there is one,
   else a free note and enough pages must exist. Then the port's records, profile word and CRC are staged in the save
   packet of the menu block, in the cartridge's byte order, and saved. A failure sends the port's panel back to state 2.
   It returns 1 when the note was saved. */
s32 PAKInterface_SavePlayerRecords(s32 channel)
{
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    struct PakProfilePanelState *panel = &menu->players[channel];
    char extension[8];
    char name[NAME_BYTES] = {0};
    s32 note;
    s32 freePages;
    s32 freeNotes;
    s32 success = 0;

    if (Note_FindNoteByName(rw_pak_save_name(), channel, &note) == 1) {
        success = Note_DeleteNote(channel, note) == 0;
    } else if (Note_GetFreePages(channel, &freePages) == 0 && Note_CountFreeNotes(channel, &freeNotes) == 0) {
        const s32 required = (s32)Note_BytesToPakPages((u32)PAKInterface_GetRecordsNoteSize());
        success = freeNotes != 0 && freePages >= required;
    }
    if (success == 1) {
        success = 0;
        if (Note_FindFreeNoteExtension(channel, extension) == 0) {
            Profile *staged = menu->packet.saved;
            XPlus_CopyBytes(staged, panel->records, RECORDS_BYTES);
            menu->packet.savedProfile = panel->profile;
            /* The note holds the cartridge's bytes: card order fields, then the CRC-32 over them (in_pakfmt.h). */
            in_pakfmt_players_encode((unsigned char *)staged);
            XPlus_CopyString(name, RW_PAK_RECORD_TITLE);
            if (Note_SaveNote(channel, RECORDS_NOTE_BYTES, staged, name, extension, RW_PAK_GAME_CODE) == 0) {
                success = 1;
            }
            in_pakfmt_players_decode((unsigned char *)staged);
        }
    }
    if (!success) {
        panel->back = FAILED_PANEL_STATE;
        panel->state = FAILED_PANEL_STATE;
        PAKInterface_RefreshPlayerPanel(channel);
    }
    return success;
}
