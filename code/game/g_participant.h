/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef G_PARTICIPANT_H
#define G_PARTICIPANT_H
/**
 * @module The fighters of a match as MoTech participants. Each one has a controller that fills its move command: a local
 * human, a bot, a remote machine or a recording. The world reads the command and never asks who filled it.
 *
 * One step of the world is one fill of every participant, then one apply for each player before it moves. The commands have
 * the form of PORT/PLAYER_COMMAND.H, so a controller can build one with Player_CommandRead. A broken rule stops the game.
 */

#include <motech/participant.h>
#include <stdint.h>

#include "qcommon/com_seat.h"

enum { G_PARTICIPANTS_MAX = COM_SEAT_MAX };
enum { G_SKILL_MAX = 2 };

/** The side of a fighter in a trial. */
enum { G_SIDE_CHALLENGER = 1, G_SIDE_OPPONENT = 2 };

struct Profile;
struct SharedPlayer;

/** What a fighter is in the match, whoever drives it. */
typedef struct GParticipantSeat {
    MoTechParticipantId id;  /* below G_PARTICIPANTS_MAX */
    uint8_t localSeat;       /* the seat on this machine of a local human, else 0 */
    uint8_t side;            /* G_SIDE_CHALLENGER or G_SIDE_OPPONENT */
    uint8_t skill;           /* 0 to G_SKILL_MAX, which scales nothing */
    int16_t respawnFrames;   /* 0 waits for the player */
    struct Profile *profile; /* nullptr for no unlock, no upgrade and no gate */
} GParticipantSeat;

/** Starts a match with no participant. The one before it ends here. */
void G_ParticipantsOpen(void);

/** Ends the match and frees its participants. */
void G_ParticipantsClose(void);

/**
 * Seats a player.
 *
 * @param player The player. It holds one seat of a match at most.
 * @param seat Its place in the match. The id must be free.
 * @param controller Fills its commands. The game keeps a copy.
 */
void G_ParticipantSeat(struct SharedPlayer *player, const GParticipantSeat *seat, const MoTechController *controller);

/**
 * Hands a participant to another controller. Its side, skill, profile and state stay.
 *
 * @param id The participant.
 * @param localSeat The seat on this machine of a local human, else 0.
 * @param controller Fills its commands from the tick on. The game keeps a copy.
 * @param tick The first tick of the controller, later than the one filled last.
 */
void G_ParticipantSwap(MoTechParticipantId id, uint8_t localSeat, const MoTechController *controller, uint64_t tick);

/**
 * Fills the command of every participant. A controller without a command repeats its last one, which presses nothing.
 *
 * @param tick The tick of the commands. It rises from call to call.
 */
void G_ParticipantsFill(uint64_t tick);

/**
 * Writes the command filled last into the input fields of a player.
 *
 * @param player A seated player.
 */
void G_ParticipantApply(struct SharedPlayer *player);

/**
 * Finds the player of a participant.
 *
 * @param id The participant.
 * @return The player, or nullptr for a free id.
 */
struct SharedPlayer *G_ParticipantPlayer(MoTechParticipantId id);

#endif
