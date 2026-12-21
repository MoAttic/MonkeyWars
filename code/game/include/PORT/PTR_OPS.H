#ifndef PORT_PTR_OPS_H
#define PORT_PTR_OPS_H
#include <stdint.h>
/* A game record holds a pointer as the pointer. These move a pointer member by a byte count the way the decompiled code
 * walks a display list or a buffer. */
static inline void *ptr_postinc(void **p, long byte_delta) {
    void *old = *p;
    *p = (char *)old + byte_delta;
    return old;
}
static inline void *ptr_preinc(void **p, long byte_delta) {
    *p = (char *)*p + byte_delta;
    return *p;
}
static inline void *ptr_set_ret(void **p, void *val) {
    *p = val;
    return val;
}
#endif
