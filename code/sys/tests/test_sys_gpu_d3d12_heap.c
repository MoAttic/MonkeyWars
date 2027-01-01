/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The D3D12 descriptor functions of the pinned SDL3, as cmake/sdl3_d3d12.cmake patched them, over a
 * fake device. The device records every descriptor written outside its heap and every table a draw
 * reads from a heap that is not set. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "test_check.h"

typedef uint32_t Uint32;
typedef uint64_t Uint64;

#define MAX_TEXTURE_SAMPLERS_PER_STAGE 16
#define MAX_UNIFORM_BUFFERS_PER_STAGE 4
#define MAX_VERTEX_BUFFERS 16

typedef enum D3D12_DESCRIPTOR_HEAP_TYPE {
    D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
    D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER
} D3D12_DESCRIPTOR_HEAP_TYPE;

/* The sizes SDL3 gives its shader visible heaps. */
enum { VIEW_COUNT = 65536, SAMPLER_COUNT = 2048, HEAP_SPAN = 1 << 20, HEAPS = 256, ROOTS = 8 };

typedef struct D3D12_CPU_DESCRIPTOR_HANDLE {
    Uint64 ptr;
} D3D12_CPU_DESCRIPTOR_HANDLE;
typedef struct D3D12_GPU_DESCRIPTOR_HANDLE {
    Uint64 ptr;
} D3D12_GPU_DESCRIPTOR_HANDLE;
typedef struct D3D12_VERTEX_BUFFER_VIEW {
    Uint64 BufferLocation;
    Uint32 SizeInBytes, StrideInBytes;
} D3D12_VERTEX_BUFFER_VIEW;

/* A heap's handles start at its number times HEAP_SPAN, with descriptors of size 1. */
typedef struct ID3D12DescriptorHeap {
    Uint32 number;
} ID3D12DescriptorHeap;

typedef struct D3D12DescriptorHeap {
    ID3D12DescriptorHeap *handle;
    Uint32 maxDescriptors, currentDescriptorIndex, descriptorSize;
    D3D12_CPU_DESCRIPTOR_HANDLE descriptorHeapCPUStart;
    D3D12_GPU_DESCRIPTOR_HANDLE descriptorHeapGPUStart;
    ID3D12DescriptorHeap object;
} D3D12DescriptorHeap;

typedef struct D3D12BufferContainer {
    Uint32 size;
} D3D12BufferContainer;
typedef struct D3D12Buffer {
    D3D12BufferContainer *container;
    Uint64 virtualAddress;
} D3D12Buffer;
typedef struct D3D12UniformBuffer {
    D3D12Buffer *buffer;
    Uint32 drawOffset;
} D3D12UniformBuffer;

typedef struct D3D12GraphicsRootSignature {
    Uint32 vertexSamplerRootIndex, vertexSamplerTextureRootIndex, vertexStorageTextureRootIndex,
        vertexStorageBufferRootIndex, fragmentSamplerRootIndex, fragmentSamplerTextureRootIndex,
        fragmentStorageTextureRootIndex, fragmentStorageBufferRootIndex;
    Uint32 vertexUniformBufferRootIndex[MAX_UNIFORM_BUFFERS_PER_STAGE];
    Uint32 fragmentUniformBufferRootIndex[MAX_UNIFORM_BUFFERS_PER_STAGE];
} D3D12GraphicsRootSignature;

typedef struct D3D12GraphicsPipeline {
    struct {
        Uint32 num_vertex_samplers, num_vertex_storage_textures, num_vertex_storage_buffers,
            num_vertex_uniform_buffers;
        Uint32 num_fragment_samplers, num_fragment_storage_textures, num_fragment_storage_buffers,
            num_fragment_uniform_buffers;
    } header;
    D3D12GraphicsRootSignature *rootSignature;
    Uint32 vertexStrides[MAX_VERTEX_BUFFERS];
} D3D12GraphicsPipeline;

typedef struct D3D12Renderer {
    int device;
} D3D12Renderer;

typedef D3D12_CPU_DESCRIPTOR_HANDLE StageHandles[MAX_TEXTURE_SAMPLERS_PER_STAGE];

typedef struct D3D12CommandBuffer {
    D3D12Renderer *renderer;
    int graphicsCommandList;
    D3D12DescriptorHeap *gpuDescriptorHeaps[2];
    D3D12GraphicsPipeline *currentGraphicsPipeline;
    bool needVertexBufferBind, needVertexSamplerBind, needVertexStorageTextureBind,
        needVertexStorageBufferBind;
    bool needVertexUniformBufferBind[MAX_UNIFORM_BUFFERS_PER_STAGE];
    bool needFragmentSamplerBind, needFragmentStorageTextureBind, needFragmentStorageBufferBind;
    bool needFragmentUniformBufferBind[MAX_UNIFORM_BUFFERS_PER_STAGE];
    Uint32 vertexBufferCount;
    D3D12Buffer *vertexBuffers[MAX_VERTEX_BUFFERS];
    Uint32 vertexBufferOffsets[MAX_VERTEX_BUFFERS];
    StageHandles vertexSamplerDescriptorHandles, vertexSamplerTextureDescriptorHandles;
    StageHandles vertexStorageTextureDescriptorHandles, vertexStorageBufferDescriptorHandles;
    StageHandles fragmentSamplerDescriptorHandles, fragmentSamplerTextureDescriptorHandles;
    StageHandles fragmentStorageTextureDescriptorHandles, fragmentStorageBufferDescriptorHandles;
    D3D12UniformBuffer *vertexUniformBuffers[MAX_UNIFORM_BUFFERS_PER_STAGE];
    D3D12UniformBuffer *fragmentUniformBuffers[MAX_UNIFORM_BUFFERS_PER_STAGE];
} D3D12CommandBuffer;

/* What the fake device saw. */
static D3D12DescriptorHeap heaps[HEAPS];
static Uint32 heaps_made;
static Uint32 set_heaps[2];
static Uint64 tables[ROOTS]; /* 0 when unset */

static D3D12DescriptorHeap *
D3D12_INTERNAL_AcquireGPUDescriptorHeapFromPool(D3D12CommandBuffer *commandBuffer,
                                                D3D12_DESCRIPTOR_HEAP_TYPE type) {
    (void)commandBuffer;
    Test_Check(heaps_made < HEAPS, "the fake device has a heap left");
    D3D12DescriptorHeap *heap = &heaps[heaps_made];
    heap->object.number = ++heaps_made;
    heap->handle = &heap->object;
    heap->maxDescriptors = type == D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER ? SAMPLER_COUNT : VIEW_COUNT;
    heap->currentDescriptorIndex = 0;
    heap->descriptorSize = 1;
    heap->descriptorHeapCPUStart.ptr = (Uint64)heap->object.number * HEAP_SPAN;
    heap->descriptorHeapGPUStart.ptr = heap->descriptorHeapCPUStart.ptr;
    return heap;
}

static void set_descriptor_heaps(Uint32 count, ID3D12DescriptorHeap *const *set) {
    Test_Check(count == 2, "both heaps are set together");
    set_heaps[0] = set[0]->number;
    set_heaps[1] = set[1]->number;
    memset(tables, 0, sizeof(tables)); /* a table of a heap that is no longer set is undefined */
}

static void copy_descriptor(D3D12_CPU_DESCRIPTOR_HANDLE to) {
    const Uint64 number = to.ptr / HEAP_SPAN;
    Test_Check(number >= 1 && number <= heaps_made, "a descriptor is written into a heap");
    Test_Check(to.ptr % HEAP_SPAN < heaps[number - 1].maxDescriptors,
               "no descriptor is written past the end of its heap");
}

#define ID3D12GraphicsCommandList_SetDescriptorHeaps(list, count, set)                             \
    set_descriptor_heaps(count, set)
#define ID3D12Device_CopyDescriptorsSimple(device, count, to, from, type)                          \
    ((void)(from), copy_descriptor(to))
#define ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(list, root, table)                \
    (tables[root] = (table).ptr)
#define ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(list, root, address)           \
    ((void)(address))
#define ID3D12GraphicsCommandList_IASetVertexBuffers(list, first, count, views) ((void)(views))

#include "d3d12_descriptors.inc"

static D3D12GraphicsRootSignature roots = {.vertexSamplerRootIndex = 0,
                                           .vertexSamplerTextureRootIndex = 1,
                                           .vertexStorageTextureRootIndex = 2,
                                           .vertexStorageBufferRootIndex = 3,
                                           .fragmentSamplerRootIndex = 4,
                                           .fragmentSamplerTextureRootIndex = 5,
                                           .fragmentStorageTextureRootIndex = 6,
                                           .fragmentStorageBufferRootIndex = 7};

/* Whether a table lies whole in the heap of its kind that is set. */
static bool table_is_set(Uint32 root, Uint32 count, D3D12_DESCRIPTOR_HEAP_TYPE type) {
    const Uint64 table = tables[root];
    return table / HEAP_SPAN == set_heaps[type] &&
           table % HEAP_SPAN + count <= heaps[set_heaps[type] - 1].maxDescriptors;
}

/* Binds what a draw of the pipeline needs, as a render pass does, and checks every table the draw
 * reads. */
static void draw(D3D12CommandBuffer *buffer, D3D12GraphicsPipeline *pipeline) {
    if (buffer->currentGraphicsPipeline != pipeline) {
        buffer->currentGraphicsPipeline = pipeline;
        memset(tables, 0, sizeof(tables)); /* a new root signature unsets them */
        buffer->needVertexStorageBufferBind = buffer->needFragmentStorageBufferBind = true;
    }
    buffer->needFragmentSamplerBind = true; /* the images change with every draw */
    D3D12_INTERNAL_BindGraphicsResources(buffer);
    const Uint32 samplers = pipeline->header.num_fragment_samplers;
    Test_Check(table_is_set(4, samplers, D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER),
               "the samplers of the draw are set");
    Test_Check(table_is_set(5, samplers, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV),
               "the textures of the draw are set");
    if (pipeline->header.num_vertex_storage_buffers)
        Test_Check(table_is_set(3, pipeline->header.num_vertex_storage_buffers,
                                D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV),
                   "the vertex storage of the draw is set");
    if (pipeline->header.num_fragment_storage_buffers)
        Test_Check(table_is_set(7, pipeline->header.num_fragment_storage_buffers,
                                D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV),
                   "the fragment storage of the draw is set");
}

int main(void) {
    static D3D12Renderer renderer;
    /* The game's shapes: a shadow draw binds one image, a mesh draw eight and the lighting arrays.
     */
    static D3D12GraphicsPipeline shadow = {.header = {.num_fragment_samplers = 1},
                                           .rootSignature = &roots};
    static D3D12GraphicsPipeline mesh = {.header = {.num_vertex_storage_buffers = 1,
                                                    .num_fragment_samplers = 8,
                                                    .num_fragment_storage_buffers = 2},
                                         .rootSignature = &roots};
    /* Every offset of the first mesh draw against the end of the sampler heap. */
    for (Uint32 shadows = 1; shadows <= 8; ++shadows) {
        D3D12CommandBuffer buffer = {.renderer = &renderer};
        for (Uint32 i = 0; i < MAX_TEXTURE_SAMPLERS_PER_STAGE; ++i) {
            buffer.fragmentSamplerDescriptorHandles[i].ptr = 1;
            buffer.fragmentSamplerTextureDescriptorHandles[i].ptr = 1;
            buffer.vertexStorageBufferDescriptorHandles[i].ptr = 1;
            buffer.fragmentStorageBufferDescriptorHandles[i].ptr = 1;
        }
        heaps_made = 0;
        for (Uint32 i = 0; i < shadows; ++i)
            draw(&buffer, &shadow);
        for (Uint32 i = 0; i < 3u * SAMPLER_COUNT / 8u; ++i)
            draw(&buffer, &mesh);
        Test_Check(heaps_made >= 6, "the draws crossed the end of the sampler heap");
    }
    return 0;
}
