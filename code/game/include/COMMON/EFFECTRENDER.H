#ifndef COMMON_EFFECTRENDER_H
#define COMMON_EFFECTRENDER_H
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern float g_triggerSoundWeightEu;
extern float g_roundTransitionTimerDe;
extern void * g_introTextLinesByLanguage[];
extern int g_forceMarkerRemovedTextEuropean[];
extern int g_forceMarkerAttractTextEuropean[];
extern int g_forceMarkerRepulseTextEuropean[];
extern int g_playerStatusMessage1Translations[];
extern int g_playerStatusMessage2Translations[];
extern int g_playerStatusMessage3Translations[];
extern int g_playerStatusMessage4Translations[];
extern int g_playerStatusMessage5Translations[];
extern int g_playerStatusMessage6Translations[];
extern int g_playerStatusMessage7Translations[];
extern int g_playerStatusMessage8Translations[];
extern int g_playerStatusMessage9Translations[];
extern int g_playerStatusMessage10Translations[];
extern int g_playerStatusMessage11Translations[];
extern int g_playerStatusMessage12Translations[];
extern int g_playerStatusMessage13Translations[];
extern int g_playerStatusMessage14Translations[];
extern int g_slotSelectionTextReferenceEu4[];
extern int g_characterPreviewTextReferenceEu1[];
extern int g_characterPreviewTextReferenceShared6[];
extern int g_characterPreviewTextReferenceShared7[];
extern int g_characterPreviewTextReferenceShared8[];
extern int g_resultsRoundsOneFormatLocalized[];
extern int g_resultsRoundsTwoFormatLocalized[];
extern int g_resultsRoundsThreeFormatLocalized[];
extern int g_resultsLapsOneFormatLocalized[];
extern int g_resultsLapsTwoFormatLocalized[];
extern int g_resultsLapsThreeFormatLocalized[];
extern int g_resultsLapsFourFormatLocalized[];
extern int g_resultsLapsFiveFormatLocalized[];
extern int g_resultsGoalOneFormatLocalized[];
extern int g_resultsGoalTwoFormatLocalized[];
extern int g_resultsTimeLimitFormatLocalized[];
extern int g_resultsMinutesSecondsOneFormatLocalized[];
extern int g_resultsMinutesSecondsTwoFormatLocalized[];
extern int g_resultsMinutesOneFormatLocalized[];
extern int g_resultsMinutesTwoFormatLocalized[];
extern int g_resultsPlayerOrLivesOneFormatLocalized[];
extern int g_resultsPlayerOrLivesTwoFormatLocalized[];
extern int g_resultsGoalLabelFormatLocalized[];
extern int g_slotSelectionTextReferenceEu7[];
extern void *g_localizedPakStatusHeading[];
extern void *g_resultsRankTexts[];
extern int g_playerHitCounts[];
extern int g_playerCountedShots[];
/* Effect render defaults, copied as the complete 0x1C-byte record. */
extern struct CCollisionInfo2_t g_effectRenderDefaults;
extern int g_curvePredictorBitCount;
extern void *g_curvePredictorByteCursor;
extern int g_curveSampleBitCount_de;
extern void *g_curveSampleByteCursor;
extern CVector3 g_spawnReferencePosition;
extern int g_playerAlternateActionModifierEnabled;
extern int g_frontendEntryState;
extern void * g_screenDefaultFocus;
extern void *g_textGlyphBuffer;
extern int g_textGlyphSpacing;
#endif
