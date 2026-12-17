# UniXNU SM8650 support

Shared Qualcomm SM8650 ("pineapple") support for UniXNU: CPU topology
(2x Cortex-A520, 5x Cortex-A720, 1x Cortex-X4), GICv3, UFS, GPU/GMU resources,
apps-SMMU, GCC, GENI UART14, QUP DMA, video clock controller, RPMh/SPMI and
thermal-sensor resources, and the SM8650 XNU patch series.

Device repositories keep board memory layout, firmware, power policy, display,
touch, radios and packaging. They select this repository through
`soc_source = "sm8650"` and enable only the shared blocks their drivers own.

## Evidence

The shared constants are backed by two independent sources:

| Source | Identity / observation |
| --- | --- |
| Linux mainline `arch/arm64/boot/dts/qcom/sm8650.dtsi` | `torvalds/linux` commit `741be8d29b7ed4f9410ff8e70589e93b816f150a`; source picked by `soc.toml` |
| `drivers/clk/qcom/gcc-sm8650.c` | `gcc_qupv3_wrap2_s6_clk_src` at `cmd_rcgr = 0x1e760`; parent map 10 index 6 is `GPLL0_OUT_EVEN`; UART14 rates 7.3728/48/51.2/64 MHz |
| `drivers/clk/qcom/videocc-sm8550.c` (SM8650 branch) | SM8650 MVS0 rates 588/900/1140/1305/1440/1600 MHz; PLL0 588 MHz, PLL1 840 MHz; `VIDEO_CC_SLEEP_CLK` CBCR at `0x8150` |
| Official NX769J `vendor_boot.img` | Size 100663296, SHA-256 `c479245c1623d8ed1f41697c44c71a42251b6b1350d5d9a59d2fe0f45f60b1b4`; Pineapple v2 SoC DTB index 2, SHA-256 `cf6d934481ab63ccbd9c59c65f0cce95e4fa7e824de6c7627eee82bc7fdb5d01` |

Official vendor DTB nodes used by the shared description:

| Node | Observed resources |
| --- | --- |
| `/soc/clock-controller@100000` | `compatible = "qcom,pineapple-gcc", "syscon"`; `reg = 0x100000/0x1f4200` |
| `/soc/apps-smmu@15000000` | `compatible = "qcom,qsmmu-v500"`; `reg = 0x15000000/0x100000`; `#iommu-cells = <2>` |
| `/soc/clock-controller@aaf0000` | `compatible = "qcom,pineapple-videocc-v2", "syscon"`; `reg = 0xaaf0000/0x10000` |
| `/soc/qcom,qupv3_2_geni_se@8c0000` | `reg = 0x8c0000/0x2000`; `iommus = <&apps_smmu 0x423 0>` |
| `/soc/qcom,qupv3_2_geni_se@8c0000/qcom,qup_uart@898000` | `reg = 0x898000/0x4000`; GIC SPI 461 (`0x1cd`); wakeup byte `0xfd` |
| `/soc/clock-controller@3d90000` | GPUCC `0x3d90000/0x9800`; GCC video branches at offsets `0x32004` (AHB), `0x32030` (XO), `0x32018` (AXI0/reset) |
| `/soc/rsc@17a00000` | Three 64 KiB DRVs at `0x17a00000/0x17a10000/0x17a20000`; GIC SPIs 3, 4 and 5; DRV2 owns TCS offset `0xd00` |
| `/soc/rsc@17a00000/drv@2` | HLOS BCM voter, `qcom,pineapple-rpmh-clk`, DCVS MC4/SH5 and the first active TCS |
| `/soc/qcom,spmi@c42d000` | Version-7 arbiter windows `cnfg/core/chnls/obsrvr/intr`; GIC SPI 1; channel and EE 0 |
| `/soc/qcom,spmi-debug@10b14000` | PMK8550, PM8550, four PM8550VS, PM8550B, PM8550VE, PMR735D and two PM8010 instances on SIDs 0-13 |
| `/soc/qcom,cpufreq-hw` | Four EPSS domains at `0x17d91000` through `0x17d94000`; CPU domains 0,0,3,3,3,1,1,2 |
| `/soc/tsens0@c228000`, `tsens1@c229000`, `tsens2@c22a000` | 15, 16 and 13 channels with paired TM/SROT windows |

The Official and HyperOS4 vendor DTBs agree on these registers and compatibles.
The vendor node name is `qcom,qup_uart@898000`; Linux names the same UART
`serial@898000` with `qcom,geni-uart` and the same SPI 461. Linux names the GCC
and video controller `qcom,sm8650-gcc` / `qcom,sm8650-videocc`; the shared DTSI
lists both names so board and mainline consumers can match.

## Shared kit

`kits/Sm8650Platform/` preserves the `ShengGmu*` and `ShengGpuSmmu*`
filenames and exports, and adds platform kits ported from
`UniXNU-sm8550-common`:

| Files | Exports | Notes |
| --- | --- | --- |
| `Sm8650AppsSmmu.{h,c}` | `sm8650_apps_smmu_{pick,route,unroute}` | SMMU-500 context/ASID/stream-slot selection and rollback; base `0x15000000/0x100000` |
| `Sm8650Gpu.h` | Shared A750 ABI facts | Chip ID `0x43051401`, 3 MiB GMEM at `0x01000000`, UCHE trap base, UBWC 4.0, highest bank bit 16, swizzle levels 2/3 and eight-channel macrotiles |
| `Sm8650GeniUart.{h,c}` | `sm8650_geni_uart14_{source,vote}`, `sm8650_gcc_update32` | UART14 RCG at SPI 461, SID `0x423`, GPLL0-even 300 MHz |
| `Sm8650Gcc.c` | `sm8650_apps_smmu_{lock,unlock}`, `sm8650_gcc_update32`, `sm8650_geni_uart14_vote` | IOKit-backed GCC votes and apps-SMMU serialization |
| `Sm8650QupDma.{h,c}` | `sm8650_qup_dma_attach` | Caller supplies IOVA, buffer, table physical address and table pages; `SM8650_QUP_DMA_IOVA` is only a suggested base |
| `Sm8650VideoCc.{h,c}` | `sm8650_video_cc_*` | SM8650 rates, PLL1 840 MHz, sleep CBCR `0x8150`, GCC size `0x1f4200` |
| `Sm8650Mdss.h` | `sm8650_mdss()` | MDSS 0x0ae00000/0x84000 and DSI0 0x0ae94000/0x1000, the CTL/VIG/LM/INTF offsets and strides, MDP_HW_VERSION 0xa0000000, interface bits, DSI control mask, GCC display AHB at 0x127004 and the DISP_CC MDSS core CFG_GDSCR at 0xaf09004 with read-only liveness helpers |

Register access goes through callback structures, so host tests run the
production files against a register model. The NX769J repository carries the
tests and compile checks in `scripts/check-sm8650-platform.py`.

## Device tree

The UFS host uses level-high SPI 265 (GIC INTID 297), apps-SMMU stream
0x60 with mask 0, and the two-lane PHY at 0x1d80000. Boards using UFS
enable `&ufs`, `&ufsphy` and `&apps_smmu` together. The format 2 ADT
exports the IOMMU reference and its provider. The FDT carries
`interrupts-extended`, the PHY link and the lane count. ShengUfs attaches
INTID 297 through ArmCpu. Exporting a legacy `interrupt-parent` requires
a matching GIC `AAPL,phandle` for XNU. The SM8650 Linux DTSI, NX769J
vendor_boot DTB 2, ABL handoff and live Android tree agree on the IRQ,
stream and PHY. Controller setup and completion mode belong to the driver.

`dts/sm8650.dtsi` supplies the CPUs in MPIDR order 0, 0x100, ..., 0x700,
PSCI, GICv3, UFS, UFS PHY, GPU, GMU, GPU SMMU, GCC, apps SMMU, QUP2 with UART14,
video CC, TCSR mutex, IPCC, AOSS, RPMh RSC and DRV2, EPSS, TSENS and SPMI.
The board enables the UFS, GPU and SPMI nodes that its drivers consume. Board GPU, GMU and GPU SMMU
overrides remain in the device repository because the chip ID and board power
windows are board-specific. The board also owns the PMIC population under the
shared SPMI controller and any regulator configuration.

## Patches and line endings

`patches/xnu-12377/series` (one patch per line, no BOM):

```
sm8650-platform-power.patch
native-smp-secondary.patch
```

`patches/xnu/series` applies `native-smp-secondary.patch` then
`sm8650-platform-power.patch`. `.gitattributes` forces LF for source, patch
and series files; do not reintroduce UTF-8 BOMs.

## Known limits

- The apps-SMMU ID-register values and safe numeric IOVA range on SM8650 are
  checked by runtime reads and mocks; the Shared DTSI only records the DTB
  register window.
- The full apps-SMMU interrupt list from the vendor DTB is board firmware data
  and is not copied into the shared DTSI.
- QUP DMA, UART14 and VideoCc are host-verified register sequences in this
  repository; NX769J keeps its existing board drivers until a hardware consumer
  is wired and measured.
- The official DTB and the mainline DTSI are not identical trees. Where their
  compatible strings differ, both are listed; the vendor register values and
  the Linux driver tables are the reference for the shared values.

Build through the [UniXNU CLI](https://unixnu.com/building). Read the
[device repository specification](https://unixnu.com/porting/device-repository),
[device-tree specification](https://unixnu.com/porting/device-tree), and
[component catalog](https://unixnu.com/reference/components).

## Contents

| Path | Contents |
| --- | --- |
| `soc.toml` | SoC profile, Linux source pin and component selection |
| `configs/` | Kernel configuration fragments |
| `dts/sm8650.dtsi` | Shared hardware resources |
| `patches/xnu/` and `patches/xnu-12377/` | Ordered SoC patch series |
| `kits/Sm8650Platform/` | GMU, command database, GPU SMMU, apps SMMU, GCC, UART, QUP DMA and video CC operations |
