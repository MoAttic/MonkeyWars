/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No open pack weapon and no picture of one, for the tests of game units that list or draw them. */
#include "ONSCRN/PACK_PICTURE.H"
#include "assets/pack_arsenal.h"

const Pack_Weapon *Pack_ArsenalByNumber(int number) {
    (void)number;
    return nullptr;
}

size_t Pack_ArsenalOpenCount(Pack_Keys keys) {
    (void)keys;
    return 0;
}

int Pack_ArsenalOpen(Pack_Keys keys, size_t nth) {
    (void)keys;
    (void)nth;
    return -1;
}

void PackPicture_Size(s32 picture, s32 *width, s32 *height) {
    (void)picture;
    *width = 0;
    *height = 0;
}

/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
s32 PackPicture_Draw(s32 picture, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 rgba) {
    (void)picture;
    (void)x;
    (void)y;
    (void)scaleX;
    (void)scaleY;
    (void)rgba;
    return 0;
}
