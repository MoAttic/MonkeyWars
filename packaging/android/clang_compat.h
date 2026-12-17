/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Force-included in the original units when the NDK clang builds them (armeabi-v7a; x86 uses gcc like the Linux game).
 * gcc accepts a call to an undeclared function followed by a prototype that differs in return type (a warning);
 * clang makes it an error. These are the prototypes the original source declares after such a call, given first so
 * the call is not implicit. No behaviour changes: it is the declaration the unit already carries. */
struct SharedPlayer;
extern void Fx_BuildControllerState(char *, struct SharedPlayer *);
