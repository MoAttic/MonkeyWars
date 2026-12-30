#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "SCENE/CACHE_ALLOCATEMEMORY.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/ANIMATION_TRACK.H"
#include "ENGINE/ANIM/GASTATE/GASTATE_PREPAREANIMATIONFRAMES.H"

typedef StridedTable ObjRecV1;

#include "PORT/ANIM_CLIP.H"
#include "qcommon/com_opaque.h"

/* The native animation clip of the handle (code/assets/anim_clip.h) is decoded once, when the resource is first posed, and
 * the pose reads it through the pointer AnimInfo keeps in its first word. The other three pointer words are zero and
 * the four frame numbers are record numbers into the clip's channels. AnimInfo is written only for a resident resource:
 * a handle that is not resident, or a resource the decoder refuses, leaves AnimInfo as the last good frame set it (an
 * AnimInfo never set holds no clip, which poses as the identity). Overwriting it with no clip would pose the identity for
 * each such frame, a one frame collapse of the actor to its bind pose. */
void Gastate_PrepareAnimationFrames(struct Anim *state, AnimInfo *frames) {
    const Pack_AnimClip *clip = 0;
    Pack_AnimFrames pick;
    s32 **animationHandle = ((s32 **)(state->resource));

    if (animationHandle != 0 && Cache_IsResourceRetained((void *)animationHandle) != 0) {
        const void *pack = *((void **)(state->resource));
        const Pack_AnimPlayState play = {state->time, (s16)state->frames, state->length};

        clip = Anim_ClipForResource(state->resource, pack);
        if (clip != 0 && !pack_anim_frame_select(clip, &play, &pick)) {
            clip = 0;
        }
    }
    if (clip == 0) {
        return;
    }
    ((frames->boneIndexPairs) = Com_Opaque(clip));

    ((frames->initialOrientations) = (void *)(0));
    ((frames->translationFrames) = (void *)(0));
    ((frames->rotationFrames) = (void *)(0));
    frames->rotationFirst = (s32) pick.rotationFirst;
    frames->rotationNext = (s32) pick.rotationNext;
    frames->translationFirst = (s32) pick.translationFirst;
    frames->translationNext = (s32) pick.translationNext;
    frames->frameBlend = pick.blend;
}
