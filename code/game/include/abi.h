/* Open reconstruction of the standard 16-command Nintendo 64 audio ABI.
 * Encoding reference (decoder, not SDK header):
 * https:/github.com/mupen64plus/mupen64plus-rsp-hle/blob/8a7a472a7172eb2c8725b305eae26818ed7b51a2/src/alist_audio.c
 * Independently written C89 builders; no Nintendo SDK macro text is vendored.
 * The flag field of aSetVolume intentionally masks 16 bits before shifting,
 * matching the legacy builder contract, including bits that overlap the opcode.
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 ragewars-decomp contributors
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 * of the Software, and to permit persons to whom the Software is furnished to do
 * so, subject to inclusion of this notice. THE SOFTWARE IS PROVIDED "AS IS",
 * WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED. IN NO EVENT SHALL THE AUTHORS
 * BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY ARISING FROM THE SOFTWARE.
 * Include the project's canonical Acmd type before expanding these builders.
 */
#ifndef ABI_H
#define ABI_H
#ifndef _SHIFTL
#define _SHIFTL(v, s, w) (((unsigned int)(v) & (0xFFFFFFFFU >> (32 - (w)))) << (s))
#endif

#endif
