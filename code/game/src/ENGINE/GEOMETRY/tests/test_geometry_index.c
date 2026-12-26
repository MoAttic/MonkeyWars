/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the index of the model registry: each of many adopted models is found by its key while the index
 * grows, a key nobody registered is not held, and a release empties the registry so the same keys can name other models.
 * The renderer and the pack are faked seams.
 */
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>

#include "assets/pack_model.h"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "renderer/r_model.h"
#include "test_check.h"

enum { MODELS = 1000 };

static jmp_buf s_stop;
static uint32_t s_registered;
static uint32_t s_released;
static uint32_t s_freed;

/**
 * The fatal seam: control returns to the test that expects the stop.
 *
 * @param format Text of the stop, not read.
 */
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_stop, 1);
}

/**
 * The renderer seam: takes every model.
 *
 * @param model Model, not read.
 * @return A handle of its own for each model.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    (void)model;
    return ++s_registered;
}

/**
 * The renderer seam: counts the released models.
 *
 * @param model Handle, not read.
 */
void R_ModelRelease(R_ModelHandle model) {
    (void)model;
    ++s_released;
}

/**
 * The renderer seam: remembers no image.
 */
void R_ModelImagesForget(void) {}

/**
 * The pack seam: counts the freed models.
 *
 * @param model Model, not read.
 */
void Pack_ModelFree(Pack_Model *model) {
    (void)model;
    ++s_freed;
}

/**
 * Gives the key of a test model. Neighbours differ by a power of two, as the offsets the cartridge keys come from do.
 *
 * @param number Number of the model.
 * @return Its key.
 */
static uint32_t key_of(uint32_t number) { return GEOMETRY_PACK_KEY + number * 128u; }

/**
 * Adopts the test models, each told apart by its number of parts.
 *
 * @param parts Number of parts of the first model.
 */
static void adopt_all(uint32_t parts) {
    for (uint32_t i = 0; i < MODELS; ++i) {
        Pack_Model model = {.part_count = parts + i, .material_count = 1};
        Geometry_ModelAdopt(key_of(i), &model);
    }
}

/**
 * Checks that every key finds its own model and that the keys between them find none.
 *
 * @param parts Number of parts of the first model.
 */
static void check_all(uint32_t parts) {
    for (uint32_t i = 0; i < MODELS; ++i) {
        Test_Check(Geometry_ModelHeld(key_of(i)) && Geometry_ModelPartCount(key_of(i)) == parts + i,
                   "a key finds its own model");
        Test_Check(!Geometry_ModelHeld(key_of(i) + 1u), "a key nobody registered is not held");
    }
}

/**
 * Runs the checks.
 *
 * @return 0 when every check passed. A failed check exits with a failure status.
 */
int main(void) {
    Test_Check(!Geometry_ModelHeld(key_of(0)), "an empty registry holds nothing");
    adopt_all(1);
    check_all(1);
    if (setjmp(s_stop) == 0) {
        (void)Geometry_ModelPack(key_of(MODELS));
        Test_Check(false, "a model nobody loaded stops the game");
    }
    Geometry_ModelsRelease();
    Test_Check(s_released == MODELS && s_freed == MODELS, "a release gives every model back");
    Test_Check(!Geometry_ModelHeld(key_of(0)), "and empties the registry");
    adopt_all(5000);
    check_all(5000);
    Geometry_ModelsRelease();
    return 0;
}
