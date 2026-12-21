/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_PI_H
#define N64C_PI_H
#include "../n64c_os.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { N64C_RES_RAW, N64C_RES_SWAP16, N64C_RES_SWAP32, N64C_RES_STRUCT, N64C_RES_TAGGED, N64C_RES_ALCTL,
               N64C_RES_IMAGE, N64C_RES_GRAPH, N64C_RES_PACKED, N64C_RES_UNTYPED, N64C_RES_BYTE_STREAM } N64cResKind;
/* Resolve an original pointer to its native32-bit value. The binding owner
 * supplies function/data identities; PI never guesses from address bit patterns.
 * A zero pointer stays zero without calling the resolver. */
typedef int (*N64cRelocateFn)(u32 original,u32 *native,void *user);
void n64c_pi_set_relocator(N64cRelocateFn resolve,void *user);
/* Reserve space for count ROM descriptors (0 success, -1 allocation/size failure), preserving registrations.
 * The boot passes the generated load + resource + packed + overlay-image count; close releases the allocation.
 * Individual registrations reserve their next slot when no batch count was supplied. No fixed descriptor cap. */
int n64c_pi_reserve(size_t count);
/* TAGGED fields spec: "offset/width;tag=fields;tag=fields" in decimal (e.g. "14/2;1=4 4 4 2 2;2=..."): back-to-back
 * records of different sizes; the big-endian tag of width 1, 2 or 4 bytes at offset selects the record's field string
 * (its widths sum to the record size). DMA subranges return slices of the converted records, including partial fields.
 * Register the ROM range [lo, hi) as one resource type. fields is used by STRUCT: widths in bytes, e.g. "222 2 22 1111"; p is a relocated32-bit pointer.
 * ALCTL (fields NULL): an audio control bank container the game maps and reads in place; at registration the range is
 * read from the ROM and its record graph walked (native_al_ctl_widths) into a per-byte width map that every DMA of a
 * subrange applies. Registration needs the ROM open and fails on a malformed container.
 * Resources must be disjoint whole records. DMA boundaries may split multibyte fields;
 * each read returns the same bytes as that slice of a whole-resource read.
 * Failed reads have no completion event; discard their buffer. */
int n64c_pi_register(u32 lo, u32 hi, N64cResKind kind, const char *fields);
/* 1 when bytes (a replacement for a ROM range of this kind and fields) satisfy the layout n64c_pi_register would walk
 * over them: nothing is registered. Kinds whose layout depends only on the size are always satisfied by the exact size. */
int n64c_pi_layout_fits(N64cResKind kind, const char *fields, const u8 *bytes, u32 size);
/* BYTE_STREAM: an opaque transport range (fields NULL). Its bytes need no scalar conversion; typed resources,
 * packed streams and native images may overlap it and retain their conversions. Unlike RAW, this is a fallback
 * declaration; it cannot override a typed layout or an UNTYPED gate. DMA coverage diagnostics recognize it. */
/* UNTYPED (n64c_pi_register, or n64c_pi_register_packed for an RNC stream): fields is the name of a decomp blob fact
 * that no layout types (the manifest byte-order gate, link.py): the first DMA that starts in the range stops the boot
 * with exit 78 and names the blob; when the untyped probe (native_probe.h) answers yes it is served raw, so one
 * diagnostic boot lists every untyped blob it reads. */
/* IMAGE: the ROM range [lo, hi) holds data the source types (overlay data units compiled natively, image.py); every
 * DMA of a subrange receives the matching bytes of image (hi-lo bytes, kept by the caller) in place of the ROM's,
 * so a field cut by the DMA ends is still whole once both parts arrive. Same disjointness rule as n64c_pi_register. */
int n64c_pi_register_image(u32 lo, u32 hi, const u8 *image);
#ifdef RAGE_NO_SDK_AUDIO
/* Convert a complete verified base-cartridge replacement in place. */
int n64c_pi_convert_boot_image(N64cResKind kind,const char *fields,u8 *data,u32 bytes);
#endif
/* PACKED: the ROM range [lo, hi) is one RNC stream (method 1 or 2: the 18-byte header, then the packed bytes). Every
 * DMA of it receives the header in host order (u32 magic, unpacked and packed sizes, u16 CRCs, leeway and chunk
 * bytes; a field cut by the DMA ends is whole once both parts arrive) and the packed bytes raw. kind and fields type
 * the unpacked bytes, which n64c_pi_rnc1_unpack/n64c_pi_rnc2_unpack convert after unpacking a stream they trace back
 * to this range: RAW (fields NULL) leaves them, SWAP16/SWAP32/STRUCT/TAGGED as above, GRAPH is a typed record graph
 * (fields is its program, below). Registration reads the header from the ROM and fails on a range that is not one
 * whole RNC stream or a malformed program.
 * GRAPH program: types separated by ';', type 0 the root, each one of
 *   F:<items>               a record: items separated by spaces, a width 1-8 or a reference @<s>:<t> (a u32 offset
 *                           from the start of section s of the enclosing directory to a record of type t; 0 and
 *                           0xFFFFFFFF are null)
 *   T:<offset>/<width>:<tag>=<t>,...  a record whose big-endian tag picks its F variant (its size: the largest)
 *   S:<rest>,<count>,<stride>:<offset>/<width>/<step>:<tag>=<t>,...  a record of count value slots of stride bytes,
 *                           then the F record rest; slot i is the F record (stride bytes, no references) its tag
 *                           picks: the big-endian field of width bytes at offset + i * step, inside rest (a union
 *                           array whose member is chosen by a sibling array, e.g. an event value by its event id)
 *   R:<head>,<element>      F record head, then F element records up to the end of the enclosing extent
 *   A:<head>,<element>:<count>  a counted array: F head followed by count F/T elements; reference section 0 is
 *                           the entire array, starting at its head (other enclosing bases are not visible)
 *   C:<head>,<block>:<count>:<payload>  F head then count sized blocks, each F block header followed by payload
 *                           raw bytes. Count reads the head; payload reads each block header.
 *                           Both expressions are scale/divisor:offset/width,... (1-8 unsigned scalar fields,
 *                           widths 1,2,4): floor(scale * product(fields) / divisor). Checked arithmetic and bounds;
 *                           expressions must name whole scalar fields of their header. Trailing bytes stay raw.
 *   P:<t>                   an RNC stream (method 1 or 2) nested in the bytes: header fields typed, packed bytes raw;
 *                           in a ROM range (n64c_pi_register) its unpacked bytes get type t (- for raw) when the game
 *                           unpacks it, like a PACKED range's
 *   L:<t>                   a leaf: u32 stride (the size of F or T type t; any when count is 0), u32 count, count
 *                           records of type t
 *   X:<t>                   a leaf stored as byte planes (the game transposes it into records, plane k = byte k of
 *                           every record): u32 stride (the size of F type t, no references), u32 count, then stride
 *                           planes of count bytes; each field's planes are reversed so the transpose builds host-order
 *                           records. Only in unpacked bytes (a ROM range is converted per DMA piece)
 *   D:<t>,<t>,...           a directory: u32 count, u32 section offsets from its start, then the u32 end offset every
 *                           directory carries (the table runs to the first section; a table without a fitting end
 *                           offset does not fit the bytes); section i has type i of the list (- for none: its
 *                           bytes are typed by references, or stay raw)
 *   E:<t>                   a directory whose sections all have type t
 *   G:<offset>/<width>:<tag>=<t>,...  a directory whose sections are records typed by their big-endian tag
 * Bytes no type reaches stay raw (padding); records may share equal byte runs, but two types giving one byte different
 * widths where the order matters fail the layout. n64c_pi_register takes GRAPH for a ROM range too (an uncompressed
 * container): the graph is walked over the ROM bytes at registration into a per-byte width map (like ALCTL). */
int n64c_pi_register_packed(u32 lo, u32 hi, N64cResKind kind, const char *fields);
/* The cartridge offset the byte at ram was last DMA'd from (1), or 0 when no DMA since wrote it. */
int n64c_pi_origin(const void *ram, u32 *dev);
/* 1 when the byte at ram holds cartridge bytes in transport order: a DMA wrote it from a ROM offset that no converting
 * resource covers (RAW, BYTE_STREAM, UNTYPED or no row), so it is still in the ROM's byte order (ADPCM sample frames). */
int n64c_pi_transport(const void *ram);
/* ram now holds data no DMA wrote (unpacked output): its origin is forgotten. */
void n64c_pi_forget(const void *ram, u32 bytes);
/* The RNC stream whose PI layer (host order) header and packed bytes are at ram (bytes readable), read from cartridge offset
 * dev, as the guest unpack entries do: unpacked to a new malloc'ed buffer, then through the stream's registered unpacked
 * byte-order layout. NULL with *unpacked 0 when the header is not a host-order RNC one or its packed size does not fit
 * bytes. An unpacked size other than the stream's blob fact gives is a stop (exit 78) before anything is allocated. */
u8 *n64c_pi_unpack_stream(u32 dev, const void *ram, u32 bytes, u32 *unpacked);
/* The stop for an RNC stream at ROM offset dev that no blob fact names, so the PI layer left its header big-endian and
 * its bytes unconverted (exit 78). */
void n64c_pi_stop_unfacted_stream(u32 dev, unsigned method) __attribute__((noreturn));
/* The game's RNC unpack calls: unpack (n64c_rnc.h), then, when the stream traces back to a PACKED range (the origin
 * of src, which is header + 18, or of header), convert the unpacked bytes by that range's layout. A layout that does
 * not fit the unpacked bytes stops the boot (exit 78), and so does a stream with no such range (bytes no cartridge DMA
 * wrote, or a range that names no RNC stream): its unpacked bytes would stay big-endian. */
void n64c_pi_rnc1_unpack(const void *src, void *dst, s32 packed_size, s32 unpacked_size);
void n64c_pi_rnc2_unpack(const void *header, void *dst, s32 packed_size, s32 unpacked_size);
#ifdef __cplusplus
}
#endif
#endif
