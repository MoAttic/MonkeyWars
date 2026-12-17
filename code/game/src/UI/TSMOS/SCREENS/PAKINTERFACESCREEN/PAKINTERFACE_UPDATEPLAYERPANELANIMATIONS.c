#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/NAME.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_UPDATEPLAYERPANELANIMATIONS.H"
#include "FRONTEND/PAKINTERFACE_PULSEIDLEPANELLABELS.H"

/* Steps each channel's fade timer and writes the level its curve currently reaches. */



extern ResourceSmpFlickerCreateFlickerWidget *SmpOverlay_GetSlotValue(void *, s32);
extern void PAKInterface_IncrementNameCharacter(s32);
extern void PAKInterface_DecrementNameCharacter(s32);


void PAKInterface_UpdatePlayerPanelAnimations(s32 phaseStep) {
    f32 bobValue;
    s32 nextCharacterAnimationFrame;
    s32 nextRosterAnimationFrame;
    s32 panelState;
    s32 characterAnimationState;
    s32 selectedLabelOffset;
    ResourceSmpFlickerCreateFlickerWidget *animatedLabel;
    s32 player;
    Blk *playerPanel;
    Blk *characterPanel;
    Blk *panelPhaseStorage;
    Blk *selectedPhaseStorage;
    Blk *idlePhaseStorage;

    player = 0;
    do {
#if __SIZEOF_POINTER__ > 4
        playerPanel = (Blk *)((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + (player * sizeof(PakProfilePanelState)));
#else
#line 35
        playerPanel = (Blk *)((char *)g_pakProfileScreenState + (player * sizeof(PakProfilePanelState)));
#endif
        panelState = playerPanel->panelState;
        switch (panelState) {
        case 0:
            PAKInterface_PulseIdlePanelLabels(player);
            break;
        case 12:
#if __SIZEOF_POINTER__ > 4
            animatedLabel = SmpOverlay_GetSlotValue(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->list, void *), player);
#else
#line 42
            animatedLabel = SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *), player);
#endif
#if __SIZEOF_POINTER__ > 4
            selectedPhaseStorage = (Blk *)((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + (player * 4));
#else
#line 43
            selectedPhaseStorage = (Blk *)((char *)g_pakProfileScreenState + (player * 4));
#endif
            bobValue = (Math_Cosf((f32)player + ((f32)selectedPhaseStorage->animationClock * 0.005f)) * 100.0f) + 150.0f;
            animatedLabel->value = bobValue;
#if __SIZEOF_POINTER__ > 4
            characterPanel = (Blk *)((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + (player * sizeof(PakProfilePanelState)));
#else
#line 46
            characterPanel = (Blk *)((char *)g_pakProfileScreenState + (player * sizeof(PakProfilePanelState)));
#endif
            characterAnimationState = characterPanel->nameEntryPhase;
            switch (characterAnimationState) {
            case 0:
                nextCharacterAnimationFrame = characterPanel->nameEntryTimer + 1;
                characterPanel->nameEntryTimer = nextCharacterAnimationFrame;
                if (nextCharacterAnimationFrame >= 6) {
                    PAKInterface_DecrementNameCharacter(player);
                }
                break;
            case 1:
                nextRosterAnimationFrame = characterPanel->nameEntryTimer + 1;
                characterPanel->nameEntryTimer = nextRosterAnimationFrame;
                if (nextRosterAnimationFrame >= 6) {
                    PAKInterface_IncrementNameCharacter(player);
                }
                break;
            case 2:
                break;
            }
            break;
        case 4:
            selectedLabelOffset = ((playerPanel->selectedNote - playerPanel->noteScrollOffset) * 4) + (player * 2920);
#if __SIZEOF_POINTER__ > 4
            animatedLabel = GUEST_GET(((Blk *)((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + selectedLabelOffset))->noteLabel, ResourceSmpFlickerCreateFlickerWidget *);
#else
#line 69
            animatedLabel = ((Blk *)((char *)g_pakProfileScreenState + selectedLabelOffset))->noteLabel;
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
            idlePhaseStorage = (Blk *)((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + (player * 4));
#else
#line 70
            idlePhaseStorage = (Blk *)((char *)g_pakProfileScreenState + (player * 4));
#endif
            bobValue = (Math_Cosf((f32)player + ((f32)idlePhaseStorage->animationClock * 0.005f)) * 100.0f) + 150.0f;
            animatedLabel->value = bobValue;
            break;
        }
#if __SIZEOF_POINTER__ > 4
        panelPhaseStorage = (Blk *)((char *)GUEST_GET(g_pakProfileScreenState, struct PakMenuController *) + (player * 4));
#else
#line 75
        panelPhaseStorage = (Blk *)((char *)g_pakProfileScreenState + (player * 4));
#endif
        panelPhaseStorage->animationClock = panelPhaseStorage->animationClock + phaseStep;
        player += 1;
    } while (player < 4);
}
