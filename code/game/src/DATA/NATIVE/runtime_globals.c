/* Zero initialised runtime storage that live gameplay, controller pak and resource code reads and writes. */
#include "TYPES.H"

s32 g_controllerReturnPending;
u32 g_frontendResourceLoadStage;
int g_messageBufferAllocationLabelStorage[4];
unsigned char g_runtimeHeapStart[1];

s32 g_pakCancelStateWord;
s32 g_pakMenuPromptAccepted;
s32 g_pakNoteSelectProbesNote;
s32 g_pakProfileLoadActive;
s32 g_pakProfileLoadMode_de;
s32 g_pakSaveMenuActiveDe;
s32 g_pakUseScannedChannel;
