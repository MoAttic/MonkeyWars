/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who sits in a seat. See PORT/FIGHTER_SEAT.H.
 */
#include "qcommon/com_utf8.h"

#include "PORT/FIGHTER_ROSTER.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "assets/pack_cast.h"

extern struct PlayerSettingsOptionRow g_characterPortraitRecords[];
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[]; /* by roster row */

/** The last character number of the cartridge, and the bytes of a pack name a record takes. */
enum { SEAT_CARTRIDGE_LAST = 18, SEAT_NAME_BYTES = 8 };
/** The question mark, the picture of a character off the roster. */
enum { SEAT_PORTRAIT_UNKNOWN = 53 };

void Fighter_Seat(Shared_PlayerSettingsRecord *record, int number) {
    if (number >= 0 && number <= SEAT_CARTRIDGE_LAST) {
        record->character = (s8)number;
        record->look = 0;
        return;
    }
    const Pack_Character *character = Pack_CastByNumber(number);
    if (!character) {
        G_Fatal("fighter: no character has the number %d", number);
    }
    record->character = FIGHTER_BODY_CHARACTER;
    record->look = (u16)(number - PACK_CHARACTER_FIRST + 1);
    Com_Text((char *)record->name, SEAT_NAME_BYTES + 1, "%.*s", (int)Com_Utf8Fit(character->title, SEAT_NAME_BYTES), character->title);
}

int Fighter_Number(const Shared_PlayerSettingsRecord *record) {
    return record->look ? PACK_CHARACTER_FIRST + record->look - 1 : record->character;
}

const char *Fighter_Label(const Shared_PlayerSettingsRecord *record) {
    if (!record->look) {
        /* A bot is named after its costume, so a hard Adon is HUNTRESS. A boss is who it is in every costume. The two characters
         * off the roster have one name alone, which their seat holds. */
        const bool boss = record->controlMode != 0 && Fighter_OnRoster(record->character);
        return boss ? *(const char *const *)g_resultCharacterHeadings[Fighter_RosterRow(record->character)].name
                    : (const char *)record->name;
    }
    const Pack_Character *character = Pack_CastByNumber(Fighter_Number(record));
    if (!character) {
        G_Fatal("fighter: no character has the look %d", record->look);
    }
    return character->title;
}

int Fighter_Portrait(const Shared_PlayerSettingsRecord *record) {
    if (record->look) {
        return PACK_PORTRAIT_FIRST + Fighter_Number(record);
    }
    if (!Fighter_OnRoster(record->character)) {
        return SEAT_PORTRAIT_UNKNOWN;
    }
    return g_characterPortraitRecords[Fighter_RosterRow(record->character)].portrait;
}
