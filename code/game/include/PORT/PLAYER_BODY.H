/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The body of a player: the definition of the character in the seat and the part of the shared fighter model it names. The pose,
 * the hit test, the shadow and the dead body read the part too, and the player of a first person view is not drawn before any of them.
 * So the part comes with the definition and never waits for a draw, which would leave it at 0, the body of the Oblivion Spawn.
 */
#ifndef PORT_PLAYER_BODY_H
#define PORT_PLAYER_BODY_H

#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/MATCH_ROLES.H"
#include "TYPES.H"

extern void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind);

/** The class of the definitions of the fighters. */
enum { PLAYER_BODY_CLASS = 11 };

/**
 * Finds the part of the model a player shows.
 * @param player The player, with a definition.
 * @return The palette of the monkey for one, else the part of the character.
 */
static inline s8 Player_BodyPart(const SharedPlayer *player) {
    return G_IsMonkey(player->record) ? (s8)MatchRules_GetFragTagPalette(&g_matchRoundCounters)
                                      : (s8)((const struct ActorDefinitionHeader *)player->actor.definition)->first;
}

/**
 * Gives a player the body of the character in the seat, or of the monkey of Frag Tag. A character with no body stops the game.
 * @param player The player.
 */
static inline void Player_TakeBody(SharedPlayer *player) {
    const s32 character = G_IsMonkey(player->record) ? FRAG_TAG_CHARACTER : player->slot;
    void *const definition = Scene_FindActorDefinition(&g_world, PLAYER_BODY_CLASS, character);
    if (definition == 0) {
        G_Fatal("the world has no body for character %d", (int)character);
    }
    player->actor.definition = definition;
    player->actor.team = Player_BodyPart(player);
}

#endif
