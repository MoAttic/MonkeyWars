#include "COMMON/OBJRECAT20V1.H"
#include "RENDER/SETN64_EMPTYSESSIONHOOKREV1A.H"
#include "RENDER/SETN64_EMPTYSESSIONHOOKDEA.H"
#include "include_asm.h"

/* 802909E0_6.CPP */
#if defined(VERSION_US_REV1)
void SetN64_EmptySessionHookRev1A(void) {
}

void SetN64_EmptySessionHookRev1B(void) {
}

void SetN64_EmptySessionHookRev1C(void) {
}

#if !defined(RAGE_NO_SDK_AUDIO) || defined(RAGE_BOOT_IMAGE_SOURCE)
unsigned char g_SessionRetainedStorageTrailingBytes[8] = { 0x3C, 0x03, 0x80, 0x15, 0x8C, 0x63, 0x36, 0xB8 };
#endif
#endif

/* 802909E0_7.CPP */
#if defined(VERSION_DE)
void SetN64_EmptySessionHookDeA(void) {

}

unsigned char g_SessionRetainedStorageTrailingBytesBlock1[8] = { 0x03, 0xE0, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00 };
#endif

/* 80290A80.CPP */
#if defined(VERSION_DE)
/** Perform no operation. */
void SetN64_EmptySessionHookDeB(void) {
}
#endif
