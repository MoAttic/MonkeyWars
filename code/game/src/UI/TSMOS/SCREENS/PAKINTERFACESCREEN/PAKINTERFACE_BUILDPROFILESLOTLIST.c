#include "TYPES.H" /* the draft_fields struct headers below spell s32/u16/u8; types.h must precede them */
#include "FRONTEND/PAKMENU.H"
#include "COMMON/MEASUREDRECAT0V1.H"
#include "COMMON/MEASURED.H"
#include "COMMON/MEASUREDRECAT14V4.H"
#include "COMMON/MEASUREDRECAT14V2.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GFX.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/OWNERRECAT8V2.H"
#include "COMMON/GROUP.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/MTX.H"
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
#include "COMMON/COLORENTRY.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/OBJRECAT26DD8.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/OBJRECAT18V1.H"
#include "COMMON/ALPARAM_S.H"
#include "COMMON/ALDELAY28.H"
#include "COMMON/OSPIHANDLE_S.H"
#include "COMMON/OSTASK_T.H"
#include "COMMON/OSVISCALE.H"
#include "COMMON/CTX.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/LABEL.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/STATERECAT91.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/OBJB.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ARGB_COLOR.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_FINDPROFILEOWNER.H"

/* Initializes four player-menu slots and selects the first available child node. */

#if defined(VERSION_DE)
enum { PAK_SLOT_RESOURCE_688 = 716, PAK_SLOT_RESOURCE_689 = 713, PAK_SLOT_RESOURCE_690 = 714, PAK_SLOT_RESOURCE_691 = 715, PAK_SLOT_RESOURCE_692 = 712, PAK_SLOT_RESOURCE_694 = 718 };
#elif defined(VERSION_EU)
enum { PAK_SLOT_RESOURCE_688 = 688, PAK_SLOT_RESOURCE_689 = 689, PAK_SLOT_RESOURCE_690 = 690, PAK_SLOT_RESOURCE_691 = 691, PAK_SLOT_RESOURCE_692 = 692, PAK_SLOT_RESOURCE_694 = 694 };

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_slotSelectionTextReferenceShared7[];
#else
#line 68
extern void *g_slotSelectionTextReferenceShared7[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_slotSelectionTextReferenceShared6[];
#else
#line 69
extern void *g_slotSelectionTextReferenceShared6[];
#endif

#elif defined(VERSION_EU_X)
enum { PAK_SLOT_RESOURCE_688 = 764, PAK_SLOT_RESOURCE_689 = 761, PAK_SLOT_RESOURCE_690 = 762, PAK_SLOT_RESOURCE_691 = 760, PAK_SLOT_RESOURCE_692 = 763, PAK_SLOT_RESOURCE_694 = 766 };

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_slotSelectionTextReferenceShared7[];
#else
#line 74
extern void *g_slotSelectionTextReferenceShared7[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_slotSelectionTextReferenceShared6[];
#else
#line 75
extern void *g_slotSelectionTextReferenceShared6[];
#endif

#else
enum { PAK_SLOT_RESOURCE_688 = 688, PAK_SLOT_RESOURCE_689 = 689, PAK_SLOT_RESOURCE_690 = 690, PAK_SLOT_RESOURCE_691 = 691, PAK_SLOT_RESOURCE_692 = 692, PAK_SLOT_RESOURCE_694 = 694 };

#endif
extern void Widget_SetWidgetFlag100(MenuWidget *record, int enable);
extern void SmpOverlay_ShowSlotNode(sm_dlmultiuser *context, s32 index, NodeMenuShowSlotById *node);
#if __SIZEOF_POINTER__ > 4
extern MenuWidget *SmpOverlay_GetSlotValue(void *, s32);
#else
extern MenuWidget *SmpOverlay_GetSlotValue(void *,s32);
#endif
extern s32 Widget_ListHasFlag100(MenuWidget *);
void PAKInterface_BuildProfileSlotList(s32 player) {
 s32 i;
 MenuWidget *label,*value;
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].chosen=0;
#else
#line 88
 g_pakProfileScreenState->players[player].chosen=0;
#endif
 /* the hub EC30 returns the item view; nodes[] hold this unit's MenuWidget storage */
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[0], (MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *),PAK_SLOT_RESOURCE_694));
#else
#line 90
 g_pakProfileScreenState->players[player].nodes[0]=(MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget,PAK_SLOT_RESOURCE_694);
#endif
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[1], (MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *),PAK_SLOT_RESOURCE_691));
#else
#line 91
 g_pakProfileScreenState->players[player].nodes[1]=(MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget,PAK_SLOT_RESOURCE_691);
#endif
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[2], (MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *),PAK_SLOT_RESOURCE_688));
#else
#line 92
 g_pakProfileScreenState->players[player].nodes[2]=(MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget,PAK_SLOT_RESOURCE_688);
#endif
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[3], (MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].menuWidget, void *),PAK_SLOT_RESOURCE_692));
#else
#line 93
 g_pakProfileScreenState->players[player].nodes[3]=(MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].menuWidget,PAK_SLOT_RESOURCE_692);
#endif
 for(i=0;i<4;i++) {
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].used[i]=2;
#else
#line 95
  g_pakProfileScreenState->players[player].used[i]=2;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], MenuWidget *)->alpha=255;
#else
#line 96
  g_pakProfileScreenState->players[player].nodes[i]->alpha=255;
#endif
#if __SIZEOF_POINTER__ > 4
  label=(MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], void *),PAK_SLOT_RESOURCE_689);
#else
#line 97
  label=(MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].nodes[i],PAK_SLOT_RESOURCE_689);
#endif
#if __SIZEOF_POINTER__ > 4
  Widget_SetWidgetFlag100(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], MenuWidget *),0);
#else
#line 98
  Widget_SetWidgetFlag100(g_pakProfileScreenState->players[player].nodes[i],0);
#endif
#if __SIZEOF_POINTER__ > 4
  value=(MenuWidget *)Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], void *),PAK_SLOT_RESOURCE_690);
#else
#line 99
  value=(MenuWidget *)Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].nodes[i],PAK_SLOT_RESOURCE_690);
#endif
#if __SIZEOF_POINTER__ > 4
  if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].records[i].player!=-1) {
#else
#line 100
  if(g_pakProfileScreenState->players[player].records[i].player!=-1) {
#endif
#if __SIZEOF_POINTER__ > 4
   GUEST_SET(value->text, GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].records[i].name);
#else
#line 101
   value->text=g_pakProfileScreenState->players[player].records[i].name;
#endif
#line 102
#if __SIZEOF_POINTER__ > 4
   GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].used[i]=1;
#else
#line 102
   g_pakProfileScreenState->players[player].used[i]=1;
#endif
#if __SIZEOF_POINTER__ > 4
   if(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase==1) {
#else
#line 103
   if(g_pakProfileScreenState->phase==1) {
#endif
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], void *),PAK_SLOT_RESOURCE_689),0);
#else
#line 104
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].nodes[i],PAK_SLOT_RESOURCE_689),0);
#endif
#if __SIZEOF_POINTER__ > 4
    if(Frontend_FindProfileOwner(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].profile,GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].records[i].owner)!=-1) {
#else
#line 105
    if(Frontend_FindProfileOwner(g_pakProfileScreenState->players[player].profile,g_pakProfileScreenState->players[player].records[i].owner)!=-1) {
#endif
#if __SIZEOF_POINTER__ > 4
     GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].used[i]=0;
#else
#line 106
     g_pakProfileScreenState->players[player].used[i]=0;
#endif
#if __SIZEOF_POINTER__ > 4
     Widget_SetWidgetFlag100(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], MenuWidget *),1);
#else
#line 107
     Widget_SetWidgetFlag100(g_pakProfileScreenState->players[player].nodes[i],1);
#endif
#if __SIZEOF_POINTER__ > 4
     Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].nodes[i], void *),PAK_SLOT_RESOURCE_689),1);
#else
#line 108
     Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_pakProfileScreenState->players[player].nodes[i],PAK_SLOT_RESOURCE_689),1);
#endif
    }
   }
#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_EU)
  } else {GUEST_SET(value->text, (g_slotSelectionTextReferenceShared7)[g_languageIndex]);Widget_SetWidgetFlag08((SlotSelectionWidget *)label,0);}
#elif defined(VERSION_EU_X)
  } else {GUEST_SET(value->text, (g_slotSelectionTextReferenceShared6)[g_languageIndex]);Widget_SetWidgetFlag08((SlotSelectionWidget *)label,0);}
#else
  } else {GUEST_SET(value->text, GUEST_GET(g_slotSelectionTextReferenceShared1[0], void *));Widget_SetWidgetFlag08((SlotSelectionWidget *)label,0);}
#endif
#else
#line 111
#if defined(VERSION_EU)
  } else {value->text=((g_slotSelectionTextReferenceShared7)[g_languageIndex]);Widget_SetWidgetFlag08((SlotSelectionWidget *)label,0);}
#elif defined(VERSION_EU_X)
  } else {value->text=((g_slotSelectionTextReferenceShared6)[g_languageIndex]);Widget_SetWidgetFlag08((SlotSelectionWidget *)label,0);}
#else
  } else {value->text=(g_slotSelectionTextReferenceShared1[0]);Widget_SetWidgetFlag08((SlotSelectionWidget *)label,0);}
#endif
#endif
#line 118
 }
#if __SIZEOF_POINTER__ > 4
 label=SmpOverlay_GetSlotValue(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->list, void *),player);
#else
#line 119
 label=SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->root, void *),player);
#endif
#if __SIZEOF_POINTER__ > 4
 while(Widget_ListHasFlag100(label))label=GUEST_GET(label->next, MenuWidget *);
#else
#line 120
 while(Widget_ListHasFlag100(label))label=label->next;
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
 SmpOverlay_ShowSlotNode(GUEST_PTR(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->root, sm_dlmultiuser *),player,label);
#else
#line 121
 SmpOverlay_ShowSlotNode(GUEST_PTR(g_pakProfileScreenState->root, void *),player,label);
#endif
#line 122
}
