/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scratch image Fast3D decodes a texture into before it uploads it. Upstream allocates the largest image the GL could
 * ever take (8192 x 8192 x 4 bytes) once at start. This one holds only what the textures drawn so far needed: it grows,
 * zero filled, to the end of the byte a decoder writes or the size an upload reads, and never shrinks. */
#ifndef N64C_F3D_UPLOAD_BUFFER_H
#define N64C_F3D_UPLOAD_BUFFER_H

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace N64c {

class TexUploadBuffer {
public:
    TexUploadBuffer() = default;
    TexUploadBuffer(const TexUploadBuffer&) = delete;
    TexUploadBuffer& operator=(const TexUploadBuffer&) = delete;
    ~TexUploadBuffer() { std::free(data_); }

    /* The byte at index, growing the buffer to hold it. */
    uint8_t& operator[](size_t index)
    {
        if (index >= size_) Grow(index + 1);
        return data_[index];
    }

    /* The first bytes of the buffer, grown to hold that many. */
    uint8_t* Span(size_t bytes)
    {
        if (bytes > size_) Grow(bytes);
        return data_;
    }

    size_t Size() const { return size_; }

private:
    void Grow(size_t bytes)
    {
        /* A fresh calloc'd block is untouched zero pages, so the part never written costs no memory. A quarter more than
         * asked, rounded to a page, keeps a run of slightly larger textures from copying every time. */
        const size_t page = 4096;
        size_t want = bytes + bytes / 4;
        want = (want + page - 1) / page * page;
        uint8_t* grown = static_cast<uint8_t*>(std::calloc(want, 1));
        if (!grown) std::abort();
        if (data_) std::memcpy(grown, data_, size_);
        std::free(data_);
        data_ = grown;
        size_ = want;
    }

    uint8_t* data_ = nullptr;
    size_t size_ = 0;
};

} // namespace N64c

#endif
