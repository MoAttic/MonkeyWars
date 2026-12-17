#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OSTASK_T_H
#define COMMON_OSTASK_T_H
#include "TYPES.H"

struct OSTask_t;
struct OSTask_t {
    u32 type;
    u32 flags;
    GUEST_FIELD(u64 *) ucode_boot;
    u32 ucode_boot_size;
    GUEST_FIELD(u64 *) ucode;
    u32 ucode_size;
    GUEST_FIELD(u64 *) ucode_data;
    u32 ucode_data_size;
    GUEST_FIELD(u64 *) dram_stack;
    u32 dram_stack_size;
    GUEST_FIELD(u64 *) output_buff;
    GUEST_FIELD(u64 *) output_buff_size;
    GUEST_FIELD(u64 *) data_ptr;
    u32 data_size;
    GUEST_FIELD(u64 *) yield_data_ptr;
    u32 yield_data_size;
};


struct OSTask_t;
typedef struct OSTask_t OSTask_t;

union OSTask;
union OSTask {
    OSTask_t t;
    long long force_structure_alignment;
};

union OSTask;
typedef union OSTask OSTask;


/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OSTASK_T_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OSTASK_T_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
