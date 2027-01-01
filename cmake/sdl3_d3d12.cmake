# SPDX-License-Identifier: GPL-3.0-or-later
# Build tree fix for the D3D12 backend of the pinned SDL3. Pure CMake: no script and no shell.
#
#   rage_patch_sdl3_d3d12(TARGET <sdl_target> SOURCE_DIR <sdl_source_dir> BINARY_DIR <dir>)
#
# SDL3 writes the descriptor tables of a draw one after the other into a shader visible heap, and takes new heaps only when
# the heap in use is exactly full. A table that starts below the end and is longer than the room left is written past the
# end: an access violation in D3D12Core. The sampler heap holds 2048, so a command buffer that mixes draws of 1 and of 8
# samplers reaches it. Taking new heaps between two tables of one draw also leaves the first table in a heap that is no
# longer set. The patched translation unit takes room for all tables of a draw before it writes the first one, binds every
# table again when it takes new heaps, and never starts a write that does not fit.
#
# Writes <dir>/SDL_gpu_d3d12.c, which takes the place of the original in the target where the target compiles it, and
# <dir>/d3d12_descriptors.inc, the patched functions alone, which code/sys/tests/test_sys_gpu_d3d12_heap.c compiles and
# runs. The SDL sources stay untouched. Stops the configure when the pinned SDL changed the code.

include_guard(GLOBAL)

# Replaces the one occurrence of <old> in the text of <code_var>.
function(rage_replace_once code_var old new)
    string(FIND "${${code_var}}" "${old}" first_match)
    string(FIND "${${code_var}}" "${old}" last_match REVERSE)
    if(first_match EQUAL -1 OR NOT first_match EQUAL last_match)
        message(FATAL_ERROR "rage_patch_sdl3_d3d12: the pinned SDL3 D3D12 descriptor code changed. "
            "Fix: review cmake/sdl3_d3d12.cmake against this SDL3 pin. Missing or repeated:\n${old}")
    endif()
    string(REPLACE "${old}" "${new}" patched "${${code_var}}")
    set(${code_var} "${patched}" PARENT_SCOPE)
endfunction()

function(rage_patch_sdl3_d3d12)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "TARGET;SOURCE_DIR;BINARY_DIR" "")
    set(original "${arg_SOURCE_DIR}/src/gpu/d3d12/SDL_gpu_d3d12.c")
    set(patched_source "${arg_BINARY_DIR}/SDL_gpu_d3d12.c")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${original}")
    file(READ "${original}" code)

    rage_replace_once(code
        "currentDescriptorIndex >= commandBuffer->gpuDescriptorHeaps[heapType]->maxDescriptors) {"
        "currentDescriptorIndex + resourceHandleCount > commandBuffer->gpuDescriptorHeaps[heapType]->maxDescriptors) {")

    set(bind_graphics "static void D3D12_INTERNAL_BindGraphicsResources(")
    set(reserve [=[/* Takes new heaps when the tables of one draw do not all fit in the heaps in use. A table is only valid while its heap is
 * set, so new heaps bind every table again. */
static void D3D12_INTERNAL_ReserveGraphicsDescriptors(D3D12CommandBuffer *commandBuffer)
{
    D3D12GraphicsPipeline *pipeline = commandBuffer->currentGraphicsPipeline;
    Uint32 samplers = pipeline->header.num_vertex_samplers + pipeline->header.num_fragment_samplers;
    Uint32 views = samplers +
                   pipeline->header.num_vertex_storage_textures + pipeline->header.num_vertex_storage_buffers +
                   pipeline->header.num_fragment_storage_textures + pipeline->header.num_fragment_storage_buffers;
    D3D12DescriptorHeap *viewHeap = commandBuffer->gpuDescriptorHeaps[D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV];
    D3D12DescriptorHeap *samplerHeap = commandBuffer->gpuDescriptorHeaps[D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER];

    if (viewHeap->currentDescriptorIndex + views <= viewHeap->maxDescriptors &&
        samplerHeap->currentDescriptorIndex + samplers <= samplerHeap->maxDescriptors) {
        return;
    }

    D3D12_INTERNAL_SetGPUDescriptorHeaps(commandBuffer);
    commandBuffer->needVertexSamplerBind = true;
    commandBuffer->needVertexStorageTextureBind = true;
    commandBuffer->needVertexStorageBufferBind = true;
    commandBuffer->needFragmentSamplerBind = true;
    commandBuffer->needFragmentStorageTextureBind = true;
    commandBuffer->needFragmentStorageBufferBind = true;
}

]=])
    rage_replace_once(code "${bind_graphics}" "${reserve}${bind_graphics}")

    set(before_tables [=[    D3D12_GPU_DESCRIPTOR_HANDLE gpuDescriptorHandle;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferViews[MAX_VERTEX_BUFFERS];
]=])
    rage_replace_once(code "${before_tables}"
        "${before_tables}\n    D3D12_INTERNAL_ReserveGraphicsDescriptors(commandBuffer);\n")

    # The functions from the one that sets the heaps to the end of the one that binds the resources of a draw.
    string(FIND "${code}" "static void D3D12_INTERNAL_SetGPUDescriptorHeaps(D3D12CommandBuffer *commandBuffer)\n{" start)
    string(FIND "${code}" "${bind_graphics}" last_function)
    if(start EQUAL -1 OR last_function LESS start)
        message(FATAL_ERROR "rage_patch_sdl3_d3d12: the pinned SDL3 D3D12 descriptor functions moved. Source: ${original}")
    endif()
    string(SUBSTRING "${code}" ${last_function} -1 tail)
    string(FIND "${tail}" "\n}\n" tail_end)
    math(EXPR length "${last_function} - ${start} + ${tail_end} + 3")
    string(SUBSTRING "${code}" ${start} ${length} excerpt)

    file(CONFIGURE OUTPUT "${arg_BINARY_DIR}/d3d12_descriptors.inc" CONTENT "@excerpt@" @ONLY)
    file(CONFIGURE OUTPUT "${patched_source}" CONTENT "@code@" @ONLY)

    get_target_property(sources ${arg_TARGET} SOURCES)
    get_target_property(target_source_dir ${arg_TARGET} SOURCE_DIR)
    set(index 0)
    foreach(entry IN LISTS sources)
        if(NOT entry MATCHES "^\\$<")
            get_filename_component(entry "${entry}" ABSOLUTE BASE_DIR "${target_source_dir}")
            if(entry STREQUAL original)
                # The relative includes of the original resolve from its own folder.
                set_property(SOURCE "${patched_source}" TARGET_DIRECTORY ${arg_TARGET}
                    PROPERTY INCLUDE_DIRECTORIES "${arg_SOURCE_DIR}/src/gpu/d3d12")
                list(REMOVE_AT sources ${index})
                list(INSERT sources ${index} "${patched_source}")
                set_property(TARGET ${arg_TARGET} PROPERTY SOURCES "${sources}")
                return()
            endif()
        endif()
        math(EXPR index "${index} + 1")
    endforeach()
    if(WIN32)
        message(FATAL_ERROR "rage_patch_sdl3_d3d12: ${arg_TARGET} does not compile ${original}")
    endif()
endfunction()
