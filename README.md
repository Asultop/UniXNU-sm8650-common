# UniXNU SM8650 support

Shared Qualcomm SM8650 support for UniXNU: CPU topology (1+5+2), GICv3, UFS
and Adreno 750 resources, GMU operations, GPU SMMU integration, and XNU patches.

Register bases match the SM8550 implementation; the differences are the CPU
topology (2x A520 + 5x A720 + 1x X4), the GPU (`qcom,adreno-43051401`,
Adreno 750), the GMU (`qcom,adreno-gmu-750.1`) and the `sm8650-*` compatibles.

`soc.toml` currently selects only `ArmCpu` and `ArmDTPlatform`: the official
Adreno 750 component does not exist yet (see `UniXNU-houji` for the SM8650
graphics stack). Device repositories supply memory layout, peripherals,
firmware, power policy, and packaging. `kits/Sm8650Platform` preserves the
`ShengGmu*` and `ShengGpuSmmu*` source filenames and exported symbols.
Generated headers supply the selected device's firmware and power inputs.

Hardware descriptions derive from Linux mainline
[`arch/arm64/boot/dts/qcom/sm8650.dtsi`](https://github.com/torvalds/linux/blob/master/arch/arm64/boot/dts/qcom/sm8650.dtsi)
at `REQUIRED_LINUX_COMMIT`.

Build through the [UniXNU CLI](https://unixnu.com/building).
Read the [device repository specification](https://unixnu.com/porting/device-repository),
[device-tree specification](https://unixnu.com/porting/device-tree),
and [component catalog](https://unixnu.com/reference/components).

## Contents

| Path | Contents |
| --- | --- |
| `soc.toml` | SoC profile and component selection |
| `configs/` | Kernel configuration fragments |
| `dts/sm8650.dtsi` | Shared hardware resources |
| `patches/xnu/series` | Ordered SoC patches |
| `kits/Sm8650Platform/` | GMU, command database, GPU SMMU operations |

Build verification and hardware observations are recorded separately.
meizu21 is the initial device integration (in progress).
