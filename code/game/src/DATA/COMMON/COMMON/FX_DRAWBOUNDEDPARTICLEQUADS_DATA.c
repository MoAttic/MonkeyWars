#include "include_asm.h"
#include "gbi.h"
#include "COMMON/EFFECTCONTRIBUTION.H"
/* FxBoundedParticleQuadsDisplayList.CPP */
#if defined(VERSION_US)
#if defined(VERSION_US)
unsigned short D_src_12ed218b[48] = {
    0xE300, 0x1001, 0x0000, 0x0000, 0xD700, 0x0002, 0x8000, 0x8000, 0xD9F9, 0xFBFF, 0x0000, 0x0000,
    0xD9FF, 0xFFFF, 0x0021, 0x0004, 0xFCFF, 0x97FF, 0xFFFF, 0xFE38, 0xE200, 0x001C, 0xC810, 0x4B50,
    0xDB04, 0x0004, 0x0000, 0x0001, 0xDB04, 0x000C, 0x0000, 0x0001, 0xDB04, 0x0014, 0x0000, 0xFFFF,
    0xDB04, 0x001C, 0x0000, 0xFFFF, 0x0100, 0x4008, 0x8014, 0x08E0, 0xDF00, 0x0000, 0x0000, 0x0000,
};
#endif
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded exact candidate, normalized from prior lane proof. */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_FxDrawboundedparticlequadsEncodedWordsBlock1, 32, 96)
".long 0xE3001001,0x00000000,0xD7000002,0x80008000,0xD9F9FBFF,0x00000000,0xD9FFFFFF,0x00210004\n"
".long 0xFCFF97FF,0xFFFFFE38,0xE200001C,0xC8104B50,0xDB040004,0x00000001,0xDB04000C,0x00000001\n"
".long 0xDB040014,0x0000FFFF,0xDB04001C,0x0000FFFF,0x01004008,g_particleQuadVertices,0xDF000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 18
Gfx g_FxDrawboundedparticlequadsEncodedWordsBlock1[12] = {
    gsSPSetOtherMode(G_SETOTHERMODE_H, 14, 2, 0x00000000),
    gsSPTexture(0x8000, 0x8000, 0, 0, 1),
    gsSPGeometryMode(0x060400, 0x00000000),
    gsSPGeometryMode(0x000000, 0x00210004),
    gsDPSetCombineLERP(0, 0, 0, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED),
    gsSPSetOtherMode(G_SETOTHERMODE_L, 3, 29, 0xC8104B50),
    gsSPMoveWord(4, 0x0004, 0x00000001),
    gsSPMoveWord(4, 0x000C, 0x00000001),
    gsSPMoveWord(4, 0x0014, 0x0000FFFF),
    gsSPMoveWord(4, 0x001C, 0x0000FFFF),
    gsSPVertex(g_particleQuadVertices, 4, 0),
    gsSPEndDisplayList(),
};
#endif
#line 32
#endif

/* FxBoundedParticleQuadsShortDisplayList.CPP */
#if defined(VERSION_US_REV1)
Gfx g_FxDrawboundedparticlequadsEncodedWords[11] = {
    gsSPSetOtherMode(G_SETOTHERMODE_H, 14, 2, 0x00000000),
    gsSPTextureL(0x8000, 0x8000, 0, 0xFF, 0, 1),
    gsSPGeometryMode(0x060400, 0x00000000),
    gsSPGeometryMode(0x000000, 0x00210004),
    gsDPSetCombineLERP(0, 0, 0, 0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED),
    gsSPSetOtherMode(G_SETOTHERMODE_L, 3, 29, 0xC8104E50),
    gsSPMoveWord(4, 0x0004, 0x00000001),
    gsSPMoveWord(4, 0x000C, 0x00000001),
    gsSPMoveWord(4, 0x0014, 0x0000FFFF),
    gsSPMoveWord(4, 0x001C, 0x0000FFFF),
    gsSPEndDisplayList(),
};
#endif
