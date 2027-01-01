/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The memory of the cartridge out of the variables of the port. See PORT/CARTRIDGE_MEMORY.H.
 *
 * The addresses are those of the symbols of RageWarsDecomp for USA v1.1. The game keeps its records under other sizes than the
 * console: a match has sixteen seats and a pointer may take eight bytes. So each value has a row of its own here.
 */
#include <stddef.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/CARTRIDGE_MEMORY.H"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/** Where the processor of the console sees its memory. */
static constexpr uint32_t CONSOLE_BASE = 0x80000000u;

/** What turns the address of a byte in a word that starts with its lowest byte into that of the console, and back. */
static constexpr uint32_t WORD_SWAP = 3u;

/** The records of the console. */
enum { PROFILES = 4, SEATS = 8, SEAT_BYTES = 0x96, PROFILE_BYTES = 0x190, GAUGES = 2, GAUGE_BYTES = 0x48 };

/** The page of the menus when none is open, as the console has it for no screen. */
enum { NO_PAGE = 0xFF };

/** Values of one size that follow each other in a record. */
typedef struct Cells {
    uint32_t at;     /* the offset in the record of the console */
    uint32_t count;  /* how many values */
    uint32_t wide;   /* the bytes of one: 1, 2 or 4 */
    uint32_t offset; /* the offset in the record of the port */
} Cells;

/** Records of one kind that follow each other on the console. */
typedef struct Region {
    uint32_t start, stride, records;
    const void *(*record)(uint32_t index); /* the record of the port, nullptr while there is none */
    const Cells *cells;
    size_t cell_count;
} Region;

#define ENTRIES(table) (sizeof(table) / sizeof(table)[0])
#define SPAN(at, count, wide, type, member) {(at), (count), (wide), (uint32_t)offsetof(type, member)}
#define WHOLE(at, wide, type, member) \
    SPAN(at, (uint32_t)(sizeof(((const type *)nullptr)->member) / (wide)), wide, type, member)

/* ---- the records ---------------------------------------------------------------------------------------------------- */

/* The record of a profile has the layout of the cartridge, so a run of bytes or words is one row. */
static_assert(sizeof(Profile) == PROFILE_BYTES, "the profile keeps the size of the cartridge");
static_assert(offsetof(Profile, owner) == 0xC, "the owner keeps its place");
static_assert(offsetof(Profile, bonus2) == 0x14, "the bonuses keep their place");
static_assert(offsetof(Profile, wins) == 0x6C, "the statistics keep their place");
static_assert(offsetof(Profile, statisticsTail) == 0x78, "the unlocks and levels keep their place");
static_assert(offsetof(Profile, times) == 0x94, "the best times keep their place");
static_assert(offsetof(Profile, trackFlags) == 0x124, "the milestones and icons keep their place");
static const Cells k_profile[] = {
    SPAN(0x00, 8, 1, Profile, name),
    SPAN(0x08, 1, 4, Profile, time),
    SPAN(0x0C, 4, 1, Profile, owner),
    SPAN(0x10, 1, 4, Profile, progress),
    SPAN(0x14, 0x6C - 0x14, 1, Profile, bonus2),
    SPAN(0x6C, 3, 4, Profile, wins),
    SPAN(0x78, 0x94 - 0x78, 1, Profile, statisticsTail),
    SPAN(0x94, (0x124 - 0x94) / 4, 4, Profile, times),
    SPAN(0x124, PROFILE_BYTES - 0x124, 1, Profile, trackFlags),
};

/* The settings, and from 0x5D8 on the counters of the match. Three counters of the cartridge have no variable here: 0x62C and 0x650
 * told whether Frag Tag and Capture the Flag run, and 0x658 who has the flag. */
static const Cells k_settings[] = {
    WHOLE(0x000, 4, Shared_Game, flags),
    WHOLE(0x004, 4, Shared_Game, unlockedLevels),
    WHOLE(0x008, 4, Shared_Game, sceneMask),
    WHOLE(0x00C, 1, Shared_Game, autoSlopePitch),
    WHOLE(0x00D, 1, Shared_Game, controllerMode),
    WHOLE(0x010, 4, Shared_Game, lightingGamma),
    WHOLE(0x014, 2, Shared_Game, packedOptions),
    WHOLE(0x016, 1, Shared_Game, hudFade),
    WHOLE(0x017, 1, Shared_Game, stereo),
    WHOLE(0x018, 1, Shared_Game, volume),
    WHOLE(0x01B, 1, Shared_Game, bloodMode),
    WHOLE(0x01C, 1, Shared_Game, debugMode),
    WHOLE(0x01D, 1, Shared_Game, local),
    WHOLE(0x01E, 1, Shared_Game, mode1E),
    WHOLE(0x01F, 1, Shared_Game, twoPlayerScreenPreference),
    WHOLE(0x020, 4, Shared_Game, speedFactor),
    /* The cartridge has one byte for each limit, which is the low byte here. */
    SPAN(0x024, 1, 1, Shared_Game, laps),
    SPAN(0x025, 1, 1, Shared_Game, players),
    SPAN(0x026, 1, 1, Shared_Game, trialOther),
    SPAN(0x027, 1, 1, Shared_Game, trialScore),
    WHOLE(0x028, 1, Shared_Game, multiplayerRuleBytes),
    WHOLE(0x02B, 1, Shared_Game, bonusIcon),
    WHOLE(0x02C, 1, Shared_Game, firstMultiplayerWeaponEnabled),
    WHOLE(0x02D, 1, Shared_Game, menuToggles),
    WHOLE(0x036, 1, Shared_Game, trainingLevelAndLapOptions),
    WHOLE(0x580, 1, Shared_Game, resolution),
    WHOLE(0x581, 1, Shared_Game, language),
    WHOLE(0x5B4, 4, Shared_Game, state),
    WHOLE(0x5D8, 4, Shared_Game, counters.m_GameTimeFifteenth),
    WHOLE(0x5DC, 4, Shared_Game, counters.m_GameTimeSeconds),
    WHOLE(0x5E0, 4, Shared_Game, counters.m_GameTimeMinutes),
    WHOLE(0x5E4, 4, Shared_Game, counters.m_GameTimeHours),
    WHOLE(0x5E8, 4, Shared_Game, counters.m_GameOverTimer),
    WHOLE(0x5EC, 4, Shared_Game, counters.timeLimit),
    WHOLE(0x5F0, 4, Shared_Game, counters.mode),
    WHOLE(0x5F4, 4, Shared_Game, counters.elapsed),
    WHOLE(0x5F8, 4, Shared_Game, counters.state),
    WHOLE(0x5FC, 4, Shared_Game, counters.teams),
    WHOLE(0x600, 4, Shared_Game, counters.round),
    WHOLE(0x604, 4, Shared_Game, counters.scores),
    WHOLE(0x618, 4, Shared_Game, counters.counts),
    WHOLE(0x630, 4, Shared_Game, counters.m_FragTagLimit),
    WHOLE(0x634, 4, Shared_Game, counters.m_FragTagPlayerPos),
    WHOLE(0x638, 4, Shared_Game, counters.m_FragTagPlayerChosen),
    WHOLE(0x63C, 4, Shared_Game, counters.m_FragTagSelectionType),
    WHOLE(0x640, 4, Shared_Game, counters.m_FragTagFlipTimer),
    WHOLE(0x644, 4, Shared_Game, counters.mask),
    WHOLE(0x648, 4, Shared_Game, counters.m_nFragTagSkin),
    WHOLE(0x64C, 4, Shared_Game, counters.m_FragTagMode),
    WHOLE(0x654, 4, Shared_Game, counters.otherLimit),
    WHOLE(0x65C, 4, Shared_Game, counters.m_CTFMode),
    WHOLE(0x660, 4, Shared_Game, counters.first),
    WHOLE(0x664, 4, Shared_Game, counters.m_bCreditsSeenOnce),
    WHOLE(0x668, 4, Shared_Game, counters.m_bPhoenixRoomActive),
    WHOLE(0x66C, 4, Shared_Game, counters.m_EndOfGameWarp),
    WHOLE(0x670, 4, Shared_Game, counters.enabled),
    WHOLE(0x674, 4, Shared_Game, counters.m_nTalsetLives),
    WHOLE(0x678, 4, Shared_Game, counters.m_nBastilleShield),
    WHOLE(0x67C, 4, Shared_Game, counters.m_nBastilleTimer),
    WHOLE(0x680, 4, Shared_Game, counters.humanWon),
    WHOLE(0x684, 4, Shared_Game, counters.transitionActive),
};

/* A seat. The tables by opponent have sixteen places here and eight on the cartridge. */
static const Cells k_seat[] = {
    WHOLE(0x00, 2, Shared_PlayerSettingsRecord, total),
    WHOLE(0x02, 2, Shared_PlayerSettingsRecord, unknown02),
    WHOLE(0x04, 2, Shared_PlayerSettingsRecord, score),
    WHOLE(0x06, 2, Shared_PlayerSettingsRecord, resultScore),
    WHOLE(0x08, 2, Shared_PlayerSettingsRecord, resultAlternate),
    WHOLE(0x0A, 2, Shared_PlayerSettingsRecord, rewardStatistic),
    SPAN(0x0C, SEATS, 2, Shared_PlayerSettingsRecord, killsSpecial),
    SPAN(0x1C, SEATS, 2, Shared_PlayerSettingsRecord, deathsSpecial),
    SPAN(0x2C, SEATS, 2, Shared_PlayerSettingsRecord, killsNormal),
    SPAN(0x3C, SEATS, 2, Shared_PlayerSettingsRecord, deathsNormal),
    WHOLE(0x4C, 1, Shared_PlayerSettingsRecord, weapons),
    WHOLE(0x62, 1, Shared_PlayerSettingsRecord, loadout),
    WHOLE(0x78, 1, Shared_PlayerSettingsRecord, enabled),
    WHOLE(0x79, 1, Shared_PlayerSettingsRecord, yawSensitivity),
    WHOLE(0x7A, 1, Shared_PlayerSettingsRecord, sensitivity),
    WHOLE(0x7B, 1, Shared_PlayerSettingsRecord, profileMode),
    WHOLE(0x7C, 1, Shared_PlayerSettingsRecord, remap),
    WHOLE(0x7D, 1, Shared_PlayerSettingsRecord, pitchMode),
    WHOLE(0x7E, 1, Shared_PlayerSettingsRecord, aimActive),
    WHOLE(0x7F, 1, Shared_PlayerSettingsRecord, slot),
    WHOLE(0x80, 1, Shared_PlayerSettingsRecord, character),
    WHOLE(0x81, 1, Shared_PlayerSettingsRecord, variant),
    WHOLE(0x82, 1, Shared_PlayerSettingsRecord, controllerFlag),
    WHOLE(0x83, 1, Shared_PlayerSettingsRecord, selection),
    WHOLE(0x84, 1, Shared_PlayerSettingsRecord, labelReserved),
    WHOLE(0x8D, 1, Shared_PlayerSettingsRecord, counted),
    WHOLE(0x8E, 1, Shared_PlayerSettingsRecord, roundEnded),
    WHOLE(0x90, 1, Shared_PlayerSettingsRecord, assigned),
    WHOLE(0x91, 1, Shared_PlayerSettingsRecord, locked),
    WHOLE(0x92, 1, Shared_PlayerSettingsRecord, rank),
    WHOLE(0x93, 1, Shared_PlayerSettingsRecord, team),
    WHOLE(0x94, 1, Shared_PlayerSettingsRecord, controlMode),
    WHOLE(0x95, 1, Shared_PlayerSettingsRecord, active),
};

/* A gauge of the session, such as the health of a boss: what it shows, whether it is up and what it moves to. */
static const Cells k_gauge[] = {
    WHOLE(0x38, 4, Bar, mover.handle),
    WHOLE(0x40, 4, Bar, enabled),
    WHOLE(0x44, 4, Bar, target),
};

static const Cells k_page[] = {{0, 1, 1, 0}};

/* The console puts the players of a match on its heap, at a place that follows from the characters it has loaded. The public notes on
 * the game name values of Player 1 at four such places. Here each of them is Player 1 wherever the console would have put it. */
static const Cells k_player_lives[] = {
    WHOLE(0x122C, 4, SharedPlayer, fxFlags),
    WHOLE(0x133C, 4, SharedPlayer, laps),
};
static const Cells k_player_flags[] = {WHOLE(0x122C, 4, SharedPlayer, fxFlags)};
static const Cells k_player_health[] = {
    WHOLE(0x5E4, 4, SharedPlayer, health),
    WHOLE(0x122C, 4, SharedPlayer, fxFlags),
};
static const Cells k_player_rounds[] = {
    WHOLE(0x5E4, 4, SharedPlayer, health),
    SPAN(0x5F4, 1, 2, SharedPlayer, ammo),
    WHOLE(0xE64, 4, SharedPlayer, hudMovers[0].handle),
    WHOLE(0x122C, 4, SharedPlayer, fxFlags),
};
enum { PLAYER_BYTES = 0x16E8 };

/* ---- where the port keeps them ---------------------------------------------------------------------------------------- */

/**
 * Finds a profile.
 * @param index From 0.
 * @return The record.
 */
static const void *profile_at(uint32_t index) {
    return &g_localPlayerProfiles[index];
}

/**
 * Finds the settings and counters of the match.
 * @param index Not read, since there is one.
 * @return The record.
 */
static const void *settings_at(uint32_t index) {
    (void)index;
    return &g_gameSettings;
}

/**
 * Finds the seat that a new player starts from.
 * @param index Not read, since there is one.
 * @return The record.
 */
static const void *new_seat_at(uint32_t index) {
    (void)index;
    return &g_gameSettings.defaults;
}

/**
 * Finds a seat of the match.
 * @param index From 0.
 * @return The record.
 */
static const void *seat_at(uint32_t index) {
    return &g_gameSettings.playerSettings[index];
}

/**
 * Finds a gauge of the session.
 * @param index 0 or 1.
 * @return The record.
 */
static const void *gauge_at(uint32_t index) {
    return &g_gameSession.hud.bars[index];
}

/**
 * Finds the number of the page on top of the menus. The pages of the cartridge keep their numbers in the port, and its own pages have
 * numbers past a byte.
 * @param index Not read, since there is one.
 * @return The byte, NO_PAGE with no page of the cartridge open.
 */
static const void *page_at(uint32_t index) {
    static uint8_t page;
    static const int layers[] = {UI_LAYER_NOTICE, UI_LAYER_MENU};
    int top = -1;
    (void)index;
    for (size_t i = 0; i < ENTRIES(layers) && top < 0; i++) {
        top = UI_ScreenTop(layers[i]);
    }
    page = top >= 0 && top < NO_PAGE ? (uint8_t)top : (uint8_t)NO_PAGE;
    return &page;
}

/**
 * Finds Player 1 in the match.
 * @param index Not read, since a place holds one player.
 * @return The record, nullptr outside a match.
 */
static const void *first_player(uint32_t index) {
    (void)index;
    const SharedPlayer *player = g_gameSession.menu[0].m_ActiveList.head;
    while (player != nullptr && player->playerIndex != 0) {
        player = player->next;
    }
    return player;
}

#define PLAYER_PLACE(start, cells) {(start), PLAYER_BYTES, 1, first_player, (cells), ENTRIES(cells)}

static const Region k_regions[] = {
    {0x80102B00u, PROFILE_BYTES, PROFILES, profile_at, k_profile, ENTRIES(k_profile)},
    {0x80146398u, SEAT_BYTES, SEATS, seat_at, k_seat, ENTRIES(k_seat)},
    {0x80146302u, SEAT_BYTES, 1, new_seat_at, k_seat, ENTRIES(k_seat)},
    {0x801462C8u, 0x688, 1, settings_at, k_settings, ENTRIES(k_settings)},
    {0x8013B7B8u, GAUGE_BYTES, GAUGES, gauge_at, k_gauge, ENTRIES(k_gauge)},
    {0x800F3A07u, 1, 1, page_at, k_page, ENTRIES(k_page)},
    PLAYER_PLACE(0x806916A0u, k_player_lives),
    PLAYER_PLACE(0x80692310u, k_player_flags),
    PLAYER_PLACE(0x806924D0u, k_player_health),
    PLAYER_PLACE(0x806925A0u, k_player_rounds),
};

/* ---- the read --------------------------------------------------------------------------------------------------------- */

/**
 * Reads one byte of a value as the console has it, the highest byte first.
 * @param record The record of the port.
 * @param cells The row of the value.
 * @param in The offset of the byte in the row.
 * @return The byte.
 */
static uint8_t byte_of(const void *record, const Cells *cells, uint32_t in) {
    const uint8_t *value = (const uint8_t *)record + cells->offset + (size_t)(in / cells->wide) * cells->wide;
    const uint32_t shift = 8u * (cells->wide - 1u - in % cells->wide);
    uint16_t half = 0;
    uint32_t word = 0;
    if (cells->wide == 1u) {
        return *value;
    }
    if (cells->wide == sizeof half) {
        memcpy(&half, value, sizeof half);
        return (uint8_t)((uint32_t)half >> shift);
    }
    memcpy(&word, value, sizeof word);
    return (uint8_t)(word >> shift);
}

/**
 * Reads a byte of the console memory from one region.
 * @param region The region.
 * @param at The address on the console.
 * @param out Receives the byte, 0 while the record is not there.
 * @return False when the region has no value there.
 */
static bool region_byte(const Region *region, uint32_t at, uint8_t *out) {
    if (at < region->start || at - region->start >= region->stride * region->records) {
        return false;
    }
    const uint32_t in = (at - region->start) % region->stride;
    for (size_t i = 0; i < region->cell_count; i++) {
        const Cells *cells = &region->cells[i];
        if (in >= cells->at && in - cells->at < cells->count * cells->wide) {
            const void *record = region->record((at - region->start) / region->stride);
            *out = record != nullptr ? byte_of(record, cells, in - cells->at) : 0;
            return true;
        }
    }
    return false;
}

/**
 * Reads a byte of the console memory.
 * @param at The address on the console.
 * @param out Receives the byte.
 * @return False when the port has no variable for it.
 */
static bool console_byte(uint32_t at, uint8_t *out) {
    for (size_t i = 0; i < ENTRIES(k_regions); i++) {
        if (region_byte(&k_regions[i], at, out)) {
            return true;
        }
    }
    return false;
}

/**
 * Copies bytes of the window.
 * @param self Not read.
 * @param address The first address.
 * @param out Receives the bytes.
 * @param bytes How many.
 * @return bytes, or 0 when the port has no variable for one of them.
 */
uint32_t CartridgeMemory_Read(void *self, uint32_t address, uint8_t *out, uint32_t bytes) {
    (void)self;
    if (address >= CARTRIDGE_MEMORY_BYTES || bytes > CARTRIDGE_MEMORY_BYTES - address) {
        return 0;
    }
    for (uint32_t i = 0; i < bytes; i++) {
        if (!console_byte(CONSOLE_BASE + ((address + i) ^ WORD_SWAP), &out[i])) {
            return 0;
        }
    }
    return bytes;
}

/**
 * Gives the window as the table that a service reads through.
 * @return The table.
 */
MoTechMemoryPeek CartridgeMemory_Peek(void) {
    return (MoTechMemoryPeek){.table = MOTECH_TABLE_HEADER(MoTechMemoryPeek), .read = CartridgeMemory_Read};
}
