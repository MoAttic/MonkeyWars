/* L5 fixture: a raw byte offset into a runtime record. */
int fixture_health(void *player)
{
    return *(int *)((char *)player + 0x5E4);
}
