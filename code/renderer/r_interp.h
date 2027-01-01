/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_INTERP_H
#define R_INTERP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Engine-level transform interpolation registry decoupled from fixed-rate simulation.
 * Fixed simulation ticks publish previous/current 4x4 transforms keyed by stable engine identity
 * (viewport camera, actor bone, held view weapon, pickup, projectile, particle, ribbon, marker),
 * together with the memory slot bound by the tick's draw pass. Render passes evaluate interpolated
 * matrices at any alpha in [0, 1] across arbitrary viewport counts (1P to 32P and beyond) without
 * guessing from draw commands or guest memory snapshots. */

typedef enum {
    R_INTERP_CAMERA_PROJ = 0,
    R_INTERP_CAMERA_WEAPON_PROJ = 1,
    R_INTERP_CAMERA_HUD_PROJ = 2,
    R_INTERP_ACTOR_BONE = 3,
    R_INTERP_ATTACHED = 4,
    R_INTERP_SIMPLE = 5,
    R_INTERP_PARTICLE = 6,
    R_INTERP_FX_QUAD = 7,
    R_INTERP_RIBBON = 8,
    R_INTERP_MARKER = 9,
    R_INTERP_KIND_COUNT = 10
} R_InterpKind;

enum {
    R_INTERP_FLAG_NONE = 0u,
    R_INTERP_FLAG_SNAP = 1u << 0u
};

typedef struct R_InterpState R_InterpState;

typedef struct R_InterpSample {
    float prev[16];
    float curr[16];
    uint64_t owner;
    uint32_t kind;
    uint32_t sub;
    uint8_t snapped;
    uint8_t moved;
} R_InterpSample;

R_InterpState *R_InterpCreate(void);
void R_InterpDestroy(R_InterpState *state);
void R_InterpReset(R_InterpState *state);

/* Advance to the next fixed simulation tick, clearing per-tick address bindings. */
void R_InterpBeginTick(R_InterpState *state);

/* Tells that no picture shows the open tick, so what only the draw records misses it. A track goes on over such ticks
 * when it was recorded on the last shown one. Called after R_InterpBeginTick, which forgets it for the next tick. */
void R_InterpTickUnseen(R_InterpState *state);

/* Mark an engine owner (camera, player, actor, weapon) as cut/teleported/respawned so its next
 * published transform snaps (prev = curr) with zero smearing. */
void R_InterpCutOwner(R_InterpState *state, uint64_t owner);

/* Record a 4x4 float matrix for (owner, kind, sub) with identity tag, bound to memory slot addr. */
void R_InterpRecord(R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                    uintptr_t addr, const float curr[16], uint32_t flags);

/* Decode a 16.16 fixed-point packed 4x4 matrix (16 32-bit words: 8 integer halves, 8 fractional halves)
 * and record it via R_InterpRecord. */
void R_InterpRecordPackedFixed(R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                               uintptr_t addr, const void *packed_fixed_64b, uint32_t flags);

/* Look up the engine-published interpolation sample bound to matrix memory slot addr on the current tick. */
bool R_InterpLookupAddr(const R_InterpState *state, uintptr_t addr, R_InterpSample *out);

/* The sample the record of matrix memory slot addr left on tick, for the current tick or the one before it: the
 * graphics work may draw a frame a tick after the game built it, and that frame holds the matrices its own
 * tick recorded. Any other tick has nothing. */
bool R_InterpLookupAddrAt(const R_InterpState *state, uintptr_t addr, uint64_t tick, R_InterpSample *out);

/* The sample an owner published for (kind, sub): the newest tick that recorded it, whatever memory slot it was bound to. */
bool R_InterpLookupOwner(const R_InterpState *state, uint64_t owner, uint32_t kind, uint32_t sub, R_InterpSample *out);

/* Records a bone of a thing the eye holds, such as the first person weapon, under (owner, R_INTERP_ACTOR_BONE, sub). eye is
 * the affine pose of the eye in the world and curr the bone in the world, both as this tick has them. A newer eye moves the
 * stored older matrix into its frame, so a blend between the two is the motion of the thing as the eye sees it: a thing
 * fixed to the eye stands still on screen however the eye walks and turns. The rules of a record hold, and a track that
 * was not held starts afresh. An eye or a bone that is not finite, or an eye with no inverse, is not published. */
void R_InterpRecordHeld(R_InterpState *state, uint64_t owner, uint32_t sub, uint64_t tag, const float eye[16],
                        const float curr[16]);

/* True when a cut of the owner takes effect on this tick. The query counts as the owner's first use of the cut, so a
 * caller that publishes under a key of its own can carry the cut over to that key. */
bool R_InterpOwnerCut(R_InterpState *state, uint64_t owner);

/* Publishes where an owner stands on this tick: the eye of a camera or the root of an actor, in world units. The rules of a
 * record hold: another tag, a cut, a tick with no place and a jump no real motion makes start it afresh. */
void R_InterpRecordPlace(R_InterpState *state, uint64_t owner, uint64_t tag, const float place[3]);

/* How far the place of an owner moved from the tick before to this one. False, with a zero step, when it stands still, was
 * cut or published no place on this tick: a place that is not published again never moves twice. */
bool R_InterpStep(const R_InterpState *state, uint64_t owner, float step[3]);

uint64_t R_InterpTick(const R_InterpState *state);
size_t R_InterpActiveCameraCount(const R_InterpState *state);
size_t R_InterpBindingCount(const R_InterpState *state);

/* Evaluate interpolated 4x4 matrix at alpha in [0, 1]. Exact endpoints at 0 and 1.
 * Orthonormal/uniformly-scaled affine modelview transforms, mirrored or not, interpolate rotation via shortest-arc
 * quaternion slerp, scale linearly, and translation linearly. Camera view projections are split into rotation,
 * world position and lens, and each part is blended on its own, so a camera and the world pose of anything held
 * to it stay locked at every subframe (original quirk erased: the cartridge showed each pose for a whole tick; the feel
 * kept: no extrapolation, so a look never runs ahead of the game's own last tick). Anything else that is
 * non-uniform or sheared interpolates component-wise. */
void R_InterpEvalMatrix(const float prev[16], const float curr[16], float alpha, uint32_t kind, float out[16]);

/* Turns a camera view projection (R_INTERP_CAMERA_PROJ) by the late mouse look of one render picture, in the camera's own
 * frame: yaw in radians, positive to the right, and pitch, positive upward. The world position and the lens stay. false, with
 * out a copy of in, when in is no camera view projection or an angle is not finite. */
bool R_InterpApplyViewTurn(const float in[16], float yaw, float pitch, float out[16]);

/* Shared engine singleton used by the game tick emitter and renderer. */
R_InterpState *R_InterpGlobal(void);
void R_InterpGlobalReset(void);
void R_InterpGlobalBeginTick(void);
void R_InterpGlobalTickUnseen(void);
void R_InterpGlobalCutOwner(uint64_t owner);
void R_InterpGlobalRecord(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                          uintptr_t addr, const float curr[16], uint32_t flags);
void R_InterpGlobalRecordPackedFixed(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                                     uintptr_t addr, const void *packed_fixed_64b, uint32_t flags);
void R_InterpGlobalRecordHeld(uint64_t owner, uint32_t sub, uint64_t tag, const float eye[16], const float curr[16]);
bool R_InterpGlobalOwnerCut(uint64_t owner);
void R_InterpGlobalRecordPlace(uint64_t owner, uint64_t tag, const float place[3]);
bool R_InterpGlobalStep(uint64_t owner, float step[3]);
bool R_InterpGlobalLookupAddr(uintptr_t addr, R_InterpSample *out);
bool R_InterpGlobalLookupOwner(uint64_t owner, uint32_t kind, uint32_t sub, R_InterpSample *out);
bool R_InterpGlobalLookupAddrAt(uintptr_t addr, uint64_t tick, R_InterpSample *out);

#ifdef __cplusplus
}
#endif

#endif
