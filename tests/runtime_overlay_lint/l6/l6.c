/* L6 fixture: an address stored as a 32 bit word. */
extern int g_fixtureTable[4];
unsigned int fixture_word = (unsigned int)&g_fixtureTable;
unsigned int fixture_words[1] = {
    (u32)g_fixtureTable + 0x4,
};
