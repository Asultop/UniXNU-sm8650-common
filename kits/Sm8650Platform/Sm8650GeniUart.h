/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#ifndef SM8650_GENI_UART_H
#define SM8650_GENI_UART_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Official NX769J vendor_boot DTB (Pineapple v2 SoC, DTB index 2):
 * UART14 reg 0x898000/0x4000 under QUP2 0x8c0000/0x2000, interrupt SPI 461
 * (0x1cd), iommus = <&apps_smmu 0x423 0>. Source pin Linux 741be8d...:
 * gcc-sm8650.c gcc_qupv3_wrap2_s6_clk_src cmd_rcgr 0x1e760. */
#define SM8650_UART14_BASE 0x00898000ULL
#define SM8650_QUP2_BASE 0x008c0000ULL
#define SM8650_UART14_INTID 461u
#define SM8650_QUP2_SID 0x423u
struct sm8650_geni_clock_io {
    void *context;
    uint32_t (*read)(void *,uint32_t);
    void (*write)(void *,uint32_t,uint32_t);
    void (*delay_us)(void *,unsigned);
};
/* UART engine is stopped before source changes. GPLL0-even is 300 MHz. */
int sm8650_geni_uart14_source(const struct sm8650_geni_clock_io *,uint32_t baud,uint32_t *hz);
/* Serialize shared GCC votes from worker context. Returns false on allocation failure. */
bool sm8650_gcc_update32(volatile uint32_t *,uint32_t clear,uint32_t set);
/* Own SE6 and its newly acquired shared core/AHB votes. */
bool sm8650_geni_uart14_vote(volatile uint32_t *,bool enabled);
#ifdef __cplusplus
}
#endif
#endif
