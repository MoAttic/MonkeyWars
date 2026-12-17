#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "COMMON/ANIMATION.H"
#include "include_asm.h"
#include "MENU/CHARACTER_SELECTION_IDS.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SCREEN.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

struct MenuResourceWidget;
extern struct MenuResourceWidget *SmpFlicker_CreateFlickerWidget(s32, s32);

/* 8041F1FC.CPP */
#if defined(VERSION_US_REV1)
s32 CCharacterSelection_OpenCharacterSelectionScreen(s32 screen)
{
  CVector3 scale;
  s32 j;
  s32 i;
  s32 model;
  s32 row;
  SlotSelectionPlayerConfig *config;
  SlotSelectionWidget *item;
  s32 rest;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(g_characterSelectionMenu, Cache_AllocateMemory(4952));
#else
#line 29
  g_characterSelectionMenu = Cache_AllocateMemory(4952);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, GUEST_PTR(screen, void *));
#else
#line 30
  g_characterSelectionMenu->screen = (void *) screen;
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay, SmpOverlay_CreateOverlayNode(GUEST_PTR(screen, MenuOverlayOwnerView *), 4));
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, MenuMultiUserOwnerView *), 0, 122);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, MenuMultiUserOwnerView *), 1, 122);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, MenuMultiUserOwnerView *), 2, 122);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, MenuMultiUserOwnerView *), 3, 122);
#else
#line 31
  g_characterSelectionMenu->slotOverlay = SmpOverlay_CreateOverlayNode(GUEST_PTR(screen, void *), 4);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, void *), 0, 122);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, void *), 1, 122);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, void *), 2, 122);
  SmpOverlay_ShowSlotById(GUEST_PTR(screen, void *), 3, 122);
#endif
#line 36
  Random_SetSelectedStage(0, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock = 0;
#else
#line 37
  g_characterSelectionMenu->clock = 0;
#endif
  scale.x = 1.0f;
  scale.y = 1.0f;
  scale.z = 1.0f;
  for (i = 0; i < 4; i++)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].slotOverlay = 0;
#else
#line 43
    g_characterSelectionMenu->players[i].slotOverlay = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#else
#line 44
    g_characterSelectionMenu->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight, 0);
#else
#line 45
    g_characterSelectionMenu->players[i].highlight = 0;
#endif
#line 46
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState = 0;
#else
#line 46
    g_characterSelectionMenu->players[i].selectionState = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].choice = 0;
#else
#line 47
    g_characterSelectionMenu->players[i].choice = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft = 0;
#else
#line 48
    g_characterSelectionMenu->players[i].tintFramesLeft = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 49
    model = Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[i].kind);
#endif
#if __SIZEOF_POINTER__ > 4
    row = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 50
    row = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[i].kind);
#endif
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
#if __SIZEOF_POINTER__ > 4
    Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#else
#line 54
    Preview_InitModelPreview(g_characterSelectionMenu->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#endif
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[i].title)->alpha = 110;
#else
#line 55
    Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#endif
#line 56
    for (j = 0; j < 3; j++)
    {
#if __SIZEOF_POINTER__ > 4
      Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#else
#line 58
      Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, void *), g_characterSelectionMenuEntries[i].options[j].id), 1);
#else
#line 59
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#endif
#line 60
    }

  }

#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 1;
#else
#line 64
  g_characterSelectionMenu->phase = 1;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 65
  g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, Node_FindWidgetByResourceId(GUEST_PTR(screen, void *), 172));
#else
#line 66
  g_characterSelectionMenu->header = Node_FindWidgetByResourceId((void *) screen, 172);
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, SlotSelectionWidget *)->x -= GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, SlotSelectionWidget *)->w;
#else
#line 67
  g_characterSelectionMenu->header->x -= g_characterSelectionMenu->header->w;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, SlotSelectionWidget *)->w / 4;
#else
#line 68
  g_characterSelectionMenu->headerStep = g_characterSelectionMenu->header->w / 4;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, SlotSelectionWidget *)->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep * 4);
#else
#line 69
  rest = g_characterSelectionMenu->header->w - (g_characterSelectionMenu->headerStep * 4);
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, struct MenuWidget *)->x += rest;
#else
#line 70
  g_characterSelectionMenu->header->x += rest;
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, Node_FindWidgetByResourceId(GUEST_PTR(screen, void *), 147));
#else
#line 71
  g_characterSelectionMenu->footer = Node_FindWidgetByResourceId((void *) screen, 147);
#endif
#line 72
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, struct MenuWidget *)->x += GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, SlotSelectionWidget *)->w;
#else
#line 72
  g_characterSelectionMenu->footer->x += g_characterSelectionMenu->footer->w;
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, SlotSelectionWidget *)->w / 4;
#else
#line 73
  g_characterSelectionMenu->footerStep = g_characterSelectionMenu->footer->w / 4;
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, SlotSelectionWidget *)->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep * 4);
#else
#line 74
  rest = g_characterSelectionMenu->footer->w - (g_characterSelectionMenu->footerStep * 4);
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, struct MenuWidget *)->x -= rest;
#else
#line 75
  g_characterSelectionMenu->footer->x -= rest;
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
  Node_FindWidgetByResourceId(GUEST_PTR(screen, void *), 118)->alpha = 110;
  Node_FindWidgetByResourceId(GUEST_PTR(screen, void *), 121)->alpha = 25;
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt, SmpFlicker_CreateFlickerWidget(116, 0xFF));
  item = Node_FindWidgetByResourceId(GUEST_PTR(screen, void *), 116);
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem, item);
  Widget_SetWidgetFlag08(item, 0);
  GUEST_SET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, Node_FindWidgetByResourceId(GUEST_PTR(screen, void *), 123));
#else
#line 76
  Node_FindWidgetByResourceId((void *) screen, 118)->alpha = 110;
  Node_FindWidgetByResourceId((void *) screen, 121)->alpha = 25;
  g_characterSelectionMenu->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
  item = Node_FindWidgetByResourceId((void *) screen, 116);
  g_characterSelectionMenu->promptItem = item;
  Widget_SetWidgetFlag08(item, 0);
  g_characterSelectionMenu->pulse = Node_FindWidgetByResourceId((void *) screen, 123);
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
  Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, SlotSelectionWidget *), 0);
#else
#line 83
  Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 0);
#endif
#line 84
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, struct MenuMarker *)->alpha = 0;
#else
#line 84
  g_characterSelectionMenu->pulse->alpha = 0;
#endif
#line 85
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulseStep = 50;
#else
#line 85
  g_characterSelectionMenu->pulseStep = 50;
#endif
  Menu_RefreshCharacterUnlocks();
  config = g_playerSettings;
  for (i = 0; i < 4; i++)
  {
    if (config[i].active == 1)
    {
      Menu_ShowPlayerCharacterSelection(i);
    }
  }

  Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result = -1;
#else
#line 97
  g_characterSelectionMenu->result = -1;
#endif
  return 0;
}
#endif

#if defined(VERSION_US)
extern float g_characterPreviewInitialScale;
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "COMMON/ANIMATION.H"

s32 Character_CreateSelectionMenuUs(void *screen)
{
  CVector3 scale;
  s32 j;
  s32 i;
  s32 model;
  s32 row;
  SlotSelectionPlayerConfig *config;
  SlotSelectionWidget *item;
  s32 rest;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(g_characterSelectionMenu, Cache_AllocateMemory(4952));
#else
#line 122
  g_characterSelectionMenu = Cache_AllocateMemory(4952);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen = screen;
#else
#line 123
  g_characterSelectionMenu->screen = screen;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#else
#line 124
  g_characterSelectionMenu->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#endif
  SmpOverlay_ShowSlotById((s32) screen, 0, 122);
  SmpOverlay_ShowSlotById((s32) screen, 1, 122);
  SmpOverlay_ShowSlotById((s32) screen, 2, 122);
  SmpOverlay_ShowSlotById((s32) screen, 3, 122);
  Random_SetSelectedStage(0, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock = 0;
#else
#line 130
  g_characterSelectionMenu->clock = 0;
#endif
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].slotOverlay = 0;
#else
#line 136
    g_characterSelectionMenu->players[i].slotOverlay = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#else
#line 137
    g_characterSelectionMenu->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight = 0;
#else
#line 138
    g_characterSelectionMenu->players[i].highlight = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState = 0;
#else
#line 139
    g_characterSelectionMenu->players[i].selectionState = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].choice = 0;
#else
#line 140
    g_characterSelectionMenu->players[i].choice = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft = 0;
#else
#line 141
    g_characterSelectionMenu->players[i].tintFramesLeft = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 142
    model = Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[i].kind);
#endif
#if __SIZEOF_POINTER__ > 4
    row = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 143
    row = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[i].kind);
#endif
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
#if __SIZEOF_POINTER__ > 4
    Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#else
#line 147
    Preview_InitModelPreview(g_characterSelectionMenu->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#endif
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#else
#line 148
    Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#endif
    for (j = 0; j < 3; j++)
    {
#if __SIZEOF_POINTER__ > 4
      Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#else
#line 151
      Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#endif
#if __SIZEOF_POINTER__ > 4
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#else
#line 152
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#endif
    }

  }

#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 1;
#else
#line 157
  g_characterSelectionMenu->phase = 1;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 158
  g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header = Node_FindWidgetByResourceId(screen, 172);
#else
#line 159
  g_characterSelectionMenu->header = Node_FindWidgetByResourceId(screen, 172);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x -= GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w;
#else
#line 160
  g_characterSelectionMenu->header->x -= g_characterSelectionMenu->header->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w / 4;
#else
#line 161
  g_characterSelectionMenu->headerStep = g_characterSelectionMenu->header->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep * 4);
#else
#line 162
  rest = g_characterSelectionMenu->header->w - (g_characterSelectionMenu->headerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x += rest;
#else
#line 163
  g_characterSelectionMenu->header->x += rest;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer = Node_FindWidgetByResourceId(screen, 147);
#else
#line 164
  g_characterSelectionMenu->footer = Node_FindWidgetByResourceId(screen, 147);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x += GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w;
#else
#line 165
  g_characterSelectionMenu->footer->x += g_characterSelectionMenu->footer->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w / 4;
#else
#line 166
  g_characterSelectionMenu->footerStep = g_characterSelectionMenu->footer->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep * 4);
#else
#line 167
  rest = g_characterSelectionMenu->footer->w - (g_characterSelectionMenu->footerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x -= rest;
#else
#line 168
  g_characterSelectionMenu->footer->x -= rest;
#endif
  Node_FindWidgetByResourceId(screen, 118)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 121)->alpha = 25;
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
#else
#line 171
  g_characterSelectionMenu->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
#endif
  item = Node_FindWidgetByResourceId(screen, 116);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem = item;
#else
#line 173
  g_characterSelectionMenu->promptItem = item;
#endif
  Widget_SetWidgetFlag08(item, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse = Node_FindWidgetByResourceId(screen, 123);
#else
#line 175
  g_characterSelectionMenu->pulse = Node_FindWidgetByResourceId(screen, 123);
#endif
#if __SIZEOF_POINTER__ > 4
  Widget_SetWidgetFlag08(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, 0);
#else
#line 176
  Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 0);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse->alpha = 0;
#else
#line 177
  g_characterSelectionMenu->pulse->alpha = 0;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulseStep = 50;
#else
#line 178
  g_characterSelectionMenu->pulseStep = 50;
#endif
  Menu_RefreshCharacterUnlocks();
  config = g_playerSettings;
  for (i = 0; i < 4; i++)
  {
    if (config[i].active == 1)
    {
      Menu_ShowPlayerCharacterSelection(i);
    }
  }

  Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result = -1;
#else
#line 190
  g_characterSelectionMenu->result = -1;
#endif
  return 0;
}
#endif

#if defined(VERSION_EU)
extern float g_characterPreviewInitialScale;
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "COMMON/ANIMATION.H"

s32 Character_CreateSelectionMenuEuropean(void *screen)
{
  CVector3 scale;
  s32 j;
  s32 i;
  s32 model;
  s32 row;
  SlotSelectionPlayerConfig *config;
  SlotSelectionWidget *item;
  s32 rest;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(g_characterSelectionMenu, Cache_AllocateMemory(4952));
#else
#line 215
  g_characterSelectionMenu = Cache_AllocateMemory(4952);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen = screen;
#else
#line 216
  g_characterSelectionMenu->screen = screen;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#else
#line 217
  g_characterSelectionMenu->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#endif
  SmpOverlay_ShowSlotById((s32) screen, 0, 122);
  SmpOverlay_ShowSlotById((s32) screen, 1, 122);
  SmpOverlay_ShowSlotById((s32) screen, 2, 122);
  SmpOverlay_ShowSlotById((s32) screen, 3, 122);
  Random_SetSelectedStage(0, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock = 0;
#else
#line 223
  g_characterSelectionMenu->clock = 0;
#endif
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].slotOverlay = 0;
#else
#line 229
    g_characterSelectionMenu->players[i].slotOverlay = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#else
#line 230
    g_characterSelectionMenu->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight = 0;
#else
#line 231
    g_characterSelectionMenu->players[i].highlight = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState = 0;
#else
#line 232
    g_characterSelectionMenu->players[i].selectionState = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].choice = 0;
#else
#line 233
    g_characterSelectionMenu->players[i].choice = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft = 0;
#else
#line 234
    g_characterSelectionMenu->players[i].tintFramesLeft = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 235
    model = Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[i].kind);
#endif
#if __SIZEOF_POINTER__ > 4
    row = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 236
    row = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[i].kind);
#endif
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
#if __SIZEOF_POINTER__ > 4
    Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#else
#line 240
    Preview_InitModelPreview(g_characterSelectionMenu->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#endif
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#else
#line 241
    Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#endif
    for (j = 0; j < 3; j++)
    {
#if __SIZEOF_POINTER__ > 4
      Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#else
#line 244
      Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#endif
#if __SIZEOF_POINTER__ > 4
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#else
#line 245
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#endif
    }

  }

#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 1;
#else
#line 250
  g_characterSelectionMenu->phase = 1;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 251
  g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header = Node_FindWidgetByResourceId(screen, 172);
#else
#line 252
  g_characterSelectionMenu->header = Node_FindWidgetByResourceId(screen, 172);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x -= GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w;
#else
#line 253
  g_characterSelectionMenu->header->x -= g_characterSelectionMenu->header->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w / 4;
#else
#line 254
  g_characterSelectionMenu->headerStep = g_characterSelectionMenu->header->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep * 4);
#else
#line 255
  rest = g_characterSelectionMenu->header->w - (g_characterSelectionMenu->headerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x += rest;
#else
#line 256
  g_characterSelectionMenu->header->x += rest;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer = Node_FindWidgetByResourceId(screen, 147);
#else
#line 257
  g_characterSelectionMenu->footer = Node_FindWidgetByResourceId(screen, 147);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x += GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w;
#else
#line 258
  g_characterSelectionMenu->footer->x += g_characterSelectionMenu->footer->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w / 4;
#else
#line 259
  g_characterSelectionMenu->footerStep = g_characterSelectionMenu->footer->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep * 4);
#else
#line 260
  rest = g_characterSelectionMenu->footer->w - (g_characterSelectionMenu->footerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x -= rest;
#else
#line 261
  g_characterSelectionMenu->footer->x -= rest;
#endif
  Node_FindWidgetByResourceId(screen, 118)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 121)->alpha = 25;
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
#else
#line 264
  g_characterSelectionMenu->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
#endif
  item = Node_FindWidgetByResourceId(screen, 116);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem = item;
#else
#line 266
  g_characterSelectionMenu->promptItem = item;
#endif
  Widget_SetWidgetFlag08(item, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse = Node_FindWidgetByResourceId(screen, 123);
#else
#line 268
  g_characterSelectionMenu->pulse = Node_FindWidgetByResourceId(screen, 123);
#endif
#if __SIZEOF_POINTER__ > 4
  Widget_SetWidgetFlag08(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, 0);
#else
#line 269
  Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 0);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse->alpha = 0;
#else
#line 270
  g_characterSelectionMenu->pulse->alpha = 0;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulseStep = 50;
#else
#line 271
  g_characterSelectionMenu->pulseStep = 50;
#endif
  Menu_RefreshCharacterUnlocks();
  config = g_playerSettings;
  for (i = 0; i < 4; i++)
  {
    if (config[i].active == 1)
    {
      Menu_ShowPlayerCharacterSelection(i);
    }
  }

  Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result = -1;
#else
#line 283
  g_characterSelectionMenu->result = -1;
#endif
  return 0;
}
#endif

#if defined(VERSION_EU_X)
extern float g_characterPreviewInitialScale;
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "COMMON/ANIMATION.H"

s32 Character_CreateSelectionMenuEuropeanX(void *screen)
{
  CVector3 scale;
  s32 j;
  s32 i;
  s32 model;
  s32 row;
  SlotSelectionPlayerConfig *config;
  SlotSelectionWidget *item;
  s32 rest;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(g_characterSelectionMenu, Cache_AllocateMemory(4952));
#else
#line 308
  g_characterSelectionMenu = Cache_AllocateMemory(4952);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen = screen;
#else
#line 309
  g_characterSelectionMenu->screen = screen;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#else
#line 310
  g_characterSelectionMenu->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#endif
  SmpOverlay_ShowSlotById((s32) screen, 0, 126);
  SmpOverlay_ShowSlotById((s32) screen, 1, 126);
  SmpOverlay_ShowSlotById((s32) screen, 2, 126);
  SmpOverlay_ShowSlotById((s32) screen, 3, 126);
  Random_SetSelectedStage(0, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock = 0;
#else
#line 316
  g_characterSelectionMenu->clock = 0;
#endif
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].slotOverlay = 0;
#else
#line 322
    g_characterSelectionMenu->players[i].slotOverlay = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#else
#line 323
    g_characterSelectionMenu->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight = 0;
#else
#line 324
    g_characterSelectionMenu->players[i].highlight = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState = 0;
#else
#line 325
    g_characterSelectionMenu->players[i].selectionState = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].choice = 0;
#else
#line 326
    g_characterSelectionMenu->players[i].choice = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft = 0;
#else
#line 327
    g_characterSelectionMenu->players[i].tintFramesLeft = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 328
    model = Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[i].kind);
#endif
#if __SIZEOF_POINTER__ > 4
    row = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 329
    row = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[i].kind);
#endif
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
#if __SIZEOF_POINTER__ > 4
    Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#else
#line 333
    Preview_InitModelPreview(g_characterSelectionMenu->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#endif
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#else
#line 334
    Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#endif
    for (j = 0; j < 3; j++)
    {
#if __SIZEOF_POINTER__ > 4
      Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#else
#line 337
      Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#endif
#if __SIZEOF_POINTER__ > 4
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#else
#line 338
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#endif
    }

  }

#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 1;
#else
#line 343
  g_characterSelectionMenu->phase = 1;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 344
  g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header = Node_FindWidgetByResourceId(screen, 176);
#else
#line 345
  g_characterSelectionMenu->header = Node_FindWidgetByResourceId(screen, 176);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x -= GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w;
#else
#line 346
  g_characterSelectionMenu->header->x -= g_characterSelectionMenu->header->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w / 4;
#else
#line 347
  g_characterSelectionMenu->headerStep = g_characterSelectionMenu->header->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep * 4);
#else
#line 348
  rest = g_characterSelectionMenu->header->w - (g_characterSelectionMenu->headerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x += rest;
#else
#line 349
  g_characterSelectionMenu->header->x += rest;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer = Node_FindWidgetByResourceId(screen, 151);
#else
#line 350
  g_characterSelectionMenu->footer = Node_FindWidgetByResourceId(screen, 151);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x += GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w;
#else
#line 351
  g_characterSelectionMenu->footer->x += g_characterSelectionMenu->footer->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w / 4;
#else
#line 352
  g_characterSelectionMenu->footerStep = g_characterSelectionMenu->footer->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep * 4);
#else
#line 353
  rest = g_characterSelectionMenu->footer->w - (g_characterSelectionMenu->footerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x -= rest;
#else
#line 354
  g_characterSelectionMenu->footer->x -= rest;
#endif
  Node_FindWidgetByResourceId(screen, 122)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 125)->alpha = 25;
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt = SmpFlicker_CreateFlickerWidget(120, 0xFF);
#else
#line 357
  g_characterSelectionMenu->prompt = SmpFlicker_CreateFlickerWidget(120, 0xFF);
#endif
  item = Node_FindWidgetByResourceId(screen, 120);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem = item;
#else
#line 359
  g_characterSelectionMenu->promptItem = item;
#endif
  Widget_SetWidgetFlag08(item, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse = Node_FindWidgetByResourceId(screen, 0x7f);
#else
#line 361
  g_characterSelectionMenu->pulse = Node_FindWidgetByResourceId(screen, 0x7f);
#endif
#if __SIZEOF_POINTER__ > 4
  Widget_SetWidgetFlag08(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, 0);
#else
#line 362
  Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 0);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse->alpha = 0;
#else
#line 363
  g_characterSelectionMenu->pulse->alpha = 0;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulseStep = 50;
#else
#line 364
  g_characterSelectionMenu->pulseStep = 50;
#endif
  Menu_RefreshCharacterUnlocks();
  config = g_playerSettings;
  for (i = 0; i < 4; i++)
  {
    if (config[i].active == 1)
    {
      Menu_ShowPlayerCharacterSelection(i);
    }
  }

  Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result = -1;
#else
#line 376
  g_characterSelectionMenu->result = -1;
#endif
  return 0;
}
#endif

#if defined(VERSION_DE)
extern float g_characterPreviewInitialScale;
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "COMMON/ANIMATION.H"

s32 Character_CreateSelectionMenuGerman(void *screen)
{
  CVector3 scale;
  s32 j;
  s32 i;
  s32 model;
  s32 row;
  SlotSelectionPlayerConfig *config;
  SlotSelectionWidget *item;
  s32 rest;
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(g_characterSelectionMenu, Cache_AllocateMemory(4952));
#else
#line 401
  g_characterSelectionMenu = Cache_AllocateMemory(4952);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen = screen;
#else
#line 402
  g_characterSelectionMenu->screen = screen;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#else
#line 403
  g_characterSelectionMenu->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
#endif
  SmpOverlay_ShowSlotById((s32) screen, 0, 120);
  SmpOverlay_ShowSlotById((s32) screen, 1, 120);
  SmpOverlay_ShowSlotById((s32) screen, 2, 120);
  SmpOverlay_ShowSlotById((s32) screen, 3, 120);
  Random_SetSelectedStage(0, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock = 0;
#else
#line 409
  g_characterSelectionMenu->clock = 0;
#endif
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].slotOverlay = 0;
#else
#line 415
    g_characterSelectionMenu->players[i].slotOverlay = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#else
#line 416
    g_characterSelectionMenu->players[i].kind = g_characterSelectionMenuEntries[i].kind;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight = 0;
#else
#line 417
    g_characterSelectionMenu->players[i].highlight = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState = 0;
#else
#line 418
    g_characterSelectionMenu->players[i].selectionState = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].choice = 0;
#else
#line 419
    g_characterSelectionMenu->players[i].choice = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].tintFramesLeft = 0;
#else
#line 420
    g_characterSelectionMenu->players[i].tintFramesLeft = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Key_GetCharacterPreviewModel(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 421
    model = Key_GetCharacterPreviewModel(g_characterSelectionMenu->players[i].kind);
#endif
#if __SIZEOF_POINTER__ > 4
    row = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 422
    row = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[i].kind);
#endif
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
#if __SIZEOF_POINTER__ > 4
    Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#else
#line 426
    Preview_InitModelPreview(g_characterSelectionMenu->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
#endif
#if __SIZEOF_POINTER__ > 4
    Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#else
#line 427
    Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
#endif
    for (j = 0; j < 3; j++)
    {
#if __SIZEOF_POINTER__ > 4
      Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#else
#line 430
      Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#endif
#if __SIZEOF_POINTER__ > 4
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#else
#line 431
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_characterSelectionMenu->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
#endif
    }

  }

#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 1;
#else
#line 436
  g_characterSelectionMenu->phase = 1;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 437
  g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header = Node_FindWidgetByResourceId(screen, 170);
#else
#line 438
  g_characterSelectionMenu->header = Node_FindWidgetByResourceId(screen, 170);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x -= GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w;
#else
#line 439
  g_characterSelectionMenu->header->x -= g_characterSelectionMenu->header->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w / 4;
#else
#line 440
  g_characterSelectionMenu->headerStep = g_characterSelectionMenu->header->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep * 4);
#else
#line 441
  rest = g_characterSelectionMenu->header->w - (g_characterSelectionMenu->headerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header->x += rest;
#else
#line 442
  g_characterSelectionMenu->header->x += rest;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer = Node_FindWidgetByResourceId(screen, 145);
#else
#line 443
  g_characterSelectionMenu->footer = Node_FindWidgetByResourceId(screen, 145);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x += GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w;
#else
#line 444
  g_characterSelectionMenu->footer->x += g_characterSelectionMenu->footer->w;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w / 4;
#else
#line 445
  g_characterSelectionMenu->footerStep = g_characterSelectionMenu->footer->w / 4;
#endif
#if __SIZEOF_POINTER__ > 4
  rest = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->w - (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep * 4);
#else
#line 446
  rest = g_characterSelectionMenu->footer->w - (g_characterSelectionMenu->footerStep * 4);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer->x -= rest;
#else
#line 447
  g_characterSelectionMenu->footer->x -= rest;
#endif
  Node_FindWidgetByResourceId(screen, 116)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 119)->alpha = 25;
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt = SmpFlicker_CreateFlickerWidget(114, 0xFF);
#else
#line 450
  g_characterSelectionMenu->prompt = SmpFlicker_CreateFlickerWidget(114, 0xFF);
#endif
  item = Node_FindWidgetByResourceId(screen, 114);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem = item;
#else
#line 452
  g_characterSelectionMenu->promptItem = item;
#endif
  Widget_SetWidgetFlag08(item, 0);
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse = Node_FindWidgetByResourceId(screen, 121);
#else
#line 454
  g_characterSelectionMenu->pulse = Node_FindWidgetByResourceId(screen, 121);
#endif
#if __SIZEOF_POINTER__ > 4
  Widget_SetWidgetFlag08(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, 0);
#else
#line 455
  Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 0);
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse->alpha = 0;
#else
#line 456
  g_characterSelectionMenu->pulse->alpha = 0;
#endif
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulseStep = 50;
#else
#line 457
  g_characterSelectionMenu->pulseStep = 50;
#endif
  Menu_RefreshCharacterUnlocks();
  config = g_playerSettings;
  for (i = 0; i < 4; i++)
  {
    if (config[i].active == 1)
    {
      Menu_ShowPlayerCharacterSelection(i);
    }
  }

  Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
  GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result = -1;
#else
#line 469
  g_characterSelectionMenu->result = -1;
#endif
  return 0;
}
#endif

/* 8041F1FC_2.CPP */
extern s32 Widget_ListHasFlag100(struct WidgetNode *);
extern struct WidgetNode *SmpOverlay_GetSlotValue(struct SmpOverlaySlotsView *, s32);

/* Advances the selection panels, cursor highlight and character previews. */
s32 Character_UpdateCharacterPreview(s32 unusedFirst,s32 unusedSecond,s32 elapsedTicks) {
    CVector3 scale;
    f32 highlightAlpha;
    s16 resource;
    s32 previewModelOffset;
    s32 phase;
    s32 enterTicksRemaining;
    s32 exitTicksRemaining;
    s32 fadeTicksRemaining;
    s32 entryIndex;
    s32 i;
    s32 empty_slot;
    MenuWidget *highlight;
    MenuWidget *highlightWidget;
    MenuWidget *headerWidget;
    MenuWidget *footerWidget;
    MenuWidget *pulse;
    MenuWidget *header;
    MenuWidget *footer;
    struct WidgetNode *widgetNode;

#if __SIZEOF_POINTER__ > 4
    phase = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase;
#else
#line 500
    phase = g_characterSelectionMenu->phase;
#endif
    switch (phase) {
    case 1:
#if __SIZEOF_POINTER__ > 4
        header = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, MenuWidget *);
#else
#line 503
        header = g_characterSelectionMenu->header;
#endif
#line 504
#if __SIZEOF_POINTER__ > 4
        header->x = (u16) (header->x + (u16)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep);
#else
#line 504
        header->x = (u16) (header->x + (u16)g_characterSelectionMenu->headerStep);
#endif
#if __SIZEOF_POINTER__ > 4
        footer = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, MenuWidget *);
#else
#line 505
        footer = g_characterSelectionMenu->footer;
#endif
#line 506
#if __SIZEOF_POINTER__ > 4
        footer->x = (u16) (footer->x - (u16)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep);
#else
#line 506
        footer->x = (u16) (footer->x - (u16)g_characterSelectionMenu->footerStep);
#endif
#if __SIZEOF_POINTER__ > 4
        enterTicksRemaining = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer - 1;
#else
#line 507
        enterTicksRemaining = g_characterSelectionMenu->timer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = enterTicksRemaining;
#else
#line 508
        g_characterSelectionMenu->timer = enterTicksRemaining;
#endif
        if (enterTicksRemaining <= 0) {
            SoundElement_PlayFlatSound(3705);
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem, SlotSelectionWidget *), 1);
#else
#line 511
            Widget_SetWidgetFlag08(g_characterSelectionMenu->promptItem, 1);
#endif
#line 512
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_StartFlicker(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt, void *), 4);
#else
#line 512
            SmpFlicker_StartFlicker(g_characterSelectionMenu->prompt, 4);
#endif
#line 513
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 4;
#else
#line 513
            g_characterSelectionMenu->phase = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 514
            g_characterSelectionMenu->timer = 4;
#endif
        }
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        headerWidget = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->header, MenuWidget *);
#else
#line 518
        headerWidget = g_characterSelectionMenu->header;
#endif
#line 519
#if __SIZEOF_POINTER__ > 4
        headerWidget->x = (u16) (headerWidget->x - (u16)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->headerStep);
#else
#line 519
        headerWidget->x = (u16) (headerWidget->x - (u16)g_characterSelectionMenu->headerStep);
#endif
#if __SIZEOF_POINTER__ > 4
        footerWidget = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footer, MenuWidget *);
#else
#line 520
        footerWidget = g_characterSelectionMenu->footer;
#endif
#line 521
#if __SIZEOF_POINTER__ > 4
        footerWidget->x = (u16) (footerWidget->x + (u16)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->footerStep);
#else
#line 521
        footerWidget->x = (u16) (footerWidget->x + (u16)g_characterSelectionMenu->footerStep);
#endif
#if __SIZEOF_POINTER__ > 4
        exitTicksRemaining = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer - 1;
#else
#line 522
        exitTicksRemaining = g_characterSelectionMenu->timer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = exitTicksRemaining;
#else
#line 523
        g_characterSelectionMenu->timer = exitTicksRemaining;
#endif
        if (exitTicksRemaining <= 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 3;
#else
#line 525
            g_characterSelectionMenu->phase = 3;
#endif
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            SmXlate_SwitchScreen(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->result);
#else
#line 527
            SmXlate_SwitchScreen(g_characterSelectionMenu->result);
#endif
            return 0;
        }
        break;
    case 3:
        Tsmos_ActivateControllerState();
        break;
    case 4:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer - 1 < 0 ? 0 :
#else
#line 535
        g_characterSelectionMenu->timer = g_characterSelectionMenu->timer - 1 < 0 ? 0 :
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer - 1 > GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer ? GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer : GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer - 1;
#else
#line 536
            g_characterSelectionMenu->timer - 1 > g_characterSelectionMenu->timer ? g_characterSelectionMenu->timer : g_characterSelectionMenu->timer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer <= 0) && (SmpFlicker_IsFlickerIdle(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt, struct FlickerActivityView *)) != 0)) {
#else
#line 537
        if ((g_characterSelectionMenu->timer <= 0) && (SmpFlicker_IsFlickerIdle(g_characterSelectionMenu->prompt) != 0)) {
#endif
#line 538
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_RestoreFlickerValue(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->prompt, struct FlickerRestoreView *));
#else
#line 538
            SmpFlicker_RestoreFlickerValue(g_characterSelectionMenu->prompt);
#endif
#line 539
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 6;
#else
#line 539
            g_characterSelectionMenu->phase = 6;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 540
            g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, SlotSelectionWidget *), 1);
#else
#line 541
            Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 1);
#endif
#line 542
        }
        break;
    case 5:
        SoundElement_PlayFlatSound(3704);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 2;
#else
#line 546
        g_characterSelectionMenu->phase = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = 4;
#else
#line 547
        g_characterSelectionMenu->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->promptItem, SlotSelectionWidget *), 0);
#else
#line 548
        Widget_SetWidgetFlag08(g_characterSelectionMenu->promptItem, 0);
#endif
#line 549
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, SlotSelectionWidget *), 0);
#else
#line 549
        Widget_SetWidgetFlag08(g_characterSelectionMenu->pulse, 0);
#endif
#line 550
        break;
    case 7: break;
    case 6:
#if __SIZEOF_POINTER__ > 4
        pulse = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, MenuWidget *);
#else
#line 553
        pulse = g_characterSelectionMenu->pulse;
#endif
#line 554
#if __SIZEOF_POINTER__ > 4
        pulse->alpha = (u8) (pulse->alpha + (u8)GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulseStep);
#else
#line 554
        pulse->alpha = (u8) (pulse->alpha + (u8)g_characterSelectionMenu->pulseStep);
#endif
#if __SIZEOF_POINTER__ > 4
        fadeTicksRemaining = GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer - 1;
#else
#line 555
        fadeTicksRemaining = g_characterSelectionMenu->timer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->timer = fadeTicksRemaining;
#else
#line 556
        g_characterSelectionMenu->timer = fadeTicksRemaining;
#endif
        if (fadeTicksRemaining <= 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->pulse, struct MenuMarker *)->alpha = 200;
#else
#line 558
            g_characterSelectionMenu->pulse->alpha = 200;
#endif
#line 559
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase = 3;
#else
#line 559
            g_characterSelectionMenu->phase = 3;
#endif
        }
        break;
    }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->phase == 3) {
#else
#line 563
        if (g_characterSelectionMenu->phase == 3) {
#endif
            i = 0;
            empty_slot = CHARACTER_EMPTY_SLOT;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock = (s32) (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock + elapsedTicks);
#else
#line 566
            g_characterSelectionMenu->clock = (s32) (g_characterSelectionMenu->clock + elapsedTicks);
#endif
            do {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].selectionState == 1) {
#else
#line 568
                if (g_characterSelectionMenu->players[i].selectionState == 1) {
#endif
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight)!= 0) {
#else
#line 569
                    if (g_characterSelectionMenu->players[i].highlight != 0) {
#endif
#line 570
#if __SIZEOF_POINTER__ > 4
                        highlightAlpha = (Math_Cosf((f32) i + ((f32) GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->clock * 0.0033333334f)) * 70.0f) + 170.0f;
#else
#line 570
                        highlightAlpha = (Math_Cosf((f32) i + ((f32) g_characterSelectionMenu->clock * 0.0033333334f)) * 70.0f) + 170.0f;
#endif
#if __SIZEOF_POINTER__ > 4
                        highlight = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight, MenuWidget *);
#else
#line 571
                        highlight = g_characterSelectionMenu->players[i].highlight;
#endif
#line 572
                        highlight->alpha=(unsigned int)highlightAlpha;
                    }
#if __SIZEOF_POINTER__ > 4
                    widgetNode = SmpOverlay_GetSlotValue(GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->slotOverlay, struct SmpOverlaySlotsView *), i);
#else
#line 574
                    widgetNode = SmpOverlay_GetSlotValue(g_characterSelectionMenu->slotOverlay, i);
#endif
#line 575
#if __SIZEOF_POINTER__ > 4
                    highlightWidget = GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight, MenuWidget *);
#else
#line 575
                    highlightWidget = g_characterSelectionMenu->players[i].highlight;
#endif
#line 576
                    if ((highlightWidget->x != (widgetNode->x - 2)) || (highlightWidget->y != (widgetNode->y - 2))) {
                        SoundElement_PlayFlatSound(3711);
                        if (Widget_ListHasFlag100(widgetNode) == 0) {
                            resource = widgetNode->resource;
                            if (resource != empty_slot) {
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = (s32) resource;
#else
#line 581
                                g_characterSelectionMenu->players[i].kind = (s32) resource;
#endif
                                previewModelOffset = Key_GetCharacterPreviewModel(resource);
#if __SIZEOF_POINTER__ > 4
                                entryIndex = Key_FindCharacterPreviewRow(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind);
#else
#line 583
                                entryIndex = Key_FindCharacterPreviewRow(g_characterSelectionMenu->players[i].kind);
#endif
                                scale.x = g_characterPortraitRecords[entryIndex].scale[i];
                                scale.y = g_characterPortraitRecords[entryIndex].scale[i];
                                scale.z = g_characterPortraitRecords[entryIndex].scale[i];
#if __SIZEOF_POINTER__ > 4
                                Preview_InitModelPreview(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].model, 9, previewModelOffset + 911, 75, 24000, scale, g_characterPortraitRecords[entryIndex].position[i], g_characterPortraitRecords[entryIndex].distance[i], g_characterPortraitRecords[entryIndex].light[i]);
#else
#line 587
                                Preview_InitModelPreview(g_characterSelectionMenu->players[i].model, 9, previewModelOffset + 911, 75, 24000, scale, g_characterPortraitRecords[entryIndex].position[i], g_characterPortraitRecords[entryIndex].distance[i], g_characterPortraitRecords[entryIndex].light[i]);
#endif
                            } else {
                                Menu_RandomizeCharacterPreview(i);
                            }
                        } else {
#if __SIZEOF_POINTER__ > 4
                            GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].kind = -1;
#else
#line 592
                            g_characterSelectionMenu->players[i].kind = -1;
#endif
                        }
                        Menu_RefreshPlayerCharacterVariants(i);
                    } else if (widgetNode->resource == empty_slot) {
                        Menu_RandomizeCharacterPreview(i);
                    }
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight, SlotSelectionWidget *)->x = (s16) ((u16) widgetNode->x - 2);
#else
#line 598
                    g_characterSelectionMenu->players[i].highlight->x = (s16) ((u16) widgetNode->x - 2);
#endif
#line 599
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(GUEST_GET(g_characterSelectionMenu, SelectionScreenState *)->players[i].highlight, SlotSelectionWidget *)->y = (s16) ((u16) widgetNode->y - 2);
#else
#line 599
                    g_characterSelectionMenu->players[i].highlight->y = (s16) ((u16) widgetNode->y - 2);
#endif
#line 600
                }
                i += 1;
            } while (i < 4);
        }
        return 0;
}
