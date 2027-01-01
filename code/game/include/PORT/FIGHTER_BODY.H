/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_FIGHTER_BODY_H
#define PORT_FIGHTER_BODY_H
/**
 * @module What a player with the look of a pack character is drawn and heard with. The base body stays for every rule of
 * the game. A look is read on its first use. One that does not load is hidden with its reason, and its player keeps the base
 * body alone. Nothing else here writes to the match.
 */
#include <stdbool.h>

#include "COMMON/VECTOR3.H"
#include "motech/animation.h"
#include "motech/physics.h"

/* World units in one metre of a pack character, its ragdoll and the ground it falls on. The base characters stand 184.32
 * units tall, so a pack character of 1.85 metres stands as tall as they do. */
enum { FIGHTER_UNITS_PER_METRE = 100 };

struct SharedPlayer;
struct LevelActor;
/* Both tables come from the plugins of the start. Bind comes before the first match and Fighter_Shutdown at the end. */
void Fighter_Bind(const MoTechAnimationApi *animation, const MoTechPhysicsApi *physics);
void Fighter_Shutdown(void);
/* Loads the look of a player that was just placed, starts its pose afresh and leaves its dead body behind. */
void Fighter_Placed(struct SharedPlayer *player);
typedef struct FighterBody {
    void **resource; /* a model block as the cache hands out, for the draw passes */
    void *body;      /* packed bone records of the look */
    void *gun;       /* 22 packed records, all of them the place of the gun */
    void *flag;      /* 22 packed records, all of them the place of the flag */
} FighterBody;
/* The picture of a player in this built frame. False for a base character and for one that wears the frag tag body. */
bool Fighter_BodyOf(struct SharedPlayer *player, FighterBody *out);
/* An attack leaves the weapon in the hands of a player, in its mode 1 or 2. The look makes the move of its class once for each. */
void Fighter_Fired(struct SharedPlayer *player, int mode);
/* Where a place on the gun of the base body, bone 16, lies on the gun of the look. The same place for any other bone and for a
 * base character. */
CVector3 Fighter_GunPlace(const struct LevelActor *actor, int bone, CVector3 place);
/* Loads the look of a pack character now. False when it does not load, and then it is hidden. */
bool Fighter_Ready(int number);
/* Asked in each frame a bay shows a pack character. True once its look can be drawn. A look that is not loaded yet waits for
 * the bay to rest on it, so that a player who flicks through the cast loads nothing on the way, and then a worker reads it while
 * the frames go on. False for a hidden one. */
bool Fighter_PortraitReady(int number, int seat);
/* Asked by the question mark, which shows another fighter in each built frame. True for a look that can be drawn now. A worker
 * reads the others one after another, the longest refused first, and seldom once as many are loaded as are kept. */
bool Fighter_WheelReady(int number);
/* Waits for the look a worker reads and lets it go. Call it before the packs are mounted again. */
void Fighter_DropReading(void);
/* Takes the pose of a bay down once another fighter stands in it, so its look may leave the memory. */
void Fighter_LeavePortrait(int seat);
/* Draws a pack character into the bay that g_selectPreviewState names, with its portrait clip. The bay is ready for it. */
void Fighter_DrawPortrait(int number, int seat, float turn);
/* True while a heavy overkill still shows the burst of the cartridge: g_gibs ORIGINAL, or a fighter that never comes apart
 * at a level that splits. FIGHTER_FALLEN.c answers it. */
bool Fighter_KeepsGibBurst(const struct SharedPlayer *player);
/* Plays a voice cue of the look at its chest. The seat of the player hears it centered, every other one at its place. A cue the
 * pack lists as missing is silent. False for a base character and for one that wears the frag tag body, so the caller plays the
 * sound of the game. */
bool Fighter_PlayCue(struct SharedPlayer *player, const char *cue);
/* Plays a cue of the look for what its body does to the arena: swim, splash or gib. False when the look brings no such sound,
 * so the caller plays that of the arena, which every fighter makes. */
bool Fighter_PlayContact(struct SharedPlayer *player, const char *cue);
/* True while the gun of a player fires or its arms strike. */
bool Fighter_Shoots(const struct SharedPlayer *player);
/* The solid triangles whose box meets a box, in metres, counter clockwise from outside. The arrays live until the next call. */
bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out);

/**
 * Counts the pack fighters made ready with their rigs since the program started, those let go of since then too.
 * @return The count.
 */
uint64_t Fighter_LooksMade(void);

#endif
