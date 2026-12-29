/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PARTICLE_PARTICLE_BINDFRAME_H
#define PARTICLE_PARTICLE_BINDFRAME_H
#include "ANIM/ANIMATION_FRAME.H"
#include "TYPES.H"

/**
 * Binds one frame of the texture of an effect for vertices whose coordinates run from -0x8000 to 0, as those of the sprite
 * quad do. A picture stored as a half is mirrored to a whole one on each axis its effect asks for.
 * @param texture Cache handle of the texture resource.
 * @param format The head of the texture, as Textload_ReadTextureAnimationInfo gives it.
 * @param flags The flags of the effect record.
 * @param frame Frame index.
 */
void Particle_BindFrame(void *texture, const struct Shared_AnimFrame *format, u32 flags, s32 frame);

#endif
