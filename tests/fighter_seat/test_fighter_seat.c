/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real seat unit over a cast of one pack character: what a seat holds, shows and refuses. */
#include <setjmp.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "assets/pack_cast.h"
#include "test_check.h"

enum { ROSTER = 19, PICTURE_FIRST = 20 };

struct PlayerSettingsOptionRow g_characterPortraitRecords[ROSTER];
static const char *s_adon = "ADON", *s_lord = "LORD OF THE DEAD";
struct ResultsHeadingCharacter g_resultCharacterHeadings[ROSTER] = {[5] = {.name = (void *)&s_adon}, [6] = {.name = (void *)&s_lord}};

static jmp_buf s_fatal;

s32 Fighter_RosterRow(s32 character) {
    return character;
}

void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_fatal, 1);
}

/** A cartridge number sets the character alone and takes a look away. */
static void cartridge(void) {
    Shared_PlayerSettingsRecord record = {.look = 1};
    memcpy(record.name, "Syra", 5);
    Fighter_Seat(&record, 18);
    Test_Check(record.character == 18 && record.look == 0, "the character, and no look");
    Test_Check(Fighter_Number(&record) == 18, "the number");
    Test_Check(strcmp(Fighter_Label(&record), "Syra") == 0, "the name of the record stays and shows");
    Test_Check(Fighter_Portrait(&record) == PICTURE_FIRST + 18, "the archive picture");
    Fighter_Seat(&record, 15);
    Test_Check(Fighter_Portrait(&record) == 53, "a character off the roster has the question mark, and not the picture of Turok");
    Fighter_Seat(&record, 0);
    Test_Check(record.character == 0 && Fighter_Number(&record) == 0, "the first number");
}

/** A pack number is a look on the base body, with the title as its name. */
static void pack(void) {
    Shared_PlayerSettingsRecord record = {.assigned = 3};
    Fighter_Seat(&record, PACK_CHARACTER_FIRST);
    Test_Check(record.character == FIGHTER_BODY_CHARACTER && record.look == 1, "the base body and the look");
    Test_Check(Fighter_Number(&record) == PACK_CHARACTER_FIRST, "the number comes back");
    Test_Check(strcmp((const char *)record.name, "Scout Of") == 0, "the name is cut to 8 bytes");
    Test_Check(record.assigned == 3, "the bytes behind the name stay");
    Test_Check(strcmp(Fighter_Label(&record), "Scout Of The Yard") == 0, "the title shows in full");
    Test_Check(Fighter_Portrait(&record) == PACK_PORTRAIT_FIRST + PACK_CHARACTER_FIRST, "the pack picture");
}

/** A boss or a champion shows under the name of its character, whatever its costume is called. A bot keeps that name. */
static void boss(void) {
    Shared_PlayerSettingsRecord record = {.character = 5, .name = "SEEKER"};
    Test_Check(strcmp(Fighter_Label(&record), "SEEKER") == 0, "a bot shows under the name of its costume");
    record.controlMode = 2;
    Test_Check(strcmp(Fighter_Label(&record), "ADON") == 0, "a champion shows under the name of its character");
    record.controlMode = 1;
    record.character = 6;
    Test_Check(strcmp(Fighter_Label(&record), "LORD OF THE DEAD") == 0, "a boss has its name in full");
    Shared_PlayerSettingsRecord beast = {.character = 15, .controlMode = 2, .name = "WARCLUBS"};
    Test_Check(strcmp(Fighter_Label(&beast), "WARCLUBS") == 0, "a character off the roster has the name of its seat");
    Fighter_Seat(&record, PACK_CHARACTER_FIRST);
    Test_Check(strcmp(Fighter_Label(&record), "Scout Of The Yard") == 0, "a champion of a pack has its title in full");
}

/** A number that names nobody stops the game and leaves the seat as it was. */
static void nobody(void) {
    static const int numbers[] = {-1, 19, PACK_CHARACTER_FIRST - 1, PACK_CHARACTER_FIRST + 1, PACK_CHARACTER_LAST};
    for (size_t i = 0; i < sizeof numbers / sizeof numbers[0]; i++) {
        Shared_PlayerSettingsRecord record = {.character = 5};
        if (setjmp(s_fatal) == 0) {
            Fighter_Seat(&record, numbers[i]);
            Test_Check(false, "a number that names nobody stops the game");
        }
        Test_Check(record.character == 5 && record.look == 0, "the seat is untouched");
    }
}

int main(void) {
    for (int i = 0; i < ROSTER; i++) {
        g_characterPortraitRecords[i].portrait = PICTURE_FIRST + i;
    }
    cartridge();
    pack();
    boss();
    nobody();
    return 0;
}
