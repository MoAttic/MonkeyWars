#ifndef PORT_PACK_TABLE_H
#define PORT_PACK_TABLE_H
/* Checked readers of pack tables in guest RDRAM, defined by code/assets/pack_loader.c. A pack table is the word count N,
 * N offsets and the total size; each reader checks the table and the words it reads against the arena and the offsets
 * against each other, and a failure is a named boot stop that leaves the outputs zero. Native 64 bit builds only: the 32 bit
 * Original reads the table words directly. */
#if __SIZEOF_POINTER__ > 4
extern _Bool native_pack_ram_offset(const void *table, int index, unsigned int *offset);
extern _Bool native_pack_ram_span_words(const void *table, int index, unsigned int *offset, unsigned int *size);
extern void *native_pack_ram_section(const void *table, int index);
extern int native_pack_ram_section_size(const void *table, int index); /* 0, with no stop, for an unreadable or backwards pair */
extern _Bool native_pack_ram_total(const void *table, unsigned int *total);
/* Section index of a pack in guest memory read as a record block {stride, count, count * stride bytes}, as the sector light volumes
 * of a model pack are. False with *count 0, and no stop, for a section that is unreadable, lies outside its region, is shorter than
 * its header or whose count and stride do not fit its size. */
extern _Bool native_pack_ram_records(const void *table, int index, unsigned int *count, unsigned int *stride, void **records);
#endif
#endif
