/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Accept a stream that the boot firmware already installed in the SM8650
 * apps SMMU (0x15000000, qcom,qsmmu-v500 / SMMU-500), instead of overwriting
 * it. Only the legacy stream-match/context layout the firmware leaves behind
 * is interpreted, and only when it is an identity context: stage 1 disabled,
 * stage 2 bypass, 64-bit input addresses.
 *
 * The rules come from a board port that reads them on hardware before it
 * derives its own DMA window. A board that wants to share the firmware's
 * translation for its own buffer can call this first: a success means every
 * byte of the range is already mapped through a context this OS can keep using,
 * and no register has to be written.
 *
 * Read-only: nothing here writes an SMMU register. Returns 0 on success, or a
 * negative errno-style value: -EINVAL arguments, -ENOTSUP an SMMU this does not
 * recognise, -EEXIST the firmware stream is not the simple form below, -ERANGE
 * the buffer is outside the addressable window or the tables are too large.
 */
#ifndef SM8650_SMMU_INHERIT_H
#define SM8650_SMMU_INHERIT_H
#include <stdbool.h>
#include <stdint.h>

/* The firmware leaves at most this many SMR groups on the UFS/QSPI style
 * configuration; the field itself is 8 bits. */
#define SM8650_SMMU_INHERIT_MAX_GROUPS 128u
/* SMMU-500 CBAR/CBA2R/SCTLR window and the largest table footprint the caller
 * may hand to the identity context. */
#define SM8650_SMMU_INHERIT_MAX_TABLE_BYTES 0xd0000u

struct sm8650_smmu_inherit_io {
    void *context;
    uint32_t (*read)(void *context, uint32_t offset);
};

struct sm8650_smmu_inherit {
    unsigned slot;    /* SMR index */
    unsigned bank;    /* context bank */
    unsigned pages;   /* translation-table pages the bank was built with */
    uint32_t smr;     /* SMR value the firmware left */
    uint32_t s2cr;    /* S2CR value the firmware left */
    bool reuse;
};

/* Encoding of IDR2's input-size fields, as arm_smmu_id_size_to_bits() maps
 * them: 0 is 32 bits and 6/7 are reserved and therefore unusable. */
int sm8650_smmu_address_bits(unsigned encoded);

/* Stage 1 disabled, stage 2 bypass, 64-bit input addresses. */
bool sm8650_smmu_identity_context(uint32_t cbar, uint32_t cba2r, uint32_t sctlr);

/* Interprets the firmware's stream. out is written only on success. */
int sm8650_smmu_inherit_stream(const struct sm8650_smmu_inherit_io *, uint16_t stream,
                               uint64_t dma, uint64_t bytes, struct sm8650_smmu_inherit *out);

#endif
