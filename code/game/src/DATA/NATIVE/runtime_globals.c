/* Zero initialised runtime storage that live gameplay, controller pak and resource code reads and writes. */
#include "TYPES.H"

#define RUNTIME_ALIAS(name, base, offset) __asm__(".globl " #name "\n.set " #name ", " #base " + " #offset)

int g_resourceEntryCount;
int g_resourcePendingRequestCount;
s32 g_controllerReturnPending;
s32 g_menuTintAlpha;
u32 g_frontendResourceLoadStage;
int g_messageBufferAllocationLabelStorage[4];
unsigned char g_runtimeHeapStart[1];
unsigned char g_playerPartnerNameFallback[150] __attribute__((aligned(8)));

s32 g_pakCancelStateWord;
s32 g_pakMenuPromptAccepted;
s32 g_pakNoteSelectProbesNote;
s32 g_pakProfileLoadActive;
s32 g_pakProfileLoadMode_de;
s32 g_pakSaveMenuActiveDe;
s32 g_pakUseScannedChannel;

/* The 24 byte controller pak record. Its words, flag, padding bytes and preview name are views at fixed offsets into it. */
unsigned char g_pakControllerRecord[24] __attribute__((aligned(4)));
RUNTIME_ALIAS(g_pakProfileSavedWordOne, g_pakControllerRecord, 2);
RUNTIME_ALIAS(g_pakProfileSavedWordTwo, g_pakControllerRecord, 4);
RUNTIME_ALIAS(g_pakProfileSavedWordThree, g_pakControllerRecord, 6);
RUNTIME_ALIAS(g_controllerPakPreviewProfileFlags, g_pakControllerRecord, 8);
RUNTIME_ALIAS(g_pakPreviewProfilePaddingByte1, g_pakControllerRecord, 9);
RUNTIME_ALIAS(g_pakPreviewProfilePaddingByte2, g_pakControllerRecord, 10);
RUNTIME_ALIAS(g_pakPreviewProfilePaddingByte3, g_pakControllerRecord, 11);
RUNTIME_ALIAS(g_controllerPakPreviewProfileName, g_pakControllerRecord, 12);

/* The resident menu region and its end marker, 0xF8A bytes apart. */
unsigned char g_menuResidentRegionStart[0xF8A + 1];
RUNTIME_ALIAS(g_menuResidentRegionEnd, g_menuResidentRegionStart, 0xF8A);

/* The snapshot note byte count is the world note count member at offset 0x44. */
extern unsigned char g_world[];
RUNTIME_ALIAS(g_worldSnapshotNoteBytes, g_world, 0x44);
