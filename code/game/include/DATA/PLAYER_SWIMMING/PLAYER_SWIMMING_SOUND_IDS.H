#ifndef DATA_PLAYER_SWIMMING_PLAYER_SWIMMING_SOUND_IDS_H
#define DATA_PLAYER_SWIMMING_PLAYER_SWIMMING_SOUND_IDS_H
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/LENS_FLARE.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/GLOBALS.H"
#include "COMMON/SHARED_MENUSELECTION.H"
#include "COMMON/MENU_SETUP_VERSIONS.H"
#include "COMMON/MENU_UI_PROVIDERS.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
/* The three climb sounds are entries 11 to 13 of the stride sound table in every ROM (0x2C past its halfword alias).
 * Each id is the low half of a 32-bit word, so it is read as the word and narrowed, as strideSound does: a halfword
 * bound at the id's own address reads the other half of the word on a little-endian host (0 where the game holds 1). */
enum { PLAYER_CLIMB_STEP_SOUND_ENTRY = 11, PLAYER_CLIMB_RELEASE_SOUND_ENTRY = 12, PLAYER_CLIMB_JUMP_SOUND_ENTRY = 13 };
#endif
