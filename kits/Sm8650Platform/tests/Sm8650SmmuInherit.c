/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Host fixture for Sm8650SmmuInherit.c against a register model:
 *
 *   gcc -std=c11 -Wall -Wextra -Werror -Ikits/Sm8650Platform \
 *       kits/Sm8650Platform/tests/Sm8650SmmuInherit.c \
 *       kits/Sm8650Platform/Sm8650SmmuInherit.c -o out/SmmuInherit
 *   out/SmmuInherit
 */
#include "Sm8650SmmuInherit.h"

#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REGS (0x20000u / 4u)

static uint32_t gRegs[REGS];

static uint32_t modelRead(void *context, uint32_t offset)
{
    (void)context;
    assert((offset & 3u) == 0 && offset / 4u < REGS);
    return gRegs[offset / 4u];
}

static void put(uint32_t offset, uint32_t value) { gRegs[offset / 4u] = value; }

/* One firmware stream 0x60 -> bank 2, identity context, 16 pages, 48-bit input. */
static void reset(void)
{
    memset(gRegs, 0, sizeof(gRegs));
    put(0x20, (1u << 27) | 1u);            /* stage 2 present, one SMR group */
    put(0x24, (3u << 28) | 8u);            /* 16 table pages, 8 context banks */
    put(0x28, (5u << 8) | (5u << 4) | 5u); /* three 48-bit input sizes */
    put(0x800, 0x80000000u | 0x60u);       /* SMR: enabled, stream 0x60, no mask */
    put(0xc00, 2u);                        /* S2CR: context bank 2 */
    put(0x1000 + 4u * 2u, 0x10000u);       /* CBAR: stage 1 off, stage 2 bypass */
    put(0x1800 + 4u * 2u, 1u);             /* CBA2R: 64-bit input */
    put((16u + 2u) * 4096u, 0u);           /* SCTLR: disabled means identity */
}

int main(void)
{
    const struct sm8650_smmu_inherit_io io = {NULL, modelRead};
    struct sm8650_smmu_inherit plan;

    /* The input-size encoding is the one arm_smmu_id_size_to_bits() uses. */
    {
        const int expect[] = {32, 36, 40, 42, 44, 48, 0, 0};
        for (unsigned encoded = 0; encoded < 8; ++encoded)
            assert(sm8650_smmu_address_bits(encoded) == expect[encoded]);
    }

    /* Identity context: stage 1 off, stage 2 bypass, 64-bit. */
    assert(sm8650_smmu_identity_context(0x10000u, 1u, 0u));
    assert(!sm8650_smmu_identity_context(0x20000u, 1u, 0u));
    assert(!sm8650_smmu_identity_context(0x10000u, 0u, 0u));
    assert(!sm8650_smmu_identity_context(0x10000u, 1u, 1u));

    /* The firmware stream is accepted and reported verbatim. */
    {
        reset();
        memset(&plan, 0, sizeof(plan));
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x108000000ULL, 32768u, &plan) == 0);
        assert(plan.reuse && plan.slot == 0 && plan.bank == 2 && plan.pages == 16);
        assert(plan.smr == (0x80000000u | 0x60u) && plan.s2cr == 2u);
    }

    /* A different stream has nothing to inherit. */
    {
        reset();
        assert(sm8650_smmu_inherit_stream(&io, 0x61, 0x108000000ULL, 32768u, &plan) == -ENOENT);
    }

    /* A non-identity context is refused rather than reinterpreted. */
    {
        reset();
        put(0x1000 + 4u * 2u, 0x20000u);
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x108000000ULL, 32768u, &plan) == -EEXIST);
    }

    /* A masked match is not the form this function can promise. */
    {
        reset();
        put(0x800, 0x80000000u | 0x60u | (0x7fu << 16));
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x108000000ULL, 32768u, &plan) == -EEXIST);
    }

    /* The buffer has to fit the input size the firmware advertises. */
    {
        reset();
        put(0x28, 0u); /* 32-bit input sizes */
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x100000000ULL, 4096u, &plan) == -ERANGE);
    }

    /* A disabled SMMU has no stream to inherit. */
    {
        reset();
        put(0, 1u);
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x108000000ULL, 32768u, &plan) == -ENOTSUP);
    }

    /* More table pages than the window holds is a hard refusal. */
    {
        reset();
        put(0x24, (7u << 28) | 8u);
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x108000000ULL, 32768u, &plan) == -ERANGE);
    }

    /* Arguments and an empty range are rejected before any read matters. */
    {
        struct sm8650_smmu_inherit other;
        reset();
        assert(sm8650_smmu_inherit_stream(NULL, 0x60, 0x1000u, 4096u, &plan) == -EINVAL);
        assert(sm8650_smmu_inherit_stream(&io, 0x60, 0x1000u, 0u, &other) == -EINVAL);
    }

    puts("PASS SM8650 SMMU inherited-stream acceptance and refusals");
    return 0;
}
