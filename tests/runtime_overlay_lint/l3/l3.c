/* L3 fixture: a global retyped at its use site. */
extern unsigned char g_fixtureBytes[16];
#define g_fixtureBytes STORAGE_VIEW(g_fixtureBytes, int)
