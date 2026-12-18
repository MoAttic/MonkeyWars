// SPDX-License-Identifier: GPL-3.0-or-later
// The texture decode scratch image (f3d_upload_buffer.h): it holds nothing until a decoder writes, grows to the byte
// written or the size an upload reads, keeps what was written, reads back zero where nothing was, and has no fixed top.
#include "../fast3d/f3d_upload_buffer.h"
#include <cstdint>
#include <cstdio>

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        failures++;
    }
}
} // namespace

int main()
{
    N64c::TexUploadBuffer buffer;
    check(buffer.Size() == 0, "an unused buffer holds no memory");

    // A small texture: four bytes a texel, written in order.
    for (size_t i = 0; i < 64 * 64 * 4; ++i) buffer[i] = static_cast<uint8_t>(i * 13 + 1);
    check(buffer.Size() >= 64 * 64 * 4, "it grows to the last byte written");
    check(buffer.Size() < 64 * 64 * 4 * 2, "it grows to what was written and not to a fixed size");
    bool kept = true;
    for (size_t i = 0; i < 64 * 64 * 4; ++i) kept = kept && buffer[i] == static_cast<uint8_t>(i * 13 + 1);
    check(kept, "bytes written stay where they were");

    // A larger upload copies the earlier bytes and reads zero past them.
    uint8_t* span = buffer.Span(1024 * 1024 * 4);
    kept = true;
    for (size_t i = 0; i < 64 * 64 * 4; ++i) kept = kept && span[i] == static_cast<uint8_t>(i * 13 + 1);
    check(kept, "growing keeps the bytes decoded so far");
    bool zero = true;
    for (size_t i = 64 * 64 * 4; i < 1024 * 1024 * 4; i += 4099) zero = zero && span[i] == 0;
    check(zero, "bytes nothing wrote read as zero");
    check(buffer.Size() >= 1024 * 1024 * 4, "the span is whole");

    // Any size follows: an 8K by 8K image of four bytes a texel is far above anything fixed.
    const size_t huge = static_cast<size_t>(8192) * 8192 * 4;
    uint8_t* top = buffer.Span(huge);
    top[huge - 1] = 7;
    check(top[huge - 1] == 7 && buffer.Size() >= huge, "an image of any size fits");

    // Asking for less than it holds changes nothing.
    const size_t held = buffer.Size();
    check(buffer.Span(16) == top && buffer.Size() == held, "a smaller request does not shrink or move it");

    if (failures) return 1;
    std::printf("PASS f3d upload buffer\n");
    return 0;
}
