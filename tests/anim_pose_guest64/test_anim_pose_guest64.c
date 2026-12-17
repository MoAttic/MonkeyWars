/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Two animation faults of the 64 bit build, proved against the game's own objects with the resolver, the cache and the clip
 * decoder faked:
 *  1. Gastate_GetAnimationEventEntries returned a guest word (an s32), and both callers read it as a CROMEventEntry *.
 *     It must return the host pointer of the event entries, whatever word the pointer has as a guest address.
 *  2. Gastate_PrepareAnimationFrames overwrote AnimInfo with token 0 for every frame the handle was not resident or the
 *     decoder refused the resource, which poses the actor as the identity for that frame. The 32 bit build writes AnimInfo
 *     for a resident resource only, so the pose holds the last frame. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void *Gastate_GetAnimationEventEntries(void *animationState);
extern void Gastate_PrepareAnimationFrames(PolytrakScalarSampleMetadata *state, AnimInfo *frames);

enum { HANDLE_WORD = 0x80123450u, PACK_WORD = 0x80200000u, GOOD_TOKEN = 0x00010005u, EVENT_WORD_FLAG = 0x80F00000u };

/* the resident resource of an animation state, and its section 4 */
static unsigned char event_section[64];
static unsigned char resident[4];
static unsigned retained;
static unsigned handle_cell[2];

static unsigned lookup_token;
static int frames_ok;
static unsigned lookup_calls;

void *Polytrak2_GetResidentResource(void *animationState) {
    (void)animationState;
    return resident;
}

void *SetN64_GetPackSection(void *table, s32 index) {
    assert(table == resident);
    return index == 4 ? (void *)event_section : NULL;
}

s32 Cache_IsResourceRetained(void *handle) {
    (void)handle;
    return (s32)retained;
}

void *n64c_guest_pointer(unsigned int word) {
    return word == HANDLE_WORD ? (void *)handle_cell : NULL;
}

unsigned int n64c_guest_word(const void *host) {
    /* no host pointer is its own guest word: a result that is a word and not the pointer is caught */
    return host ? EVENT_WORD_FLAG : 0u;
}

unsigned int n64c_anim_clip_for_resource(unsigned int nodeWord, unsigned int packWord) {
    assert(nodeWord == HANDLE_WORD && packWord == PACK_WORD);
    ++lookup_calls;
    return lookup_token;
}

int n64c_anim_token_frames(unsigned int token, float position, int frameCount, int loopStart, float *blend,
                           unsigned int frames[4]) {
    (void)token; (void)position; (void)frameCount; (void)loopStart;
    if (!frames_ok) return 0;
    *blend = 0.5f;
    frames[0] = 1; frames[1] = 2; frames[2] = 3; frames[3] = 4;
    return 1;
}

int main(void) {
    PolytrakScalarSampleMetadata state;
    AnimInfo frames;
    void *entries;

    /* 1. the event entries are the host pointer 8 bytes into section 4 */
    entries = Gastate_GetAnimationEventEntries(NULL);
    assert(entries == (void *)(event_section + 8));

    /* 2. the frames */
    memset(&state, 0, sizeof state);
    memset(&frames, 0, sizeof frames);
    handle_cell[0] = PACK_WORD;
    state.animationHandle.gword = HANDLE_WORD;
    state.framePosition = 2.5f;
    state.frameCount = 6;
    state.loopStart = 0xFFFF;

    /* a resident resource with a clip: the token and the picks are written */
    retained = 1; lookup_token = GOOD_TOKEN; frames_ok = 1;
    Gastate_PrepareAnimationFrames(&state, &frames);
    assert(frames.boneIndexPairs.gword == GOOD_TOKEN);
    assert(frames.rotationFirst == 1 && frames.rotationNext == 2 && frames.translationFirst == 3 && frames.translationNext == 4);
    assert(frames.frameBlend == 0.5f);

    /* the handle drops out of residence for a frame: the last frames stay, the pose holds */
    retained = 0;
    Gastate_PrepareAnimationFrames(&state, &frames);
    assert(frames.boneIndexPairs.gword == GOOD_TOKEN);
    assert(frames.rotationFirst == 1 && frames.translationNext == 4 && frames.frameBlend == 0.5f);

    /* the decoder refuses the resource (no token): the same */
    retained = 1; lookup_token = 0;
    Gastate_PrepareAnimationFrames(&state, &frames);
    assert(frames.boneIndexPairs.gword == GOOD_TOKEN && frames.rotationFirst == 1);

    /* a clip that selects no frames: the same */
    lookup_token = GOOD_TOKEN; frames_ok = 0;
    Gastate_PrepareAnimationFrames(&state, &frames);
    assert(frames.boneIndexPairs.gword == GOOD_TOKEN && frames.translationFirst == 3);

    /* a handle of no animation leaves a fresh AnimInfo at the identity (token 0) */
    {
        AnimInfo fresh;
        memset(&fresh, 0, sizeof fresh);
        state.animationHandle.gword = 0;
        Gastate_PrepareAnimationFrames(&state, &fresh);
        assert(fresh.boneIndexPairs.gword == 0 && fresh.rotationFirst == 0);
    }
    assert(lookup_calls == 3);
    puts("anim_pose_guest64: ok");
    return 0;
}
