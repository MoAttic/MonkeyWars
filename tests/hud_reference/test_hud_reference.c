/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The HUD scale factors are written against the 284 by 222 reference size, not as
 * pasted decimal reciprocals. The named factors must be bit identical to the literals they replace (the 1:1 edition
 * draws with them), and the sources that used the literals must not carry them again. */
#include "COMMON/HUD_REFERENCE.H"
#include "../test_check.h"
#include "../source_tree.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int source_has(const char *path, const char *needle) {
    FILE *f = fopen(Test_SourcePath(path), "rb");
    static char buf[1U << 20U];
    size_t n;
    if (!f) return -1;
    n = fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    Test_Check(fclose(f) == 0, "the file closes");
    return strstr(buf, needle) != NULL;
}

static int same_bits(float a, float b) {
    uint32_t left, right;
    static_assert(sizeof left == sizeof a, "a float is 32 bits");
    memcpy(&left, &a, sizeof left);
    memcpy(&right, &b, sizeof right);
    return left == right;
}

int main(void) {
    static const char *const sources[] = {
        "code/game/src/ENGINE/GAMEFLOW/DRAWCREDITSLINES.c",
        "code/game/src/MENU/ITEMS/PLAYER/PLAYER_DRAWPULSINGMENUSPRITE.c",
        "code/game/src/MENU/PAK/MENU/MENU_DRAWSTYLEDMENUTEXT.c",
    };
    static const char *const reciprocals[] = { "0.0028169013f", "0.0035211267f", "0.0045045046f" };
    size_t s, r;

    Test_Check(HUD_REF_W == 284 && HUD_REF_H == 222, "the reference is the cartridge's 284 by 222 HUD area");
    Test_Check(same_bits(HUD_PER_REF_W, 0.0035211267f), "one reference column is the old 0.0035211267f");
    Test_Check(same_bits(HUD_PER_REF_H, 0.0045045046f), "one reference row is the old 0.0045045046f");
    Test_Check(same_bits(HUD_PER_CREDITS_GRID_W, 0.0028169013f), "one credits column is the old 0.0028169013f");
    Test_Check(HUD_CREDITS_LEFT_MARGIN == 14, "the credits margin is the old 14 pixels");
    for (s = 0; s < sizeof(sources) / sizeof(sources[0]); ++s) {
        for (r = 0; r < sizeof(reciprocals) / sizeof(reciprocals[0]); ++r) {
            Test_Check(source_has(sources[s], reciprocals[r]) == 0, "no decimal reciprocal in a HUD scale expression");
        }
    }
    Test_Check(source_has("code/game/src/ENGINE/GAMEFLOW/DRAWCREDITSLINES.c", "HUD_PER_CREDITS_GRID_W") == 1,
               "the credits lines use the named credits factor");
    puts("hud_reference: named HUD scale factors match the old literals");
    return 0;
}
