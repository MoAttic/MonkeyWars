/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "COMMON/RENDERCOUNTERS.H"

#include <stdio.h>
#include <string.h>

_Static_assert(__builtin_offsetof(Shared_MatchRules, teamColour) == __builtin_offsetof(CGameStatus, m_nFragTagSkin),
               "the palette must read the native Frag Tag skin word");
_Static_assert(sizeof(((Shared_MatchRules *)0)->teamColour) == sizeof(s32),
               "the palette must use the full native word");

int main(void)
{
    static const s32 skins[] = { 0, 1, 2, 0x31000002 };
    static const u8 palettes[] = { 0, 1, 2, 2 };

    for (size_t i = 0; i < sizeof skins / sizeof skins[0]; ++i) {
        const CGameStatus status = { .m_bFragTagOn = 1, .m_nFragTagSkin = skins[i] };
        Shared_MatchRules rules;

        memcpy(&rules, &status, sizeof rules);
        if (rules.countRule != 1 || MatchRules_GetFragTagPalette(&rules) != palettes[i]) {
            printf("FAIL Frag Tag skin 0x%x must select palette %u\n",
                   (unsigned)skins[i], (unsigned)palettes[i]);
            return 1;
        }
    }
    return 0;
}
