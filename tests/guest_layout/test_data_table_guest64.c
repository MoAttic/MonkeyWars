/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A ROM grounded data table holds doubles and words in one anonymous record. The cartridge lays a double on 4 bytes, so
   the 32 bit build pads nothing and the table is as wide as its ROM symbol. The 64 bit build aligned the double on 8 and
   padded the table, so its native extent overlapped the next symbol and the image builder refused it: the cartridge
   words stayed and the doubles read as denormals (movies differ at frame 1, guest address 0x800c9130).
   The test includes the data source named by DATA_SOURCE and states the size of the table named by DATA_SYMBOL. */
#include <stdio.h>

#include DATA_SOURCE

#define TEXT(x) #x
#define NAME(x) TEXT(x)

int main(void)
{
    if (sizeof(DATA_SYMBOL) != DATA_SIZE) {
        printf("%s: %lu bytes, ROM symbol %d\n", NAME(DATA_SYMBOL), (unsigned long)sizeof(DATA_SYMBOL), DATA_SIZE);
        return 1;
    }
    return 0;
}
