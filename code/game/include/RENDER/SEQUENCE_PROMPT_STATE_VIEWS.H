#ifndef RENDER_SEQUENCE_PROMPT_STATE_VIEWS_H
#define RENDER_SEQUENCE_PROMPT_STATE_VIEWS_H
#include "TYPES.H"
struct SequencePromptRequestView {
    char pad0[0x26DD4];
    s32 suppressPrompt;
};
struct Prompt {
    char pad[0x88];
    s32 opened;
};
struct SequencePromptStateView {
    char pad0[0x1284];
    Prompt prompt;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_SEQUENCE_PROMPT_STATE_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_SEQUENCE_PROMPT_STATE_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
