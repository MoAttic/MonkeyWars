#ifndef COMMON_GAMEPLAY_REACTION_RULES_H
#define COMMON_GAMEPLAY_REACTION_RULES_H
#include "TYPES.H"
#include "COMMON/RENDERCOUNTERS.H"
extern s32 Graphu64_NextEventRandom(void);

/* Every level load picks one of the three Frag Tag skins with one event draw, the levels behind the menus too. */
static inline void MatchRules_DrawFragTagSkin(CGameStatus *rules)
{
    rules->m_nFragTagSkin = Graphu64_NextEventRandom() % 3;
}

static inline u8 MatchRules_GetFragTagPalette(const CGameStatus *rules)
{
    return (u8)rules->m_nFragTagSkin;
}

/* Match-rule fields from src/Player_DrawHeadsUpDisplay_GameplayReactionRules.c. */
#if defined(__has_include)
#endif
#endif
