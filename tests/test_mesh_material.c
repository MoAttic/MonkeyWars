/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Wave 6 slice (sweep.md "Wave 6 sweep", finding 1): the original Rumble_ExpandMeshMaterial (src/ENGINE/MATTABLE/
 * MATTABLE.c, compiled with the game's flags) never writes reserved7 (+7), and the port does not invent it. The
 * wave-4 rule (reserved7 = the low byte of the previous native word at +4) matched the w3b heap block, whose previous
 * occupant was a pack directory u32, but the w6 record's static K11a materials (0x8013b2f8, 0x8013b34c: oracle
 * 05120020, port 14000512) show it wrong when the previous occupant was something else. The writer cannot know the
 * previous store's width, so +7 stays as the host block holds it, for both occupants below. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    int32_t textureId, flags;
    uint16_t renderMode;
    uint8_t mode, reservedB, primaryColor[4], secondaryColor[4];
    uint16_t width, height;
} CROMSection;
typedef struct {
    int32_t flags;
    int16_t renderMode;
    uint8_t mode, reserved7;
    int32_t texture;
    uint8_t reservedC[4], primaryColor[4], secondaryColor[4];
    uint16_t width, height;
} MeshMaterial;
_Static_assert(sizeof(MeshMaterial) == 0x1C && sizeof(CROMSection) == 0x18, "the game's layouts");

extern void Rumble_ExpandMeshMaterial(MeshMaterial *, CROMSection *);
void Textload_LocateTextureResource(int32_t *resource, int32_t section) { *resource = section ? 0x0072f320 : 0; }
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn, (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn, (void)site; }

static int failed;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failed |= !ok;
}

int main(void)
{
    static uint32_t block[7];
    CROMSection section = {.textureId = 0x1f8, .flags = 0x530, .renderMode = 0x28a, .mode = 0};
    MeshMaterial *m = (MeshMaterial *)block;
    /* previous occupant 1: a pack directory (native u32 0x18 / 0x20 / 0x2 at +0 / +4 / +8; w3b watch2, poll 0) */
    block[0] = 0x18, block[1] = 0x20, block[2] = 0x2, block[3] = 0x10a0;
    uint8_t before = ((uint8_t *)block)[7];
    Rumble_ExpandMeshMaterial(m, &section);
    check("flags", m->flags == 0x530);
    check("render_mode", m->renderMode == 0x514);
    check("mode", m->mode == 0);
    check("reserved7_never_written_directory", m->reserved7 == before);
    check("texture", m->texture == 0x0072f320);
    check("reservedC_untouched", block[3] == 0x10a0);
    /* previous occupant 2: another material whose reserved7 is 0x14 (the w6 static material's port byte) */
    memset(block, 0, sizeof block);
    m->renderMode = 0x512, m->reserved7 = 0x14;
    Rumble_ExpandMeshMaterial(m, &section);
    check("reserved7_never_written_material", m->reserved7 == 0x14);
    return failed;
}
