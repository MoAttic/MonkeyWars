#ifndef COMMON_GAMEPLAY_REACTION_RULES_H
#define COMMON_GAMEPLAY_REACTION_RULES_H
#include "TYPES.H"
#include "COMMON/RENDERCOUNTERS.H"
static inline u8 MatchRules_GetFragTagPalette(const CGameStatus *rules)
{
    return (u8)rules->m_nFragTagSkin;
}

/* Match-rule fields from src/Player_DrawHeadsUpDisplay_GameplayReactionRules.c. */
#if defined(__has_include)
#endif
#endif
