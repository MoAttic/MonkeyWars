/* L8 fixture: actors strided by their N64 size. */
#include <stddef.h>

void *fixture_actor(char *actors, size_t index)
{
    return actors + index * 744;
}
