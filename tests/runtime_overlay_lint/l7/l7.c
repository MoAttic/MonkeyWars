/* L7 fixture: a byte offset past the start of the world record. */
typedef struct Shared_World Shared_World;
extern Shared_World g_world;

void *fixture_grid(void)
{
    return (void *)((unsigned long)&g_world + 0x1B8E0);
}
