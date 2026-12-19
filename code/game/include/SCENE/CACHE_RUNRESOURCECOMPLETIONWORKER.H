#ifndef SCENE_CACHE_RUNRESOURCECOMPLETIONWORKER_H
#define SCENE_CACHE_RUNRESOURCECOMPLETIONWORKER_H
#include "COMMON/MANAGER.H"
extern void Cache_RunResourceCompletionWorker(void *arg);
extern void Cache_ResourceCompletionStep(void *message, unsigned guest_word, void *arg);
#endif
