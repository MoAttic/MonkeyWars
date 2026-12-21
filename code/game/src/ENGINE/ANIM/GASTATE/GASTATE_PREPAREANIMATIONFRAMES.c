#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "SCENE/CACHE_ALLOCATEMEMORY.H"
#include "RENDER/GETPACKSECTION.H"

typedef struct PolytrakScalarSampleMetadata AnimationFramePreparationState;
typedef StridedTable ObjRecV1;

#include "PORT/ANIM_CLIP.H"

/* The native animation clip of the handle (code/assets/anim_clip.h) is decoded once, when the resource is first posed, and
 * the pose reads it through a token. AnimInfo keeps its guest layout: the token takes the first word, the other three
 * pointer words are zero, and the four frame numbers are record numbers into the clip's channels (the 32 bit build
 * keeps float indices). The 32 bit build writes AnimInfo only for a resident resource: a handle that is not resident
 * leaves the last pick in place, so the pose holds. The 64 bit build does the same: a handle that is not resident, or a
 * resource the decoder refuses, leaves AnimInfo as the last good frame set it (an AnimInfo never set holds token 0, which
 * poses as the identity). Overwriting it with token 0 posed the identity for each such frame, a one frame collapse of the
 * actor to its bind pose. */
void Gastate_PrepareAnimationFrames(AnimationFramePreparationState *state, AnimInfo *frames) {
    unsigned int token = 0;
    unsigned int pick[4] = {0, 0, 0, 0};
    float blend = 0.0f;
    s32 **animationHandle = ((s32 **)(state->animationHandle));

    if (animationHandle != 0 && Cache_IsResourceRetained(animationHandle) != 0) {
        const void *pack = *((void **)(state->animationHandle));

        token = pack_anim_clip_for_resource(state->animationHandle, pack);
        if (token != 0 && !pack_anim_token_frames(token, state->framePosition, state->frameCount, state->loopStart, &blend, pick)) {
            token = 0;
        }
    }
    if (token == 0) {
        return;
    }
    ((frames->boneIndexPairs) = (void *)(token));

    ((frames->initialOrientations) = (void *)(0));
    ((frames->translationFrames) = (void *)(0));
    ((frames->rotationFrames) = (void *)(0));
    frames->rotationFirst = (s32) pick[0];
    frames->rotationNext = (s32) pick[1];
    frames->translationFirst = (s32) pick[2];
    frames->translationNext = (s32) pick[3];
    frames->frameBlend = blend;
}
