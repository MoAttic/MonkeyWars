#include "COMMON/ALPARAM_S.H"
#include "TYPES.H"
#include "abi.h"
#include "acmd.h"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/ALAUXBUS_S.H"
#include "include_asm.h"

/* 802AFD5C_7.CPP */
#if defined(VERSION_EU)
unsigned char g_EnvTrailingBytesBlock1[12] = { 0xAF, 0xB0, 0x00, 0x18, 0x00, 0x80, 0x80, 0x21, 0xAF, 0xB1, 0x00, 0x1C };
#endif

/* ENV_SFX_PADDING_BYTES_US.CPP */
#if defined(VERSION_US)
char func_80212FBC_de_padding_13BD4[12] =
    "\000\000\000\000\000\027SFX_CE";
#endif

#if defined(VERSION_US_REV1)
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned int w0[2];
    unsigned char b8[4];
} g_EnvEncodedWords = {
    {0xA2220035, 0x822300CA},
    {0x04, 0x00, 0x65, 0x10},
};
#endif
