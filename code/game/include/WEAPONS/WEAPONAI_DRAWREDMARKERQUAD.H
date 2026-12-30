#ifndef WEAPONS_WEAPONAI_DRAWREDMARKERQUAD_H
#define WEAPONS_WEAPONAI_DRAWREDMARKERQUAD_H
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
extern void Weaponai_DrawRedMarkerQuad(void *, void *);

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
s32 Weaponai_FindNextUsableWeapon(void *player);
s32 Weaponai_NextAvailableWeapon(SharedPlayer *player);
#endif
