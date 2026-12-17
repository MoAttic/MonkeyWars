#ifndef PORT_GUEST_ADDRESS_H
#define PORT_GUEST_ADDRESS_H
/* Guest C has its own OS records. Import only the arena functions from
 * n64c_memory.h so that native queue and thread declarations stay private. */
#if __SIZEOF_POINTER__ > 4
extern unsigned int n64c_guest_word(const void *host);
extern unsigned int n64c_memory_physical(const void *host);
typedef void (*GameHostCallback)(void);
extern GameHostCallback n64c_callback_resolve(unsigned int token);
extern void *n64c_guest_to_host(unsigned int address, unsigned int bytes);
extern int n64c_host_to_guest(const void *host, unsigned int bytes, unsigned int *address);
#endif
#endif
