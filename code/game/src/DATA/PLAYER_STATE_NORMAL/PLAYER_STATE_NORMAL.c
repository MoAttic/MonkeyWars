/* 800CE8DC.CPP */
/* ROM-grounded data: rodata/unresolved/800CE75C_unclaimed_CF474_unclaimed_CF4A4_unclaimed_CF4D0_unclaimed_CF4DC */
/* g_weaponActionRecords (WeaponActionRecord[], 0x18 bytes, 94 records) is split by the decomp into the units that own
 * each record's words. The record's first word holds the action halfword and its pad as two cartridge halfwords, so each
 * unit that starts a record writes them as halfwords: read as an s16 at offset 0 they are the action on any host (the
 * word 0x00020000 read natively gave 0, and the port requested state 0 where the oracle stayed in state 2). */
unsigned short g_weaponActionRecords_StorageWords[2] = {
    0x0002, 0x0000,
};
