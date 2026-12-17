#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/FRONTEND_RESOURCE_LOAD_STATE.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"

/* Points a field's text at the label for the state word g_frontendResourceLoadStage: one of 3 strings through the jump table
   k_pakConfirmationLabelStateJumpTable for states 0 to 4, and g_pakConfirmationDefaultLabel for any other state. Returns zero. */





s32 Frontend_SelectPakConfirmationLabel(struct PakActionLabelView *field) {
    u32 state = g_frontendResourceLoadStage;

    if (state >= 5) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_3;
        case 2: goto case_3;
        case 3: goto case_1;
        case 4: goto case_2;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_pakConfirmationDefaultLabel);
#else
#line 29
    field->text = g_pakConfirmationDefaultLabel;
#endif
#line 30
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_pakConfirmationDefaultLabel);
#else
#line 32
    field->text = g_pakConfirmationDefaultLabel;
#endif
#line 33
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_pakConfirmationDefaultLabel);
#else
#line 35
    field->text = g_pakConfirmationDefaultLabel;
#endif
#line 36
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, g_pakConfirmationActiveLabel);
#else
#line 38
    field->text = g_pakConfirmationActiveLabel;
#endif
#line 39
done:
    return 0;
}
