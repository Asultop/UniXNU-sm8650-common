/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* SM8650 MDSS/DPU/DSI register catalogue.
 *
 * Block offsets inside the MDSS window and inside the DSI0 window, the MDP
 * hardware version word, and the interface bitmap a single link publishes. The
 * values are read from the NX769J vendor device tree and from a board port that
 * drives the same DPU on hardware; each line names its source.
 *
 * Nothing here is panel geometry. A board supplies its own mode: width, height,
 * porch, stride and the buffer base stay in the board repository. Header-only
 * and dependency-free so both a C register model and a C++ unit can consume it.
 */
#ifndef SM8650_MDSS_H
#define SM8650_MDSS_H
#include <stdint.h>

/* docs/official-board-hardware.md: qcom,mdss_mdp@ae00000 is 0xae00000/0x84000
 * and qcom,mdss_dsi_ctrl0@ae94000 is 0xae94000/0x1000. */
#define SM8650_MDSS_BASE 0x0ae00000ULL
#define SM8650_MDSS_SIZE 0x00084000ULL
#define SM8650_DSI0_BASE 0x0ae94000ULL
#define SM8650_DSI0_SIZE 0x00001000ULL

/* Display clock/power windows. The vendor DTB gives GCC 0x100000/0x1f4200,
 * its display AHB CBCR at +0x27004, DISP_CC 0xaf00000/0x10000 and the MDSS
 * core GDSC at +0x9000. Both MDSS GDSC nodes set qcom,support-cfg-gdscr, so
 * the power-up-complete status is the CFG_GDSCR word at GDSCR + 0x4. */
#define SM8650_MDSS_GCC_BASE 0x00100000ULL
#define SM8650_MDSS_GCC_SIZE 0x001f4200ULL
#define SM8650_GCC_DISP_AHB 0x00027004u
#define SM8650_DISP_CC_BASE 0x0af00000ULL
#define SM8650_DISP_CC_SIZE 0x00010000ULL
#define SM8650_DISP_CC_MDSS_CORE_GDSCR 0x00009004u

/* CBCR and CFG_GDSCR fields used by the read-only display handoff gate. */
static inline int sm8650_mdss_ahb_live(uint32_t value)
{
    // CBCR bit 31 qualifies the field, bit 1 is HWCG and bit 2 is ARES.
    // NX789J hakios_dada_dpu.c treats bit 1 as the live hardware gate.
    return value != 0xffffffffu && (value & (1u << 0)) != 0u &&
           (!(value & (1u << 31)) || (value & (1u << 1)) != 0u);
}

static inline int sm8650_mdss_core_live(uint32_t value)
{
    return value != 0xffffffffu && (value & (3u << 15)) == (1u << 16);
}

/* The prior implementation's two power checks were ordered. Keep the same
 * pair explicit so a caller can report which side is not live. */
static inline int sm8650_mdss_power_live(uint32_t ahb, uint32_t gdscr)
{
    return sm8650_mdss_ahb_live(ahb) && sm8650_mdss_core_live(gdscr);
}

struct sm8650_mdss_layout {
    /* Block bases inside the MDSS window, and their per-instance strides. */
    uint32_t ctl, ctl_stride;    /* PadDpuScanout.inc:933, 1003 */
    uint32_t vig, vig_stride;    /* PadDpuScanout.inc:845 */
    uint32_t lm, lm_stride;      /* PadDpuScanout.inc:847 */
    uint32_t intf, intf_stride;  /* PadDpuScanout.inc:922, 1017 */
    /* CTL block: flush, interface bitmap, fetch-pipe bitmap, DSC bitmap. */
    uint32_t ctl_flush;          /* +0x018, PadDpuScanout.inc:922, 1485 */
    uint32_t ctl_intf;           /* +0x0f4, PadDpuScanout.inc:920 */
    uint32_t ctl_fetch;          /* +0x0fc, PadDpuScanout.inc:921; per pipe 1 << (16 + i) */
    uint32_t ctl_dsc;            /* +0x0e8, PadDpuScanout.inc:921 */
    /* CTL_FLUSH has one latch bit per fetch pipe. The fetch bitmap at +0x0fc
     * uses bits 16+i; the flush bits are the firmware's pipe mask (0,1,2,18). */
    uint32_t ctl_flush_bit[4];
    /* Per-pipe fetch block: size, origin, base, stride, format, pattern. */
    uint32_t vig_sz, vig_sxy, vig_adr, vig_str, vig_fmt, vig_pat; /* :930-932 */
    uint32_t lm_op;              /* +0x00, PadDpuScanout.inc:962 */
    /* Interface block: enable, frame total, counter enable, frame and line. */
    uint32_t intf_enable;        /* +0x000, PadDpuScanout.inc:922 */
    uint32_t intf_total;         /* +0x00c, PadDpuScanout.inc:1000, 1048 */
    uint32_t intf_count;         /* +0x0a8, the counter enable before a frame read */
    uint32_t intf_frame;         /* +0x0ac, PadDpuScanout.inc:1044, 1719 */
    uint32_t intf_line;          /* +0x0b0, PadDpuScanout.inc:2068 */
    /* DSI0 window. */
    uint32_t dsi_ctrl;           /* +0x004, docs/official-panel-transport.md:57 */
    /* Content, not offsets. */
    uint32_t mdp_version;        /* MDP_HW_VERSION offset, +0x000 (PadDpuScanout.inc:920) */
    uint32_t mdp_id;             /* the MDP_HW_VERSION value a live block reads back */
    uint32_t intf_enabled;       /* the value a live interface reads back */
    uint32_t dsi_ctrl_mask;      /* controller enable bit 0, command enable bit 2 */
    uint32_t interfaces;         /* MDP interfaces on this SoC */
    uint32_t intf_bit[2];        /* the bitmap bits of interface 0 and 1 */
};

/* The SM8650 values. A caller fills its own register map from this and keeps
 * its panel mode separate. intf_bit is the derived half of a measured pair: the
 * reference drives both interface windows, so the split between them is not yet
 * confirmed on a single-link board. */
static inline struct sm8650_mdss_layout sm8650_mdss(void)
{
    /* Every field below is assigned, so no initializer is needed and the header
     * stays valid in both C and C++ under -Werror. */
    struct sm8650_mdss_layout l;
    l.ctl = 0x16000u; l.ctl_stride = 0x1000u;
    l.vig = 0x5000u;  l.vig_stride = 0x2000u;
    l.lm = 0x45000u;  l.lm_stride = 0x1000u;
    l.intf = 0x36000u; l.intf_stride = 0x1000u;
    l.ctl_flush = 0x018u;
    l.ctl_intf = 0x0f4u;
    l.ctl_fetch = 0x0fcu;
    l.ctl_dsc = 0x0e8u;
    l.ctl_flush_bit[0] = 1u << 0;
    l.ctl_flush_bit[1] = 1u << 1;
    l.ctl_flush_bit[2] = 1u << 2;
    l.ctl_flush_bit[3] = 1u << 18;
    l.vig_sz = 0x00u;
    l.vig_sxy = 0x08u;
    l.vig_adr = 0x14u;
    l.vig_str = 0x24u;
    l.vig_fmt = 0x30u;
    l.vig_pat = 0x34u;
    l.lm_op = 0x00u;
    l.intf_enable = 0x000u;
    l.intf_total = 0x00cu;
    l.intf_count = 0x0a8u;
    l.intf_frame = 0x0acu;
    l.intf_line = 0x0b0u;
    l.dsi_ctrl = 0x004u;
    l.mdp_version = 0x000u;
    l.mdp_id = 0xa0000000u;
    l.intf_enabled = 1u;
    l.dsi_ctrl_mask = 0x5u;
    l.interfaces = 2u;
    l.intf_bit[0] = 0x2u;
    l.intf_bit[1] = 0x4u;
    return l;
}

#endif
