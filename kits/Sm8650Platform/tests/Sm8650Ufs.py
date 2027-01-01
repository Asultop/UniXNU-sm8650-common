"""Compare the C driver ABI with the shared controller node."""
from pathlib import Path
import re
import subprocess

kit = Path(__file__).resolve().parents[1]
dt = (kit.parents[1] / 'dts/sm8650.dtsi').read_text()
node, = re.findall(r'ufs: ufshc@([0-9a-f]+)\s*\{([^}]+)\}', dt)
addr, body = node
compat, = re.findall(r'compatible\s*=\s*("[^"]+")', body)
def cells(key):
    values, = re.findall(r'^\s*' + key + r'\s*=\s*<([^>]+)>;', body, re.M)
    return values.split()

zero, base, high, size = cells('reg')
smmu, sid, mask = cells('iommus')
gic, kind, spi, flags, extra = cells('interrupts-extended')
lanes, = cells('lanes-per-direction')
if (zero, high, smmu, mask, gic, kind, flags, extra) != ('0','0','&apps_smmu','0','&gic','0','4','0'):
    raise ValueError('Unexpected SM8650 UFS routing')
if int(addr, 16) != int(base, 0) or compat != '"qcom,sm8650-ufshc"':
    raise ValueError('Unexpected controller identity')
src = '#include "Sm8650Ufs.h"\n'
for name, value in dict(BASE=base, SIZE=size, SID=sid, SPI=spi, LANES=lanes).items():
    src += f'_Static_assert(SM8650_UFS_{name} == {value}, "{name}");\n'
src += f'_Static_assert(!__builtin_strcmp(SM8650_UFS_COMPATIBLE, {compat}), "compatible");\n'
subprocess.run(['cc','-std=c11','-I',str(kit),'-x','c','-fsyntax-only','-'], input=src, text=True, check=True)
print('SM8650 UFS controller, window, stream, interrupt and lanes match')
