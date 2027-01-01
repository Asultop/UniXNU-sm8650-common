// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once
/* SoC resources only. LUNs, ownership, DMA policy and media layout are
 * selected by the board. The stream ID and UFSHCI register offsets belong
 * to different address spaces even where their numeric values coincide. */
#define SM8650_UFS_COMPATIBLE "qcom,sm8650-ufshc"
#define SM8650_UFS_BASE 0x01d84000ULL
#define SM8650_UFS_SIZE 0x3000u
#define SM8650_UFS_SID 0x60u
#define SM8650_UFS_SPI 265u
#define SM8650_UFS_LANES 2u
