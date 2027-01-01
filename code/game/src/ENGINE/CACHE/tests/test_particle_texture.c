/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A particle keeps the address and the size of its texture, which the real locate unit writes as a pair. Where the field
 * holds one word, a 32 bit build puts the size into the next member, the owner id that the spawn writes right after, and
 * the cache then reads a texture of that many bytes. */
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "ENGINE/TEXTLOAD/TEXTLOAD_LOCATETEXTURERESOURCE.H"
#include "test_check.h"

enum { TEXTURE_ADDRESS = 0x12340, TEXTURE_BYTES = 0x820, TEXTURE_NUMBER = 7 };

static_assert(sizeof((Shared_Particle){0}.texture) == 2 * sizeof(s32), "the texture of a particle is a pair");

Shared_World g_world;

/* Seam: the directory of the world textures. */
void Scene_LocateTextureResource(void *world, s32 sectionIndex, s32 *address, s32 *size) {
    Test_Check(world == &g_world && sectionIndex == TEXTURE_NUMBER, "the texture of the world is looked up");
    *address = TEXTURE_ADDRESS;
    *size = TEXTURE_BYTES;
}

int main(void) {
    static Shared_Particle particle;
    Textload_LocateTextureResource(particle.texture, TEXTURE_NUMBER);
    particle.effectOwnerId = &particle;
    Test_Check(particle.texture[0] == TEXTURE_ADDRESS, "the particle keeps the address of its texture");
    Test_Check(particle.texture[1] == TEXTURE_BYTES, "the owner id leaves the size of the texture alone");
    return 0;
}
