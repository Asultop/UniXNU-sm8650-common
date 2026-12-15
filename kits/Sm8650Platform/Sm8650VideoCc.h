/* SPDX-License-Identifier: GPL-2.0-only */
/* SM8650 video clock controller (videocc at 0xaaf0000) and the GCC video branches the VPU needs: the two Lucid OLE PLLs, the MVS0
 * root, the MVS0C and MVS0 power domains, the branch clocks and the bus reset. Ported from the validated SM8550 kit and matched to
 * the SM8650 data in Linux drivers/clk/qcom/videocc-sm8550.c (source pin
 * 741be8d29b7ed4f9410ff8e70589e93b816f150a): SM8650 MVS0 rates, PLL1 default 840 MHz, and VIDEO_CC_SLEEP_CLK at 0x8150. The
 * Official NX769J vendor_boot DTB (Pineapple v2 SoC, DTB index 2) gives videocc 0xaaf0000/0x10000 and GCC 0x100000/0x1f4200.
 * Register access goes through callbacks, so host tests run the same code against a register model. */
#ifndef SM8650_VIDEO_CC_H
#define SM8650_VIDEO_CC_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SM8650_GCC_BASE 0x00100000ULL
#define SM8650_GCC_SIZE 0x001f4200ULL
#define SM8650_VIDEO_CC_BASE 0x0aaf0000ULL
#define SM8650_VIDEO_CC_SIZE 0x00010000ULL

/* Offsets of one window each: GCC from SM8650_GCC_BASE, videocc from SM8650_VIDEO_CC_BASE. */
enum sm8650_video_cc_window {Sm8650VideoGcc = 0, Sm8650VideoCc = 1};
struct sm8650_video_cc_io {
    void *context;
    uint32_t (*read)(void *context, enum sm8650_video_cc_window window, uint32_t offset);
    void (*write)(void *context, enum sm8650_video_cc_window window, uint32_t offset, uint32_t value);  /* completes the store */
    void (*delay_us)(void *context, unsigned us);
};

/* The step that failed, for the caller's diagnostics. */
enum sm8650_video_cc_step {
    Sm8650VideoStepNone = 0,
    Sm8650VideoStepPll0Lock, Sm8650VideoStepPll1Lock, Sm8650VideoStepRcg, Sm8650VideoStepMvs0cGdsc,
    Sm8650VideoStepMvs0Gdsc, Sm8650VideoStepAxiClock, Sm8650VideoStepCtrlClock, Sm8650VideoStepHwClock,
    Sm8650VideoStepRate, Sm8650VideoStepHwMode,
};
struct sm8650_video_cc_state {
    bool configured;        /* the PLLs were configured and the always-on branches turned on */
    bool controller_on;     /* MVS0C domain, bus reset pulsed, AXI and controller clocks */
    bool hardware_on;       /* MVS0 domain and core clock */
    uint32_t mvs0_hz;       /* the MVS0 root rate programmed */
    uint32_t mvs0_div;      /* the fixed MVS0 core divider read back (divide-by value) */
    uint32_t mvs0c_div;     /* the fixed MVS0C controller divider read back (divide-by value) */
    uint32_t failed_step;   /* enum sm8650_video_cc_step */
    uint32_t failed_value;  /* the register value at the failure */
};

/* The rates of the MVS0 root from PLL0 (ftbl_video_cc_mvs0_clk_src_sm8650 in videocc-sm8550.c). The VPU core clock is this rate divided by the
 * read-only MVS0 divider. Returns false for a rate outside the table. */
bool sm8650_video_cc_mvs0_rate_supported(uint32_t hz);

/* videocc probe: the always-on branches (GCC video AHB and XO, videocc AHB, XO and sleep) and both PLLs configured (left in standby,
 * as clk_lucid_ole_pll_configure leaves them). PLL0 is configured for mvs0_hz so the root needs no later rate change. */
bool sm8650_video_cc_configure(const struct sm8650_video_cc_io *, struct sm8650_video_cc_state *, uint32_t mvs0_hz);
/* iris_vpu_power_on_controller: MVS0C domain on, GCC_VIDEO_AXI0 reset pulsed, AXI clock, controller clock (PLL0 and the MVS0 root
 * enabled under it). */
bool sm8650_video_cc_controller_on(const struct sm8650_video_cc_io *, struct sm8650_video_cc_state *);
/* iris_vpu_power_on_hw: MVS0 domain on and the VPU core clock. */
bool sm8650_video_cc_hardware_on(const struct sm8650_video_cc_io *, struct sm8650_video_cc_state *);
/* iris_vpu_switch_to_hwmode / power off: the MVS0 domain under hardware control (true) or software control (false). */
bool sm8650_video_cc_hardware_mode(const struct sm8650_video_cc_io *, struct sm8650_video_cc_state *, bool hardware);
/* iris_vpu_power_off_hw and iris_vpu_power_off_controller: the clocks off, then the domains. */
void sm8650_video_cc_hardware_off(const struct sm8650_video_cc_io *, struct sm8650_video_cc_state *);
void sm8650_video_cc_controller_off(const struct sm8650_video_cc_io *, struct sm8650_video_cc_state *);
#ifdef __cplusplus
}
#endif
#endif
