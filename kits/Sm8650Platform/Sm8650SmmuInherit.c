/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "Sm8650SmmuInherit.h"

#include <errno.h>

#define IDR0 0x20u
#define IDR1 0x24u
#define IDR2 0x28u
#define SMR_BASE 0x800u
#define S2CR_BASE 0xc00u
#define CBAR_BASE 0x1000u
#define CBA2R_BASE 0x1800u

int sm8650_smmu_address_bits(unsigned encoded)
{
    switch (encoded & 7u) {
    case 0: return 32;
    case 1: return 36;
    case 2: return 40;
    case 3: return 42;
    case 4: return 44;
    case 5: return 48;
    default: return 0;
    }
}

bool sm8650_smmu_identity_context(uint32_t cbar, uint32_t cba2r, uint32_t sctlr)
{
    return (cbar & 0x30000u) == 0x10000u && (cba2r & 1u) && !(sctlr & 1u);
}

int sm8650_smmu_inherit_stream(const struct sm8650_smmu_inherit_io *io, uint16_t stream,
                               uint64_t dma, uint64_t bytes, struct sm8650_smmu_inherit *out)
{
    if (!io || !io->read || !out || !bytes) return -EINVAL;
    /* A disabled SMMU has no stream to inherit. */
    if (io->read(io->context, 0) & 0x9u) return -ENOTSUP;

    const uint32_t id0 = io->read(io->context, IDR0);
    const uint32_t id1 = io->read(io->context, IDR1);
    const uint32_t id2 = io->read(io->context, IDR2);
    const unsigned banks = id1 & 255u;
    const unsigned pages = 1u << (((id1 >> 28) & 7u) + 1);
    /* Bit 27 of IDR0 says stage 2 exists, bit 31 of IDR1 that the SMMU is not
     * already in a faulted state, and the tables have to fit the window. */
    if (!(id0 & (1u << 27)) || (id1 & (1u << 31))) return -ENOTSUP;
    if (!banks || (pages + banks) * 4096u > SM8650_SMMU_INHERIT_MAX_TABLE_BYTES) return -ERANGE;

    /* Every input-size field the firmware publishes has to cover the buffer. */
    for (unsigned shift = 0; shift <= 8; shift += 4) {
        const int bits = sm8650_smmu_address_bits((id2 >> shift) & 15u);
        if (!bits) return -ENOTSUP;
        if (dma >= (1ULL << bits) || bytes > (1ULL << bits) - dma) return -ERANGE;
    }

    const unsigned groups = (id0 & 255u) && (id0 & 255u) < SM8650_SMMU_INHERIT_MAX_GROUPS
                                ? (id0 & 255u)
                                : (id0 & 255u) ? SM8650_SMMU_INHERIT_MAX_GROUPS : 0u;
    if (!groups) return -ENOTSUP;

    struct sm8650_smmu_inherit found;
    found.reuse = false;
    for (unsigned index = 0; index < groups; ++index) {
        const uint32_t smr = io->read(io->context, SMR_BASE + 4u * index);
        const uint32_t mask = (smr >> 16) & 0x7fffu;
        if (!(smr & 0x80000000u) || ((smr ^ stream) & 0xffffu & ~mask)) continue;
        /* A masked match or a second entry for the same stream is not the form
         * this function can promise, so it refuses instead of guessing. */
        if (found.reuse || smr != (0x80000000u | stream)) return -EEXIST;

        const uint32_t s2cr = io->read(io->context, S2CR_BASE + 4u * index);
        const unsigned bank = s2cr & 255u;
        if ((s2cr & ~255u) || bank >= banks) return -EEXIST;
        if (!sm8650_smmu_identity_context(io->read(io->context, CBAR_BASE + 4u * bank),
                                         io->read(io->context, CBA2R_BASE + 4u * bank),
                                         io->read(io->context, (pages + bank) * 4096u)))
            return -EEXIST;

        found.slot = index;
        found.bank = bank;
        found.pages = pages;
        found.smr = smr;
        found.s2cr = s2cr;
        found.reuse = true;
    }
    if (!found.reuse) return -ENOENT;
    *out = found;
    return 0;
}
