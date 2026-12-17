#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_EFFECTRENDER_H
#define COMMON_EFFECTRENDER_H
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern float g_triggerSoundWeightEu;
extern float g_roundTransitionTimerDe;
extern float g_creditsNextLineDelayEu;
extern double g_longLongHighWordUnsignedBias;
extern double g_longLongHighWordHalfwordScale;
extern double g_longLongLowWordUnsignedBias;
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
extern int g_resultsFourPlayerHeadingTranslations[];
extern int g_resultsThreePlayerHeadingTranslations[];
extern int g_packedButtonOptionStepTextTableEu[];
extern char *g_pakOwnerChannelLabels[];
extern int g_pakSizeUnder50Text[];
extern int g_pakSizeUnder150Text[];
extern int g_pakSizeUnder300Text[];
extern int g_pakSizeUnder500Text[];
extern int g_pakSizeUnder800Text[];
extern int g_pakSizeUnder1300Text[];
extern int g_pakSizeUnder2000Text[];
extern int g_pakSizeUnder3000Text[];
extern int g_pakSizeUnder4500Text[];
extern int g_pakSizeUnder6500Text[];
extern int g_pakSizeUnder9999Text[];
extern int g_pakSizeAtLeast9999Text[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_localizedPakStatusHeading[];
#else
#line 68
extern u8 *g_localizedPakStatusHeading[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakChannelLabelTexts_eu[];
#else
#line 70
extern char *g_pakChannelLabelTexts_eu[];
#endif
extern int g_pakStatusDefaultText[];
extern int g_pakStatusStateOneText[];
extern int g_pakStatusStateTwoText[];
extern int g_pakStatusStateThreeText[];
extern int g_pakStatusStateFourText[];
extern char *g_playerPartnerSuffixByLanguage[];
extern int g_playerNamePrefixByLanguage[];
extern int g_localizedPlayerNameSuffixes[];
extern int g_playerNameSuffixByLanguage[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_volumeZeroValueLabels[];
#else
#line 80
extern u8 *g_volumeZeroValueLabels[];
#endif
extern u8 *g_musicPreviewValueText_eu[];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultsRankTexts[];
#else
#line 82
extern char **g_resultsRankTexts[];
#endif
extern int g_playerHitCounts[];
extern int g_playerCountedShots[];
/* Effect render defaults, copied as the complete 0x1C-byte record. */
extern struct CCollisionInfo2_t g_effectRenderDefaults;
extern int g_damageShieldSelection;
extern unsigned char g_damageShieldSelectionLowByte;
/* Effect direction vector: ROM callers copy the three words at +0/+4/+8. */
extern CVector3 g_particleSharedInitialDirection;
extern int g_playerMovementRuleMode;
extern int g_particleOwnerEffectFlags;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioFrameTasks[];
#else
#line 93
extern unsigned char g_audioFrameTasks[];
#define g_audioFrameTasks STORAGE_VIEW(g_audioFrameTasks, struct Work56EC8 * [])
#endif
extern int g_audioSamplesPerFrame;
extern int g_audioCommandBufferSamples;
extern int g_curvePredictorBitCount;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_curvePredictorByteCursor;
#else
#line 97
extern void * g_curvePredictorByteCursor;
#endif
extern int g_curveSampleBitCount_de;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_curveSampleByteCursor;
#else
#line 99
extern void * g_curveSampleByteCursor;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_sceneLightSources;
#else
#line 100
extern void * g_sceneLightSources;
#endif
extern int g_skyLayerDescriptors;
extern int g_skyLayerDescriptorCount;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_particleLinkedAttachmentEffect;
#else
#line 103
extern void * g_particleLinkedAttachmentEffect;
#endif
extern CVector3 g_spawnReferencePosition;
extern int g_cameraShakeEffectList;
extern int g_playerAlternateActionModifierEnabled;
extern int g_fragTagSelectionClearedFlag;
extern int g_playerRespawnHealth;
extern unsigned long long g_previousFrameSystemTime;
extern int g_frameTimingTicks;
extern int g_frontendEntryState;
extern GUEST_FIELD(void *) g_screenDefaultFocus;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioTransformFftTable;
#else
#line 113
extern struct FftTables * g_audioTransformFftTable;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioContextHeapBuffer;
#else
#line 114
extern u8 *g_audioContextHeapBuffer;
#endif
extern int g_audioContextHeapBytes;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_textGlyphBuffer;
#else
#line 116
extern struct GlyphBuffer * g_textGlyphBuffer;
#endif
extern int g_textGlyphSpacing;
extern int g_encodedSelectedLevelIndex;
extern int k_encodedLevelIdJumpTable_de[];
#endif
