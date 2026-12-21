#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_PULSEIDLEPANELLABELS.H"

/* Pulses entry index of the 2920 byte panel records g_pakProfileScreenState points to. The pulse is the cosine of
   index plus the entry's phase word at 0x2C scaled by g_pakPanelPulsePhaseScale[0], times
   g_pakPanelPulsePhaseScale[1] plus g_pakPanelPulseUnsignedThreshold[0]. Its unsigned result is stored as the alpha
   byte of the two label widgets of the entry's window. */

enum { PULSE_LABEL_WIDGET_FIRST = 706, PULSE_LABEL_WIDGET_SECOND = 707 };

extern struct ResourceSmpFlickerCreateFlickerWidget *Node_FindWidgetByResourceId(void *, s32);
extern u32 n64c_f32_to_u32(f32);

void PAKInterface_PulseIdlePanelLabels(s32 index) {
    struct PakMenuController *menu = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *);
    const float phase = (float)menu->selected[index] * g_pakPanelPulsePhaseScale[0];
    const float pulse = Math_Cosf((float)index + phase) * g_pakPanelPulsePhaseScale[1] + g_pakPanelPulseUnsignedThreshold[0];
    const u32 alpha = n64c_f32_to_u32(pulse);
    const struct EntryPAKInterfacePulseIdlePanelLabels *entry =
        (const struct EntryPAKInterfacePulseIdlePanelLabels *)((char *)menu + index * sizeof(PakProfilePanelState));
    void *window = GUEST_GET(entry->window, void *);
    Node_FindWidgetByResourceId(window, PULSE_LABEL_WIDGET_FIRST)->value = alpha;
    Node_FindWidgetByResourceId(window, PULSE_LABEL_WIDGET_SECOND)->value = alpha;
}
