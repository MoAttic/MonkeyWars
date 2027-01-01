/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pack weapons in play (monkeywars.weapon/1). A pack weapon is a record like one of the cartridge, whose operations
 * and state table lead here: who holds one, how it fires, what it throws, how it is drawn and where it lies.
 */
#ifndef PORT_PACK_ARMS_H
#define PORT_PACK_ARMS_H

#include <stdbool.h>
#include <stdint.h>

#include "TYPES.H"

struct SharedPlayer;
struct Shared_PlayerSettingsRecord;
struct LevelActor;
struct Dest;
struct GameplayCamera;
struct StaticObject;
struct AiController;
struct RunnerArms;

/* The model a pack weapon hides behind: its first person actor runs the animations of this weapon, and nobody sees it. */
enum { PACK_ARMS_CARRIER = 5 };

/** Takes every pack weapon from a player and gives those of the settings record, with the rounds a spawn brings. */
void PackArms_Arm(struct SharedPlayer *player);

/** Empties the hands of a player, so that no reload, wind up or pause between shots outlasts a life. */
void PackArms_LetGo(const struct SharedPlayer *player);

/**
 * Gives a player a pack weapon.
 * @param player The player.
 * @param number The weapon number.
 * @param place The place of the wheel, 0 to 7.
 * @return False when the place holds the weapon in hand or the weapon does not load. It is hidden then, with its reason on
 * stderr.
 */
bool PackArms_Give(struct SharedPlayer *player, s32 number, s32 place);

/** Fills the stores a held pack weapon draws on, for a seat that a runner pins to it. */
void PackArms_Supply(struct SharedPlayer *player, s32 number);

/** Counts the shots and the rounds of a pack weapon since the last tick of a weapon check, then gives it the rounds of the
 * condition, a RUNNER_ARMS_* of PORT/RUNNER_MATCH.H. restart counts from here. */
void PackArms_Check(struct SharedPlayer *player, s32 number, int condition, int restart, struct RunnerArms *seat);

/** Lets a player who is shown by the snapshot of another machine hold a weapon. A weapon of the cartridge needs nothing. */
void PackArms_Show(struct SharedPlayer *player, s32 number);

/** Runs the hands of a player for one frame: the update of the idle and the walk state of g_packWeaponStates. */
void PackArms_Tick(struct LevelActor *actor, struct Dest *fireState);

/** Chooses a pack weapon for a bot by the range to its target and the weight of each weapon.
 * @param brain The bot.
 * @param others How many weapons of the cartridge it may pick from. Each counts 1.
 * @return The weapon number, or -1 when it keeps to the others. */
s32 PackArms_BotChoice(struct AiController *brain, u32 others);

/** Tells whether a bot can go on with a pack weapon: it owns the weapon, a mode of it has rounds and the target is not too far.
 * @param brain The bot.
 * @param number The weapon number.
 * @return False for a weapon of the cartridge. */
bool PackArms_BotHolds(const struct AiController *brain, s32 number);

/** Holds or lets go of the trigger of a bot whose hand holds a pack weapon.
 * @return False for a weapon of the cartridge, which its own table handles. */
bool PackArms_BotFires(struct AiController *brain);

/** Steps the shots, the effects and the lights once a frame, after the particles. */
void PackArms_Step(void);

/** Ends every shot and effect and forgets who took which pickup. A match start calls it. */
void PackArms_Reset(void);

/** Queues the shots and the effects of the world for a view, inside its model batch. */
void PackArms_DrawWorld(const struct GameplayCamera *view);

/** Draws the trails, the beams and the tracers for the view in work. */
void PackArms_DrawLines(void);

/** Tells which pack weapon lies at a weapon pickup of the arena. The weapon of the cartridge and the open power weapons of the
 * packs take turns there.
 * @return The weapon number, or -1 for the one of the cartridge. */
s32 PackArms_Lying(const void *pickup);

/** Draws the pack weapon that lies at a pickup. It turns, rises and grows back as the item that the arena places there, so the
 * theme of the arena or of the Trials room sets its motion. @return False when the pickup shows its own model. */
bool PackArms_DrawLying(const struct StaticObject *pickup, void *lights);

/** Tells whether a player may take the pack weapon of a pickup: key 3 or 7 is free and the player holds none like it. */
bool PackArms_MayTake(const struct SharedPlayer *player, s32 number);

/** Hands a pack weapon from a pickup to a player. @return True when it was taken. */
bool PackArms_Take(struct SharedPlayer *player, const void *pickup, s32 number);

/**
 * Loads the turning model of a weapon for the menus.
 * @param number The weapon number.
 * @param size Receives the longest side of the model.
 * @return Its model key, or 0 for a weapon that does not load. It is hidden then.
 */
uint32_t PackArms_MenuModel(s32 number, float *size);

/** Releases every pack weapon at the end of the program, after the last match. */
void PackArms_Shutdown(void);

#endif
