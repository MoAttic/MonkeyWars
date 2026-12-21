#ifndef PORT_ANIM_CLIP_H
#define PORT_ANIM_CLIP_H
/* The native animation clip (code/assets/anim_clip_guest.h) as the game's pose code uses it on a 64 bit host. The clip is
 * decoded once from the resource cache's guest copy and read through a 32 bit token the game keeps in AnimInfo, so no
 * pose code walks the resource with pointer arithmetic. Plain types only: the game does not take shim headers. */
#if __SIZEOF_POINTER__ > 4
extern unsigned int native_anim_clip_for_resource(unsigned int nodeWord, unsigned int packWord);
extern void native_anim_clip_drop_node(unsigned int nodeWord);
extern int native_anim_token_bone(unsigned int token, unsigned int joint, short *translation, short *rotation);
extern const float *native_anim_token_initial_position(unsigned int token, unsigned int joint);
extern const short *native_anim_token_initial_rotation(unsigned int token, unsigned int joint);
extern const float *native_anim_token_translation(unsigned int token, int channel, unsigned int frame);
extern const float *native_anim_token_rotation(unsigned int token, int channel, unsigned int frame);
extern int native_anim_token_frames(unsigned int token, float framePosition, int frameCount, int loopStart, float *blend,
                                  unsigned int frames[4]);
extern int native_anim_object_info_for_resource(unsigned int packWord, unsigned short info[2]);
extern int native_anim_locate_section(unsigned int packWord, int bankKey, int index, int *key, int *size);
#endif
#endif
