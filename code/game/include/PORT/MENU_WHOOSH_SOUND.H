#ifndef PORT_MENU_WHOOSH_SOUND_H
#define PORT_MENU_WHOOSH_SOUND_H
#include "TYPES.H"

/* Sound 3715 is the menu image whoosh: Frontend_StartMenuImageTransition plays it with the 13 frame sweep of image 103.
 * Enhanced only. */
enum { SOUND_MENU_WHOOSH = 3715 };

/* The voice end event of the sound element context (T2SOUNDELEMENT.c). SoundElement_WatchSoundEnd asks for the end of
 * `sound`, and a newer watch replaces an older one. After the voice update of each audio frame, once no voice still
 * sounds the watched sound, the audio frame clears the watch and posts Frontend_OnSoundEnded(sound) once, from the audio
 * thread. A sound that did not start ends on the next audio frame. */
extern void SoundElement_WatchSoundEnd(s32 sound);
extern void Frontend_OnSoundEnded(s32 sound);
#endif
