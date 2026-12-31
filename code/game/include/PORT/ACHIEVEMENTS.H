/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The awards of the port over the achievement contract of the engine (motech/achievement.h).
 *
 * The program carries the data files of Rage Wars and of the port. Every pack and the mounted mod may bring one more, and none of
 * them is named here. Player 1 alone has badges, in the one file <user>/achievements/player1.json, which holds the career counters too
 * (PORT/CAREER.H). It stays with the first seat whatever name the player goes by. Nothing here writes a Controller Pak: the medals and
 * the icons of the cartridge are only read, and the rules that give them are those of the cartridge.
 */
#ifndef PORT_ACHIEVEMENTS_H
#define PORT_ACHIEVEMENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/award_art.h"
#include "motech/achievement.h"
#include "motech/fs.h"
#include "qcommon/com_seat.h"
#include "ui/screens/match_ids.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Pack_Model;

/** The local players who can be in a match. Only the first of them has a profile. */
enum { AWARDS_PLAYERS = COM_SEAT_LOCAL_MAX };

/**
 * Reads the data files and hands the awards to the pages. The boot calls it once, after the packs are mounted.
 * @param folder The folder of the profile.
 * @param fs The file seam, which outlives the game.
 * @return MOTECH_OK, or the refusal of a data file of the program itself. A bad file of a pack or a mod is named on stderr and left out.
 */
int Awards_Boot(const char *folder, const MoTechFs *fs);

/**
 * Says which mod is mounted. The program calls it whenever it mounts one, also before Awards_Boot.
 * @param id The folder of the mod, empty or nullptr for none. Its data file names it in lower case.
 * @param title What the player reads.
 */
void Awards_SetMod(const char *id, const char *title);

/** Lets go of the profile. */
void Awards_Shutdown(void);

/**
 * Gives a service a place in the profile. Only a plugin calls it.
 * @param sink The service.
 * @return The refusals of motech_achievement_add_sink.
 */
int Awards_AddSink(const MoTechAchievementSink *sink);

/** Reads the packs and the mod again when they changed, takes the medals and icons of Player 1 over and loads the badges for the
 * menus. HONORS calls it before it opens a page. */
void Awards_Prepare(void);

/**
 * Reports a counter of a game for a player. That of any player but the first is dropped.
 * @param player The player, 0 to AWARDS_PLAYERS minus one.
 * @param game The game, pack or mod.
 * @param counter The counter.
 * @param value Its value.
 */
void Awards_Report(int player, const char *game, const char *counter, uint32_t value);

/** Reports the finished match when Player 1 was in it, adds it to the career counters and gives the results screen the badges it brought. */
void Awards_MatchEnd(void);

/**
 * Reads what a player has done in a mode since this build counts it. Any player but the first has done nothing.
 * @param player The player, 0 to AWARDS_PLAYERS minus one.
 * @param type The match type, or the kind of a mode of code/modes. Blood Lust and Team Blood Lust are one mode here.
 * @param out Receives it.
 */
void Awards_ModeRecord(int player, int type, MatchRecord *out);

/**
 * The trophy rule of Rage Wars. It reads the profile record of the cartridge and writes nothing to it.
 * @param record The 400 bytes of the record.
 * @return True with all 50 medals and all 36 minigame icons.
 */
bool Awards_RageWarsPlatinum(const uint8_t record[400]);

/**
 * Names the face of the coin of an award.
 * @param index The award, from 0.
 * @param held It is earned. Any other one is dark steel.
 * @param out Receives it.
 * @return False for an award that is not there and for a path that is too long.
 */
bool Awards_Face(int index, bool held, AwardFace *out);

/**
 * Loads the 3D model of an award: the one its file names, or the coin with its medal on both faces.
 * @param index The award, from 0.
 * @param out Receives the model.
 * @return MOTECH_OK or the refusal of the load.
 */
int Awards_LoadModel(int index, struct Pack_Model *out);

#ifdef __cplusplus
}
#endif

#endif
