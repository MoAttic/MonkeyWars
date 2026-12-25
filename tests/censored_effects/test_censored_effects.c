/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The censored effect ids are named once: the attached kind, and the four animation variants as a closed range. */
#include "PORT/CENSORED_EFFECTS.H"
#include <assert.h>

int main(void)
{
    assert(Censored_IsAttachedEffect(CENSORED_ATTACHED_EFFECT_KIND));
    assert(!Censored_IsAttachedEffect(CENSORED_ATTACHED_EFFECT_KIND - 1));
    assert(!Censored_IsAttachedEffect(CENSORED_ATTACHED_EFFECT_KIND + 1));

    assert(!Censored_IsAnimationVariant(CENSORED_ANIMATION_VARIANT_FIRST - 1));
    for (int v = CENSORED_ANIMATION_VARIANT_FIRST; v <= CENSORED_ANIMATION_VARIANT_LAST; ++v) {
        assert(Censored_IsAnimationVariant(v));
    }
    assert(!Censored_IsAnimationVariant(CENSORED_ANIMATION_VARIANT_LAST + 1));
    /* The ranges are the four effects the German directory omits. */
    static_assert(CENSORED_ANIMATION_VARIANT_LAST - CENSORED_ANIMATION_VARIANT_FIRST + 1 == 4,
                  "the animation variants are four effects");
    return 0;
}
