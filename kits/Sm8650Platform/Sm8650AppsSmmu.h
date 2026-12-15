/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* A translating domain on the firmware-managed apps SMMU (0x15000000) for
 * masters with several stream IDs: a free context bank, an ASID no enabled
 * bank uses and one free stream-match slot per SID. The rules are the ones
 * validated by Sm8550AppsSmmu.c; for SM8650 the apps SMMU window
 * 0x15000000/0x100000 and compatible qcom,qsmmu-v500 are confirmed by the
 * Official NX769J vendor_boot DTB (Pineapple v2 SoC, DTB index 2, SHA-256
 * cf6d934481ab63ccbd9c59c65f0cce95e4fa7e824de6c7627eee82bc7fdb5d01).
 * The caller programs and enables the bank, holds sm8650_apps_smmu_lock from
 * pick through route, and keeps the master idle. Page tables are the caller's
 * (ArmSmmu4KLive). */
#ifndef SM8650_APPS_SMMU_H
#define SM8650_APPS_SMMU_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SM8650_APPS_SMMU_BASE 0x15000000ULL
#define SM8650_APPS_SMMU_SIZE 0x00100000ULL
#define SM8650_APPS_SMMU_MAX_STREAMS 8u

struct sm8650_apps_smmu_io {
    void *context;
    uint32_t (*read)(void *context, uint32_t offset);
    void (*write)(void *context, uint32_t offset, uint32_t value);   /* completes the store */
};
struct sm8650_apps_smmu_domain {
    unsigned bank, asid, pages, count;
    unsigned slots[SM8650_APPS_SMMU_MAX_STREAMS];
    uint16_t sids[SM8650_APPS_SMMU_MAX_STREAMS];
    uint32_t id0, id1, id2;
    /* exhausted: 1 stream slots, 2 context banks, 3 ASIDs */
    unsigned free_slots, unused_banks, exhausted;
    bool routed;
};
/* Chooses the bank, ASID and slots. Errno-style: -EINVAL arguments, -ENOTSUP
 * an SMMU this does not drive, -EBUSY a SID already routed, -ENOSPC nothing
 * free. Nothing is written. */
int sm8650_apps_smmu_pick(const struct sm8650_apps_smmu_io *, const uint16_t *sids, unsigned count, struct sm8650_apps_smmu_domain *);
/* Routes every SID to the bank (S2CR before SMR, each read back); on a
 * mismatch the slots written so far fault again. */
int sm8650_apps_smmu_route(const struct sm8650_apps_smmu_io *, struct sm8650_apps_smmu_domain *);
/* The SIDs fault again and their slots are free. The bank is the caller's to
 * disable. */
void sm8650_apps_smmu_unroute(const struct sm8650_apps_smmu_io *, struct sm8650_apps_smmu_domain *);
#ifdef __cplusplus
}
#endif
#endif
