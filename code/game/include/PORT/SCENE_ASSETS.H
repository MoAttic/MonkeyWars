#ifndef PORT_SCENE_ASSETS_H
#define PORT_SCENE_ASSETS_H
/* Native scene sections for cache nodes, defined by code/assets/scene_assets.c. A handle word names one section of a level
 * pack held on the native heap; a cache node keeps it in its data word instead of a guest heap address. Native 64 bit builds
 * only: the 32 bit Original has no handles. */
#if __SIZEOF_POINTER__ > 4
extern unsigned int native_scene_section_handle(unsigned int key, const void *ramDirectory, unsigned int section,
                                              unsigned int *sizeOut);
extern _Bool native_scene_node_release_word(unsigned int dataWord);
extern unsigned int native_scene_assets_reset(void);
#endif
#endif
