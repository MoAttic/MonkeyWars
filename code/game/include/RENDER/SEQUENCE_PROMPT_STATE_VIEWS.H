#ifndef RENDER_SEQUENCE_PROMPT_STATE_VIEWS_H
#define RENDER_SEQUENCE_PROMPT_STATE_VIEWS_H
#include "TYPES.H"
struct SequencePromptRequestView {
    char pad0[0x26DD4];
    s32 suppressPrompt;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
