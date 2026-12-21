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
  ((g_characterSelectionMenu) = (Cache_AllocateMemory(4952)));
  ((((SelectionScreenState *)(g_characterSelectionMenu))->screen) = (((void *)(screen))));
#line 31
  ((((SelectionScreenState *)(g_characterSelectionMenu))->slotOverlay) = (SmpOverlay_CreateOverlayNode(((MenuOverlayOwnerView *)(screen)), 4)));
  SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(screen)), 0, 122);
  SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(screen)), 1, 122);
  SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(screen)), 2, 122);
  SmpOverlay_ShowSlotById(((MenuMultiUserOwnerView *)(screen)), 3, 122);
#line 36
  Random_SetSelectedStage(0, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->clock = 0;
  scale.x = 1.0f;
  scale.y = 1.0f;
  scale.z = 1.0f;
  for (i = 0; i < 4; i++)
  {
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].slotOverlay = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = g_characterSelectionMenuEntries[i].kind;
    ((((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight) = (void *)(0));
#line 46
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].choice = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft = 0;
    model = Key_GetCharacterPreviewModel(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    row = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
    Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
    Node_FindWidgetByResourceId(((void *)(((SelectionScreenState *)(g_characterSelectionMenu))->screen)), g_characterSelectionMenuEntries[i].title)->alpha = 110;
#line 56
    for (j = 0; j < 3; j++)
    {
      Node_FindWidgetByResourceId(((void *)(((SelectionScreenState *)(g_characterSelectionMenu))->screen)), g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
#line 59
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((void *)(((SelectionScreenState *)(g_characterSelectionMenu))->screen)), g_characterSelectionMenuEntries[i].options[j].id), 1);
#line 60
    }

  }

  ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 1;
  ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
  ((((SelectionScreenState *)(g_characterSelectionMenu))->header) = (Node_FindWidgetByResourceId(((void *)(screen)), 172)));
#line 67
  ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header))->x -= ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header))->w;
#line 68
  ((SelectionScreenState *)(g_characterSelectionMenu))->headerStep = ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header))->w / 4;
#line 69
  rest = ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header))->w - (((SelectionScreenState *)(g_characterSelectionMenu))->headerStep * 4);
#line 70
  ((struct MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header))->x += rest;
#line 71
  ((((SelectionScreenState *)(g_characterSelectionMenu))->footer) = (Node_FindWidgetByResourceId(((void *)(screen)), 147)));
#line 72
  ((struct MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer))->x += ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer))->w;
#line 73
  ((SelectionScreenState *)(g_characterSelectionMenu))->footerStep = ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer))->w / 4;
#line 74
  rest = ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer))->w - (((SelectionScreenState *)(g_characterSelectionMenu))->footerStep * 4);
#line 75
  ((struct MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer))->x -= rest;
#line 76
  Node_FindWidgetByResourceId(((void *)(screen)), 118)->alpha = 110;
  Node_FindWidgetByResourceId(((void *)(screen)), 121)->alpha = 25;
  ((((SelectionScreenState *)(g_characterSelectionMenu))->prompt) = (SmpFlicker_CreateFlickerWidget(116, 0xFF)));
  item = Node_FindWidgetByResourceId(((void *)(screen)), 116);
  ((((SelectionScreenState *)(g_characterSelectionMenu))->promptItem) = (item));
  Widget_SetWidgetFlag08(item, 0);
  ((((SelectionScreenState *)(g_characterSelectionMenu))->pulse) = (Node_FindWidgetByResourceId(((void *)(screen)), 123)));
#line 83
  Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->pulse)), 0);
#line 84
  ((struct MenuMarker *)(((SelectionScreenState *)(g_characterSelectionMenu))->pulse))->alpha = 0;
#line 85
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulseStep = 50;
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
  ((SelectionScreenState *)(g_characterSelectionMenu))->result = -1;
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
  ((g_characterSelectionMenu) = (Cache_AllocateMemory(4952)));
  ((SelectionScreenState *)(g_characterSelectionMenu))->screen = screen;
  ((SelectionScreenState *)(g_characterSelectionMenu))->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
  SmpOverlay_ShowSlotById((s32) screen, 0, 122);
  SmpOverlay_ShowSlotById((s32) screen, 1, 122);
  SmpOverlay_ShowSlotById((s32) screen, 2, 122);
  SmpOverlay_ShowSlotById((s32) screen, 3, 122);
  Random_SetSelectedStage(0, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->clock = 0;
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].slotOverlay = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = g_characterSelectionMenuEntries[i].kind;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].choice = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft = 0;
    model = Key_GetCharacterPreviewModel(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    row = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
    Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
    Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
    for (j = 0; j < 3; j++)
    {
      Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
    }

  }

  ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 1;
  ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
  ((SelectionScreenState *)(g_characterSelectionMenu))->header = Node_FindWidgetByResourceId(screen, 172);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x -= ((SelectionScreenState *)(g_characterSelectionMenu))->header->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->headerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w - (((SelectionScreenState *)(g_characterSelectionMenu))->headerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x += rest;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer = Node_FindWidgetByResourceId(screen, 147);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x += ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w - (((SelectionScreenState *)(g_characterSelectionMenu))->footerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x -= rest;
  Node_FindWidgetByResourceId(screen, 118)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 121)->alpha = 25;
  ((SelectionScreenState *)(g_characterSelectionMenu))->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
  item = Node_FindWidgetByResourceId(screen, 116);
  ((SelectionScreenState *)(g_characterSelectionMenu))->promptItem = item;
  Widget_SetWidgetFlag08(item, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse = Node_FindWidgetByResourceId(screen, 123);
  Widget_SetWidgetFlag08(((SelectionScreenState *)(g_characterSelectionMenu))->pulse, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse->alpha = 0;
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulseStep = 50;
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
  ((SelectionScreenState *)(g_characterSelectionMenu))->result = -1;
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
  ((g_characterSelectionMenu) = (Cache_AllocateMemory(4952)));
  ((SelectionScreenState *)(g_characterSelectionMenu))->screen = screen;
  ((SelectionScreenState *)(g_characterSelectionMenu))->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
  SmpOverlay_ShowSlotById((s32) screen, 0, 122);
  SmpOverlay_ShowSlotById((s32) screen, 1, 122);
  SmpOverlay_ShowSlotById((s32) screen, 2, 122);
  SmpOverlay_ShowSlotById((s32) screen, 3, 122);
  Random_SetSelectedStage(0, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->clock = 0;
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].slotOverlay = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = g_characterSelectionMenuEntries[i].kind;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].choice = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft = 0;
    model = Key_GetCharacterPreviewModel(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    row = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
    Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
    Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
    for (j = 0; j < 3; j++)
    {
      Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
    }

  }

  ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 1;
  ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
  ((SelectionScreenState *)(g_characterSelectionMenu))->header = Node_FindWidgetByResourceId(screen, 172);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x -= ((SelectionScreenState *)(g_characterSelectionMenu))->header->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->headerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w - (((SelectionScreenState *)(g_characterSelectionMenu))->headerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x += rest;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer = Node_FindWidgetByResourceId(screen, 147);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x += ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w - (((SelectionScreenState *)(g_characterSelectionMenu))->footerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x -= rest;
  Node_FindWidgetByResourceId(screen, 118)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 121)->alpha = 25;
  ((SelectionScreenState *)(g_characterSelectionMenu))->prompt = SmpFlicker_CreateFlickerWidget(116, 0xFF);
  item = Node_FindWidgetByResourceId(screen, 116);
  ((SelectionScreenState *)(g_characterSelectionMenu))->promptItem = item;
  Widget_SetWidgetFlag08(item, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse = Node_FindWidgetByResourceId(screen, 123);
  Widget_SetWidgetFlag08(((SelectionScreenState *)(g_characterSelectionMenu))->pulse, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse->alpha = 0;
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulseStep = 50;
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
  ((SelectionScreenState *)(g_characterSelectionMenu))->result = -1;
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
  ((g_characterSelectionMenu) = (Cache_AllocateMemory(4952)));
  ((SelectionScreenState *)(g_characterSelectionMenu))->screen = screen;
  ((SelectionScreenState *)(g_characterSelectionMenu))->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
  SmpOverlay_ShowSlotById((s32) screen, 0, 126);
  SmpOverlay_ShowSlotById((s32) screen, 1, 126);
  SmpOverlay_ShowSlotById((s32) screen, 2, 126);
  SmpOverlay_ShowSlotById((s32) screen, 3, 126);
  Random_SetSelectedStage(0, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->clock = 0;
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].slotOverlay = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = g_characterSelectionMenuEntries[i].kind;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].choice = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft = 0;
    model = Key_GetCharacterPreviewModel(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    row = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
    Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
    Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
    for (j = 0; j < 3; j++)
    {
      Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
    }

  }

  ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 1;
  ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
  ((SelectionScreenState *)(g_characterSelectionMenu))->header = Node_FindWidgetByResourceId(screen, 176);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x -= ((SelectionScreenState *)(g_characterSelectionMenu))->header->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->headerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w - (((SelectionScreenState *)(g_characterSelectionMenu))->headerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x += rest;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer = Node_FindWidgetByResourceId(screen, 151);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x += ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w - (((SelectionScreenState *)(g_characterSelectionMenu))->footerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x -= rest;
  Node_FindWidgetByResourceId(screen, 122)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 125)->alpha = 25;
  ((SelectionScreenState *)(g_characterSelectionMenu))->prompt = SmpFlicker_CreateFlickerWidget(120, 0xFF);
  item = Node_FindWidgetByResourceId(screen, 120);
  ((SelectionScreenState *)(g_characterSelectionMenu))->promptItem = item;
  Widget_SetWidgetFlag08(item, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse = Node_FindWidgetByResourceId(screen, 0x7f);
  Widget_SetWidgetFlag08(((SelectionScreenState *)(g_characterSelectionMenu))->pulse, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse->alpha = 0;
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulseStep = 50;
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
  ((SelectionScreenState *)(g_characterSelectionMenu))->result = -1;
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
  ((g_characterSelectionMenu) = (Cache_AllocateMemory(4952)));
  ((SelectionScreenState *)(g_characterSelectionMenu))->screen = screen;
  ((SelectionScreenState *)(g_characterSelectionMenu))->slotOverlay = SmpOverlay_CreateOverlayNode((s32) screen, 4);
  SmpOverlay_ShowSlotById((s32) screen, 0, 120);
  SmpOverlay_ShowSlotById((s32) screen, 1, 120);
  SmpOverlay_ShowSlotById((s32) screen, 2, 120);
  SmpOverlay_ShowSlotById((s32) screen, 3, 120);
  Random_SetSelectedStage(0, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->clock = 0;
  scale.x = g_characterPreviewInitialScale;
  scale.y = g_characterPreviewInitialScale;
  scale.z = g_characterPreviewInitialScale;
  for (i = 0; i < 4; i++)
  {
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].slotOverlay = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = g_characterSelectionMenuEntries[i].kind;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].choice = 0;
    ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].tintFramesLeft = 0;
    model = Key_GetCharacterPreviewModel(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    row = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
    scale.x = g_characterPortraitRecords[row].scale[i];
    scale.y = g_characterPortraitRecords[row].scale[i];
    scale.z = g_characterPortraitRecords[row].scale[i];
    Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model, 9, model + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[i], g_characterPortraitRecords[row].distance[i], g_characterPortraitRecords[row].light[i]);
    Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].title)->alpha = 110;
    for (j = 0; j < 3; j++)
    {
      Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].cells[j].id)->alpha = 80;
      Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(((SelectionScreenState *)(g_characterSelectionMenu))->screen, g_characterSelectionMenuEntries[i].options[j].id), 1);
    }

  }

  ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 1;
  ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
  ((SelectionScreenState *)(g_characterSelectionMenu))->header = Node_FindWidgetByResourceId(screen, 170);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x -= ((SelectionScreenState *)(g_characterSelectionMenu))->header->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->headerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->header->w - (((SelectionScreenState *)(g_characterSelectionMenu))->headerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->header->x += rest;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer = Node_FindWidgetByResourceId(screen, 145);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x += ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w;
  ((SelectionScreenState *)(g_characterSelectionMenu))->footerStep = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w / 4;
  rest = ((SelectionScreenState *)(g_characterSelectionMenu))->footer->w - (((SelectionScreenState *)(g_characterSelectionMenu))->footerStep * 4);
  ((SelectionScreenState *)(g_characterSelectionMenu))->footer->x -= rest;
  Node_FindWidgetByResourceId(screen, 116)->alpha = 110;
  Node_FindWidgetByResourceId(screen, 119)->alpha = 25;
  ((SelectionScreenState *)(g_characterSelectionMenu))->prompt = SmpFlicker_CreateFlickerWidget(114, 0xFF);
  item = Node_FindWidgetByResourceId(screen, 114);
  ((SelectionScreenState *)(g_characterSelectionMenu))->promptItem = item;
  Widget_SetWidgetFlag08(item, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse = Node_FindWidgetByResourceId(screen, 121);
  Widget_SetWidgetFlag08(((SelectionScreenState *)(g_characterSelectionMenu))->pulse, 0);
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulse->alpha = 0;
  ((SelectionScreenState *)(g_characterSelectionMenu))->pulseStep = 50;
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
  ((SelectionScreenState *)(g_characterSelectionMenu))->result = -1;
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

    phase = ((SelectionScreenState *)(g_characterSelectionMenu))->phase;
    switch (phase) {
    case 1:
        header = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header));
#line 504
        header->x = (u16) (header->x + (u16)((SelectionScreenState *)(g_characterSelectionMenu))->headerStep);
        footer = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer));
#line 506
        footer->x = (u16) (footer->x - (u16)((SelectionScreenState *)(g_characterSelectionMenu))->footerStep);
        enterTicksRemaining = ((SelectionScreenState *)(g_characterSelectionMenu))->timer - 1;
        ((SelectionScreenState *)(g_characterSelectionMenu))->timer = enterTicksRemaining;
        if (enterTicksRemaining <= 0) {
            SoundElement_PlayFlatSound(3705);
            Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->promptItem)), 1);
#line 512
            SmpFlicker_StartFlicker(((void *)(((SelectionScreenState *)(g_characterSelectionMenu))->prompt)), 4);
#line 513
            ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 4;
            ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
        }
        break;
    case 2:
        headerWidget = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->header));
#line 519
        headerWidget->x = (u16) (headerWidget->x - (u16)((SelectionScreenState *)(g_characterSelectionMenu))->headerStep);
        footerWidget = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->footer));
#line 521
        footerWidget->x = (u16) (footerWidget->x + (u16)((SelectionScreenState *)(g_characterSelectionMenu))->footerStep);
        exitTicksRemaining = ((SelectionScreenState *)(g_characterSelectionMenu))->timer - 1;
        ((SelectionScreenState *)(g_characterSelectionMenu))->timer = exitTicksRemaining;
        if (exitTicksRemaining <= 0) {
            ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 3;
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(((SelectionScreenState *)(g_characterSelectionMenu))->result);
            return 0;
        }
        break;
    case 3:
        Tsmos_ActivateControllerState();
        break;
    case 4:
        ((SelectionScreenState *)(g_characterSelectionMenu))->timer = ((SelectionScreenState *)(g_characterSelectionMenu))->timer - 1 < 0 ? 0 :
            ((SelectionScreenState *)(g_characterSelectionMenu))->timer - 1 > ((SelectionScreenState *)(g_characterSelectionMenu))->timer ? ((SelectionScreenState *)(g_characterSelectionMenu))->timer : ((SelectionScreenState *)(g_characterSelectionMenu))->timer - 1;
        if ((((SelectionScreenState *)(g_characterSelectionMenu))->timer <= 0) && (SmpFlicker_IsFlickerIdle(((struct FlickerActivityView *)(((SelectionScreenState *)(g_characterSelectionMenu))->prompt))) != 0)) {
#line 538
            SmpFlicker_RestoreFlickerValue(((struct FlickerRestoreView *)(((SelectionScreenState *)(g_characterSelectionMenu))->prompt)));
#line 539
            ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 6;
            ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
            Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->pulse)), 1);
#line 542
        }
        break;
    case 5:
        SoundElement_PlayFlatSound(3704);
        ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 2;
        ((SelectionScreenState *)(g_characterSelectionMenu))->timer = 4;
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->promptItem)), 0);
#line 549
        Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->pulse)), 0);
#line 550
        break;
    case 7: break;
    case 6:
        pulse = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->pulse));
#line 554
        pulse->alpha = (u8) (pulse->alpha + (u8)((SelectionScreenState *)(g_characterSelectionMenu))->pulseStep);
        fadeTicksRemaining = ((SelectionScreenState *)(g_characterSelectionMenu))->timer - 1;
        ((SelectionScreenState *)(g_characterSelectionMenu))->timer = fadeTicksRemaining;
        if (fadeTicksRemaining <= 0) {
            ((struct MenuMarker *)(((SelectionScreenState *)(g_characterSelectionMenu))->pulse))->alpha = 200;
#line 559
            ((SelectionScreenState *)(g_characterSelectionMenu))->phase = 3;
        }
        break;
    }
        if (((SelectionScreenState *)(g_characterSelectionMenu))->phase == 3) {
            i = 0;
            empty_slot = CHARACTER_EMPTY_SLOT;
            ((SelectionScreenState *)(g_characterSelectionMenu))->clock = (s32) (((SelectionScreenState *)(g_characterSelectionMenu))->clock + elapsedTicks);
            do {
                if (((SelectionScreenState *)(g_characterSelectionMenu))->players[i].selectionState == 1) {
                    if (((uintptr_t)(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight))!= 0) {
#line 570
                        highlightAlpha = (R_Cosf((f32) i + ((f32) ((SelectionScreenState *)(g_characterSelectionMenu))->clock * 0.0033333334f)) * 70.0f) + 170.0f;
                        highlight = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight));
#line 572
                        highlight->alpha=(unsigned int)highlightAlpha;
                    }
                    widgetNode = SmpOverlay_GetSlotValue(((struct SmpOverlaySlotsView *)(((SelectionScreenState *)(g_characterSelectionMenu))->slotOverlay)), i);
#line 575
                    highlightWidget = ((MenuWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight));
#line 576
                    if ((highlightWidget->x != (widgetNode->x - 2)) || (highlightWidget->y != (widgetNode->y - 2))) {
                        SoundElement_PlayFlatSound(3711);
                        if (Widget_ListHasFlag100(widgetNode) == 0) {
                            resource = widgetNode->resource;
                            if (resource != empty_slot) {
                                ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = (s32) resource;
                                previewModelOffset = Key_GetCharacterPreviewModel(resource);
                                entryIndex = Key_FindCharacterPreviewRow(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind);
                                scale.x = g_characterPortraitRecords[entryIndex].scale[i];
                                scale.y = g_characterPortraitRecords[entryIndex].scale[i];
                                scale.z = g_characterPortraitRecords[entryIndex].scale[i];
                                Preview_InitModelPreview(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].model, 9, previewModelOffset + 911, 75, 24000, scale, g_characterPortraitRecords[entryIndex].position[i], g_characterPortraitRecords[entryIndex].distance[i], g_characterPortraitRecords[entryIndex].light[i]);
                            } else {
                                Menu_RandomizeCharacterPreview(i);
                            }
                        } else {
                            ((SelectionScreenState *)(g_characterSelectionMenu))->players[i].kind = -1;
                        }
                        Menu_RefreshPlayerCharacterVariants(i);
                    } else if (widgetNode->resource == empty_slot) {
                        Menu_RandomizeCharacterPreview(i);
                    }
                    ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight))->x = (s16) ((u16) widgetNode->x - 2);
#line 599
                    ((SlotSelectionWidget *)(((SelectionScreenState *)(g_characterSelectionMenu))->players[i].highlight))->y = (s16) ((u16) widgetNode->y - 2);
#line 600
                }
                i += 1;
            } while (i < 4);
        }
        return 0;
}
