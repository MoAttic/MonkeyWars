/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_CONTROLLER_SESSION_OPERATIONS_H
#define COMMON_CONTROLLER_SESSION_OPERATIONS_H
#include "TYPES.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PACKED.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LEVEL_INPUT.H"
s16 Ovlgame_InitializeControllerSession(void);
s32 Ovlgame_ResetControllerProfile(ControllerProfile *profile, s32 mode);
#endif
