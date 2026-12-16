/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#ifndef SM8650_GPU_H
#define SM8650_GPU_H
#include <stdint.h>
/* Shared hardware facts for the SM8650 Adreno 750. Keep board power windows,
 * firmware selection and display geometry in the device repository. */
enum {
    Sm8650GpuChipId = 0x43051401u,
    Sm8650GpuGmemBytes = 3u << 20,
    Sm8650GpuUbwcVersion = 4u,
    Sm8650GpuUbwcHighestBankBit = 16u,
    Sm8650GpuUbwcSwizzle = 6u,       /* levels 2 and 3 */
    Sm8650GpuUbwcMacrotileMode = 1u  /* eight-channel macrotiles */
};
#define SM8650_GPU_GMEM_BASE UINT64_C(0x0000000001000000)
#define SM8650_GPU_UCHE_TRAP_BASE UINT64_C(0x0001fffffffff000)
#endif
