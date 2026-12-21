#include <stdint.h>

#if defined(VERSION_US_REV1)
extern char Link_DispatchTriggerAudio[];
extern char Link_PlayTriggerSoundCallback[];
extern char Link_PlayTriggerSound[];
#line 6
uintptr_t g_ResourcesEncodedWordsBlock68[3] = {
    (uintptr_t)Link_PlayTriggerSoundCallback, (uintptr_t)Link_PlayTriggerSound, (uintptr_t)Link_DispatchTriggerAudio,
};
#line 9
#endif
