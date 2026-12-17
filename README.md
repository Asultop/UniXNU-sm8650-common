# UniXNU SM8650 support

Shared Qualcomm SM8650 ("pineapple") support for UniXNU: CPU topology
(2x Cortex-A520, 5x Cortex-A720, 1x Cortex-X4), GICv3, UFS, GPU/GMU resources,
apps-SMMU, GCC, GENI UART14, QUP DMA and video clock controller operations, and
the SM8650 XNU patch series.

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
and video CC. All shared peripheral nodes and UFS/GPU nodes are disabled by
default; the board enables and overrides what its drivers consume. Board GPU,
GMU and GPU SMMU overrides remain in the device repository because the chip ID
and board power windows are board-specific.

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
