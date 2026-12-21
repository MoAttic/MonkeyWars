#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "SCENE/CACHE_ALLOCATEMEMORY.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

typedef struct PolytrakScalarSampleMetadata AnimationFramePreparationState;
typedef StridedTable ObjRecV1;

#if __SIZEOF_POINTER__ > 4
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
    s32 **animationHandle = GUEST_GET(state->animationHandle, s32 **);

    if (animationHandle != 0 && Cache_IsResourceRetained(animationHandle) != 0) {
        unsigned int packWord = GUEST_GET_WORD(*GUEST_GET(state->animationHandle, N64cGuestPtr *));

        token = native_anim_clip_for_resource(GUEST_GET_WORD(state->animationHandle), packWord);
        if (token != 0 && !native_anim_token_frames(token, state->framePosition, state->frameCount, state->loopStart, &blend, pick)) {
            token = 0;
        }
    }
    if (token == 0) {
        return;
    }
    GUEST_SET_WORD(frames->boneIndexPairs, token);

    GUEST_SET_WORD(frames->initialOrientations, 0);
    GUEST_SET_WORD(frames->translationFrames, 0);
    GUEST_SET_WORD(frames->rotationFrames, 0);
    frames->rotationFirst = (s32) pick[0];
    frames->rotationNext = (s32) pick[1];
    frames->translationFirst = (s32) pick[2];
    frames->translationNext = (s32) pick[3];
    frames->frameBlend = blend;
}
#else
#line 13
void Gastate_PrepareAnimationFrames(AnimationFramePreparationState *state, AnimInfo *frames) {
    f32 frameScale;
    f32 scaledCurrentLoopStart;
    f32 scaledNextLoopStart;
    f32 framePosition;
    f32 frameCount;
    f32 floorFramePosition;
    s32 **animationHandle;
    s32 *resource;
    s32 *channels;
    s32 nextRotationLoopStart;
    s32 truncatedBlendFrame;
    s32 truncatedUnloopedFrame;
    s32 truncatedLoopedFrame;
    s32 truncatedTranslationFrame;
    s32 truncatedCurrentLoopStart;
    s32 truncatedNextLoopStart;
    s32 currentRotationLoopStart;
    s32 currentFrame;
    s32 loopStart;
    s32 resourceReady;
    s32 floorFrameIndex;
    s32 nextFrame;
    ObjRecV1 *positions;
    StridedTable *section;

#line 39
    animationHandle = state->animationHandle;
#line 40
    if (animationHandle == 0) {
        resourceReady = 0;
    } else {
        resourceReady = Cache_IsResourceRetained(animationHandle) != 0;
    }
    if (resourceReady != 0) {
#line 46
        resource = *state->animationHandle;
#line 47
        positions = SetN64_GetPackSection(resource, 1);
        channels = SetN64_GetPackSection(resource, 5);
        SetN64_GetPackSection(channels, 0);
        loopStart = state->loopStart;
        framePosition = state->framePosition;
        frameCount = (f32) state->frameCount;
#line 53
        frames->boneIndexPairs = positions->data;
#line 54
        section = SetN64_GetPackSection(resource, 2);
#line 55
        frames->initialOrientations = section->data;
#line 56
#line 56
        frames->translationFrames = SetN64_GetPackSection(channels, 1);
#line 57
        frameScale = 1.0f;
#line 58
        frames->rotationFrames = SetN64_GetPackSection(channels, 2);
#line 59
        if (framePosition >= 0.0f) {
            floorFrameIndex = (s32) framePosition;
            goto block_8;
        }
        truncatedBlendFrame = (s32) framePosition;
        floorFramePosition = (f32) truncatedBlendFrame;
        if (floorFramePosition != framePosition) {
            floorFrameIndex = truncatedBlendFrame - 1;
block_8:
            floorFramePosition = (f32) floorFrameIndex;
        }
        frames->frameBlend = (f32) (framePosition - floorFramePosition);
        if (loopStart == 0xFFFF) {
            loopStart = 0;
            if (framePosition >= 0.0f) {
                currentFrame = (s32) framePosition;
            } else {
                truncatedUnloopedFrame = (s32) framePosition;
                currentFrame = ((f32) truncatedUnloopedFrame == framePosition) ? 0 : 1;
                currentFrame = truncatedUnloopedFrame - currentFrame;
            }
            if (frameCount <= (f32) currentFrame) {
                currentFrame = 0;
            }
            nextFrame = currentFrame + 1;
            if (frameCount <= (f32) nextFrame) {
                nextFrame = 0;
            }
        } else {
            if (framePosition >= 0.0f) {
                currentFrame = (s32) framePosition;
            } else {
                truncatedLoopedFrame = (s32) framePosition;
                currentFrame = ((f32) truncatedLoopedFrame == framePosition) ? 0 : 1;
                currentFrame = truncatedLoopedFrame - currentFrame;
            }
            if ((frameCount - 1.0f) <= (f32) currentFrame) {
                currentRotationLoopStart = state->loopStart;
                if (((f32) (u32) currentRotationLoopStart * frameScale) <= 0.0f) {
                    currentFrame = (s32) ((f32) (u32) currentRotationLoopStart * frameScale);
                } else {
                    currentFrame = ((f32) (s32) ((f32) (u32) currentRotationLoopStart * frameScale) == ((f32) (u32) currentRotationLoopStart * frameScale)) ? 0 : 1;
                    currentFrame = currentFrame + (s32) ((f32) (u32) currentRotationLoopStart * frameScale);
                }
            }
            nextFrame = currentFrame + 1;
            if ((frameCount - 1.0f) <= (f32) nextFrame) {
                nextRotationLoopStart = state->loopStart;
                if (((f32) (u32) nextRotationLoopStart * frameScale) <= 0.0f) {
                    nextFrame = (s32) ((f32) (u32) nextRotationLoopStart * frameScale);
                } else {
                    nextFrame = ((f32) (s32) ((f32) (u32) nextRotationLoopStart * frameScale) == ((f32) (u32) nextRotationLoopStart * frameScale)) ? 0 : 1;
                    nextFrame = nextFrame + (s32) ((f32) (u32) nextRotationLoopStart * frameScale);
                }
            }
        }
        frames->rotationFirst = (s32) (currentFrame * 4);
        frames->rotationNext = (s32) (nextFrame * 4);
        if (framePosition >= 0.0f) {
            currentFrame = (s32) framePosition;
        } else {
            truncatedTranslationFrame = (s32) framePosition;
            currentFrame = ((f32) truncatedTranslationFrame == framePosition) ? 0 : 1;
            currentFrame = truncatedTranslationFrame - currentFrame;
        }
        if (frameCount <= (f32) currentFrame) {
            scaledCurrentLoopStart = (f32) loopStart * frameScale;
            if (scaledCurrentLoopStart <= 0.0f) {
                currentFrame = (s32) scaledCurrentLoopStart;
                nextFrame = currentFrame + 1;
            } else {
                truncatedCurrentLoopStart = (s32) scaledCurrentLoopStart;
                currentFrame = ((f32) truncatedCurrentLoopStart == scaledCurrentLoopStart) ? 0 : 1;
                currentFrame = currentFrame + truncatedCurrentLoopStart;
                nextFrame = currentFrame + 1;
            }
        } else {
            nextFrame = currentFrame + 1;
        }
        if (frameCount <= (f32) nextFrame) {
            scaledNextLoopStart = (f32) loopStart * frameScale;
            if (scaledNextLoopStart <= 0.0f) {
                nextFrame = (s32) scaledNextLoopStart;
                frames->translationFirst = currentFrame * 4;
            } else {
                truncatedNextLoopStart = (s32) scaledNextLoopStart;
                nextFrame = ((f32) truncatedNextLoopStart == scaledNextLoopStart) ? 0 : 1;
                nextFrame = nextFrame + truncatedNextLoopStart;
                        goto block_75;
            }
        } else {
block_75:
            frames->translationFirst = currentFrame * 4;
        }
        frames->translationNext = (s32) (nextFrame * 4);
    }
}
#endif
