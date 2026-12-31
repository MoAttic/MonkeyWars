/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the units of the pack weapons share: the loaded weapon, the hands of each seat and the space of the game.
 *
 * A pack is right handed, with x to the left of what faces +z. The space of the game is its mirror in x, so a model is drawn
 * by a matrix that turns x over. A character file is drawn at 100 units a metre and a level file at 50.
 */
#ifndef GAME_ARMS_PACK_ARMS_H
#define GAME_ARMS_PACK_ARMS_H

#include <stdbool.h>
#include <stdint.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/FIGHTER_BODY.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "assets/pack_arsenal.h"
#include "assets/pack_weapon_view.h"
#include "fighter/arms_trigger.h"
#include "level/level_build.h"
#include "motech/vec3.h"
#include "qcommon/com_seat.h"

enum { ARMS_SEATS = COM_SEAT_MAX, ARMS_NODE_IN_USE = 0x600 };

/** The models of one weapon, each under a key of its own. */
typedef enum ArmsPart {
    ARMS_PART_VIEW, ARMS_PART_VIEW_LOW, ARMS_PART_HELD, ARMS_PART_MENU, ARMS_PART_SHOT, ARMS_PART_SHOT_ALT, ARMS_PART_MUZZLE, ARMS_PART_MUZZLE_ALT,
    ARMS_PART_IMPACT, ARMS_PART_IMPACT_ALT, ARMS_PARTS
} ArmsPart;

/** A weapon that was loaded once. It keeps its place in memory to the end of the program, since players point at its record. */
typedef struct Arm {
    int number;
    const Pack_Weapon *weapon;
    const Pack_WeaponSpec *spec;
    Pack_WeaponTracks tracks[PACK_DETAILS]; /* empty for a detail the weapon does not bring */
    float (*inverse[PACK_DETAILS])[16];     /* the inverse bind matrix of each joint */
    float menu_size; /* the longest side of the turning model */
    WeaponRecord record;
    WeaponOperations operations;
    const char *title;      /* the name list of the record points here */
    struct { s16 store, most, effect, cost; } shared[PACK_WEAPON_MODES]; /* the ammunition classes of a shared store */
} Arm;

/** A model block and its cache node, by which the draws of the game take a model of a key. */
typedef struct ArmsNode {
    uint32_t block[4];
    CacheResourceNode node;
} ArmsNode;

/** The hands of one player. */
typedef struct ArmsSeat {
    const SharedPlayer *player;
    float (*joints)[16];     /* of the model, in its own space */
    uint32_t (*records)[16]; /* the packed matrices of the last draw */
    ArmsNode view, body; /* before the eye and in the hand */
    int number; /* the weapon the hands were set for, 0 for none */
    Pack_ViewClipId clip;
    float clock;  /* seconds in the clip */
    float kick;   /* metres the model still stands back */
    uint32_t voice; /* the sound of a wind up or a reload, 0 for none */
    ArmsHands hands;
    uint32_t held[16];       /* the packed matrix in the hand of the body */
    bool in_hand;            /* held is of a draw */
} ArmsSeat;

/** Finds a weapon and loads what a match needs of it. @return The weapon, NULL when it does not load. */
Arm *Arms_Of(int number);
/** The detail that the game draws the weapon before the eye in now. */
Pack_ViewDetail Arms_Detail(const Arm *arm);
/** Loads a model of a weapon unless it is held. @return Its key, 0 when the weapon has no such model or it does not load. */
uint32_t Arms_Model(Arm *arm, ArmsPart part);
/** Points a node at the model of a key. */
void Arms_NodeSet(ArmsNode *node, uint32_t key);
/** Starts a sound of a weapon where a shot of it lands. @return Its voice, 0 for a cue the pack lists as missing. */
uint32_t Arms_Cue(const Arm *arm, const char *cue, CVector3 place);

/**
 * Starts a sound of the weapon a player holds, which that player hears centered.
 * @param arm The weapon.
 * @param cue The cue name.
 * @param player Who holds it.
 * @return Its voice, 0 for a cue the pack lists as missing.
 */
uint32_t Arms_HandCue(const Arm *arm, const char *cue, const SharedPlayer *player);

/**
 * Starts a sound of a shot in the air, which the player who fired it hears centered.
 * @param arm The weapon.
 * @param cue The cue name.
 * @param player Who fired.
 * @param place Where the shot is.
 * @return Its voice, 0 for a cue the pack lists as missing.
 */
uint32_t Arms_ShotCue(const Arm *arm, const char *cue, const SharedPlayer *player, CVector3 place);
/** The hands of a player, set for the weapon the player holds. NULL for a weapon of the cartridge. */
ArmsSeat *Arms_SeatOf(SharedPlayer *player, Arm **arm);
/** The matrix from the eye of a player to the world. The eye looks along its -z, with +x to its left and +y up. */
void Arms_Eye(SharedPlayer *player, float out[16]);
/** The operations' draws, of ARMS_DRAW.c. */
void Arms_DrawView(SharedPlayer *player, const void *lights);
void Arms_DrawHeld(SharedPlayer *player, const void *hand, const void *lights);
/** Advances the clip and the kick of a seat. */
void Arms_StepView(ArmsSeat *seat, const Arm *arm, float seconds);
/** The place of the muzzle of a player in the world, by the view of the player or by the body. */
CVector3 Arms_Muzzle(SharedPlayer *player, const Arm *arm);
/** Fires one shot of the mode in use. power is the share of the damage. */
void Arms_Fire(SharedPlayer *player, Arm *arm, uint32_t mode, float power);
/** Releases the hands of every seat. */
void Arms_SeatsDrop(void);
/** Forgets which pickup shows what. */
void Arms_PickupsForget(void);

static inline MoTechVec3 Arms_Metres(CVector3 v) {
    return motech_vec3(v.x / LEVEL_UNITS_PER_METRE, v.y / LEVEL_UNITS_PER_METRE, v.z / LEVEL_UNITS_PER_METRE);
}

static inline CVector3 Arms_Units(MoTechVec3 v) {
    return (CVector3){v.x * LEVEL_UNITS_PER_METRE, v.y * LEVEL_UNITS_PER_METRE, v.z * LEVEL_UNITS_PER_METRE};
}

#endif
