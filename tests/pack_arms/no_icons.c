/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No pack weapon to name and no shape in the program, for the tests of game units that draw a rack beside a fighter. */
#include "assets/builtin_art.h"
#include "assets/pack_arsenal.h"

const char *Pack_ArsenalName(int number) {
    (void)number;
    return nullptr;
}

bool Builtin_HasImage(const char *path) {
    (void)path;
    return false;
}
