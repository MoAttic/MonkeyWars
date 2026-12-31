/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The memory of the cartridge out of the variables of the port. The public notes on the USA v1.1 game name 69 addresses. 67 of them read
 * the variable that has their meaning here, in the byte order of an emulator, and the two of the old medal page read nothing. */
#include <stdint.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/CARTRIDGE_MEMORY.H"
#include "test_check.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/* A note: the variable of the port, the address and the size of the variable. */
typedef struct Note {
    void *variable; /* nullptr when the port has none */
    uint32_t address;
    uint32_t wide;
} Note;

enum { NOTES = 69, UNCOVERED = 2 };

static SharedPlayer s_first, s_second;
static int s_menu_page = -1, s_notice_page = -1;

int UI_ScreenTop(int layer) {
    if (layer == UI_LAYER_NOTICE) {
        return s_notice_page;
    }
    return layer == UI_LAYER_MENU ? s_menu_page : -1;
}

#define PROFILE g_localPlayerProfiles[0]
#define COUNTERS g_gameSettings.counters
#define SEAT g_gameSettings.playerSettings[0]
#define OF(address, variable) {&(variable), (address), sizeof(variable)}

/* Every note but the one on the page, which is no variable. */
static const Note k_notes[] = {
    OF(0x102b14, PROFILE.count),
    OF(0x102b48, PROFILE.achievementFlags[1]),
    OF(0x102b49, PROFILE.achievementFlags[0]),
    OF(0x102b4c, PROFILE.achievementFlags[5]),
    OF(0x102b4d, PROFILE.achievementFlags[4]),
    OF(0x102b4e, PROFILE.achievementFlags[3]),
    OF(0x102b4f, PROFILE.achievementFlags[2]),
    OF(0x102b50, PROFILE.achievementFlags[9]),
    OF(0x102b51, PROFILE.achievementFlags[8]),
    OF(0x102b52, PROFILE.achievementFlags[7]),
    OF(0x102b53, PROFILE.achievementFlags[6]),
    OF(0x102b55, PROFILE.kindFlags[2]),
    OF(0x102b56, PROFILE.kindFlags[1]),
    OF(0x102b57, PROFILE.kindFlags[0]),
    OF(0x102b6c, PROFILE.wins),
    OF(0x102b6d, PROFILE.wins),
    OF(0x102b7a, PROFILE.unlockFlags[0]),
    OF(0x102b7c, PROFILE.levelFlags[0][1]), /* the levels of the Trials */
    OF(0x102b7d, PROFILE.levelFlags[0][0]),
    OF(0x102b81, PROFILE.levelFlags[0][4]),
    OF(0x102b82, PROFILE.levelFlags[0][3]),
    OF(0x102b83, PROFILE.levelFlags[0][2]),
    OF(0x102b88, PROFILE.levelFlags[2][3]), /* of the Time Trials */
    OF(0x102b89, PROFILE.levelFlags[2][2]),
    OF(0x102b8a, PROFILE.levelFlags[2][1]),
    OF(0x102b8b, PROFILE.levelFlags[2][0]),
    OF(0x102b8f, PROFILE.levelFlags[2][4]),
    OF(0x102b8c, PROFILE.levelFlags[3][2]), /* of the Frag Fests */
    OF(0x102b8d, PROFILE.levelFlags[3][1]),
    OF(0x102b8e, PROFILE.levelFlags[3][0]),
    OF(0x102b92, PROFILE.levelFlags[3][4]),
    OF(0x102b93, PROFILE.levelFlags[3][3]),
    OF(0x102c2a, PROFILE.slotLevels[0][4]), /* the icons of a character: 0 Turok, 5 Adon, 7 Elite Guard, 17 Raptor */
    OF(0x102c3c, PROFILE.slotLevels[5][1]),
    OF(0x102c42, PROFILE.slotLevels[5][3]),
    OF(0x102c48, PROFILE.slotLevels[7][3]),
    OF(0x102c4b, PROFILE.slotLevels[7][0]),
    OF(0x102c78, PROFILE.slotLevels[17][1]),
    OF(0x102c79, PROFILE.slotLevels[17][0]),
    OF(0x102c7e, PROFILE.slotLevels[17][3]),
    OF(0x13b838, g_gameSession.hud.bars[1].mover.handle),
    OF(0x13b844, g_gameSession.hud.bars[1].target),
    OF(0x1462c8, g_gameSettings.flags),
    OF(0x1462cb, g_gameSettings.flags),
    OF(0x1462d6, g_gameSettings.controllerMode),
    OF(0x14639c, SEAT.resultScore),
    OF(0x14639e, SEAT.score),
    OF(0x14641b, SEAT.character),
    OF(0x1468b6, COUNTERS.timeLimit),
    OF(0x1468b7, COUNTERS.timeLimit),
    OF(0x1468cc, COUNTERS.scores[0]),
    OF(0x1468e0, COUNTERS.counts[0]),
    OF(0x146940, COUNTERS.m_nBastilleShield),
    OF(0x14694c, COUNTERS.transitionActive),
    {nullptr, 0x66b234, 1}, /* the cursor of the medal page of the cartridge, which the port replaced */
    {nullptr, 0x66b236, 1},
    OF(0x6928cc, s_first.fxFlags),
    OF(0x6929dc, s_first.laps),
    OF(0x692ab5, s_first.health),
    OF(0x692b85, s_first.health),
    OF(0x692b96, s_first.ammo[0]),
    OF(0x693404, s_first.hudMovers[0].handle),
    OF(0x69353c, s_first.fxFlags),
    OF(0x69353d, s_first.fxFlags),
    OF(0x6936fc, s_first.fxFlags),
    OF(0x6936fd, s_first.fxFlags),
    OF(0x6937cc, s_first.fxFlags),
    OF(0x6937cd, s_first.fxFlags),
};
enum { NOTED = sizeof k_notes / sizeof k_notes[0] };
static_assert(NOTED + 1 == NOTES, "every note has its row, and the page has a case of its own");

static uint32_t peek(uint32_t address, uint32_t bytes) {
    uint8_t out[4] = {0};
    Test_Check(CartridgeMemory_Read(nullptr, address, out, bytes) == bytes, "the port has the address");
    return (uint32_t)out[0] | (uint32_t)out[1] << 8u | (uint32_t)out[2] << 16u | (uint32_t)out[3] << 24u;
}

static bool lacks(uint32_t address, uint32_t bytes) {
    uint8_t out[4];
    return CartridgeMemory_Read(nullptr, address, out, bytes) == 0;
}

/* A new match: every variable is 0, and Player 1 stands behind another fighter in the list. */
static void clear_game(void) {
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&s_first, 0, sizeof s_first);
    memset(&s_second, 0, sizeof s_second);
    s_second.playerIndex = 1;
    s_second.next = &s_first;
    s_second.health = 0x7F7F7F7F;
    g_gameSession.menu[0].m_ActiveList.head = &s_second;
}

/** Each noted address follows its variable. In a word that starts with its lowest byte, the last bits of the address name the byte. */
static void check_notes(void) {
    int covered = 0;
    for (int i = 0; i < NOTED; i++) {
        const Note *note = &k_notes[i];
        clear_game();
        if (note->variable == nullptr) {
            Test_Check(lacks(note->address, 1), "a note with no variable is refused");
            continue;
        }
        const uint32_t sign = 0x41u + (uint32_t)i;
        const uint32_t word = sign << (8u * (note->address & (note->wide - 1u)));
        Test_Check(peek(note->address, 1) == 0, "a new match has nothing there");
        memcpy(note->variable, &word, note->wide); /* the lowest bytes first, as every machine of the port has them */
        Test_Check(peek(note->address, 1) == sign, "the note reads its variable");
        covered++;
    }
    Test_Check(covered + 1 == NOTES - UNCOVERED, "67 notes are covered, the page among them");
}

/** The numbers of the notes on the page: 7 character select, 9 new game, 10 stage select, 14 quit, 18 complete, 19 save file, 25 pak. */
static void check_page(void) {
    static const int pages[] = {7, 9, 10, 14, 18, 19, 25};
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        s_menu_page = pages[i];
        Test_Check(peek(0x0f3a04, 1) == (uint32_t)pages[i], "a page of the cartridge keeps its number");
    }
    s_notice_page = 14;
    Test_Check(peek(0x0f3a04, 1) == 14, "a notice stands over the menu");
    s_notice_page = -1;
    s_menu_page = 20001;
    Test_Check(peek(0x0f3a04, 1) == 0xFF, "a page of the port has no number there");
    s_menu_page = -1;
    Test_Check(peek(0x0f3a04, 1) == 0xFF, "no page has no number");
}

/** Values of 16 and 32 bits come whole, whatever their place in a word. */
static void check_wide(void) {
    clear_game();
    SEAT.score = 0x1234;
    SEAT.resultScore = 0x5678;
    PROFILE.kills = 0x11223344;
    g_gameSettings.playerSettings[7].killsNormal[7] = 0xBEEF;
    COUNTERS.timeLimit = 1.0f;
    Test_Check(peek(0x14639e, 2) == 0x1234 && peek(0x14639c, 2) == 0x5678, "two halves of a word");
    Test_Check(peek(0x14639c, 4) == 0x12345678, "and the word that holds them");
    Test_Check(peek(0x102b70, 4) == 0x11223344, "a word of a profile");
    Test_Check(peek(0x1468b4, 4) == 0x3F800000, "a number with a fraction");
    /* seat 7 at 0x146398 + 7 * 0x96, and its last kill at 0x2C + 14 */
    Test_Check(peek((0x146398u + 7u * 0x96u + 0x2Cu + 14u) ^ 2u, 2) == 0xBEEF, "the last seat of the cartridge");
}

/** What the port has no variable for is refused as a whole, and a match that is not there reads 0. */
static void check_refusals(void) {
    clear_game();
    Test_Check(lacks(0x000000, 1) && lacks(CARTRIDGE_MEMORY_BYTES - 1, 1), "the ends of the memory");
    Test_Check(lacks(CARTRIDGE_MEMORY_BYTES, 1) && lacks(UINT32_MAX, 4), "past the memory");
    Test_Check(lacks(0x1468f4, 1) && lacks(0x146918, 1) && lacks(0x146920, 1), "the counters that the port dropped");
    Test_Check(lacks(0x102b00 + 4 * 0x190, 1), "past the last profile");
    Test_Check(!lacks(0x14691c, 4) && lacks(0x14691e, 4), "a read that leaves the variables");
    s_first.laps = 3;
    Test_Check(peek(0x6929dc, 2) == 3, "the lives of Player 1");
    g_gameSession.menu[0].m_ActiveList.head = nullptr;
    Test_Check(peek(0x6929dc, 2) == 0 && peek(0x692ab5, 1) == 0, "no match has no player");
    const MoTechMemoryPeek table = CartridgeMemory_Peek();
    Test_Check(table.table.struct_size == sizeof table && table.read == CartridgeMemory_Read, "the table reads the window");
}

int main(void) {
    check_notes();
    check_page();
    check_wide();
    check_refusals();
    return 0;
}
