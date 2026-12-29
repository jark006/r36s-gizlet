#!/usr/bin/env python3
"""从已校验原生包生成同一ELF的临时Launcher验证包，不发布或修改版本。"""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile
import tomllib

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('--frames', type=int, default=1800)
parser.add_argument('--replay', action='store_true')
parser.add_argument('--audio', action='store_true')
parser.add_argument('--no-save', action='store_true')
parser.add_argument('--no-screenshot', action='store_true', help='性能采样不包含诊断截图导出')
args = parser.parse_args()
if not 1 <= args.frames <= 600000:
    parser.error('--frames必须在1～600000内，与SDK帧上限一致')
metadata = tomllib.loads((root / 'gizlet.toml').read_text())
source = root / 'dist' / f"{metadata['id']}-{metadata['version']}-aarch64-unknown-linux-gnu-lite.gzl"
with zipfile.ZipFile(source) as archive:
    entries = {i.filename: (archive.read(i), i) for i in archive.infolist() if i.filename != 'CHECKSUMS'}
manifest = json.loads(entries['manifest.json'][0])
manifest['id'] = 'io.github.jark006.energy-island-validation'
manifest['name'] = 'Energy Island Validation'
manifest['names'] = {'zh-CN': '能源岛内部验证'}
manifest['entry'] = 'bin/validation.sh'
entries['manifest.json'] = (json.dumps(manifest, ensure_ascii=False, indent=2).encode() + b'\n', entries['manifest.json'][1])
screenshot = ('unset GIZLET_SDK_SCREENSHOT' if args.no_screenshot else
              'export GIZLET_SDK_SCREENSHOT=/tmp/energy-island-validation.png')
script = f'''#!/bin/sh
set -eu
export GIZLET_SDK_DEBUG_STATE=play
export GIZLET_SDK_FRAMES={args.frames}
export GIZLET_SDK_AUDIO={int(args.audio)}
export GIZLET_SDK_AUTOPLAY={int(args.replay)}
export GIZLET_SDK_FIXED_DELTA_MS={50 if args.replay else 0}
export ENERGY_ISLAND_TEST_SAVE={int(not args.no_save)}
export ENERGY_ISLAND_STATE_OUT=/tmp/energy-island-validation.save
{screenshot}
exec "$GIZLET_RUNTIME_1/bin/gizlet-run" "$GIZLET_APP_DIR/bin/energy-island" > /tmp/energy-island-validation.log 2>&1
'''
info = zipfile.ZipInfo('bin/validation.sh', (2024, 1, 1, 0, 0, 0))
info.create_system = 3
info.external_attr = 0o100755 << 16
entries[info.filename] = (script.encode(), info)
checks = ''.join(f'{hashlib.sha256(data).hexdigest()}  {name}\n' for name, (data, _) in sorted(entries.items()))
info = zipfile.ZipInfo('CHECKSUMS', (2024, 1, 1, 0, 0, 0))
info.create_system = 3
info.external_attr = 0o100644 << 16
entries[info.filename] = (checks.encode(), info)
out = root / 'build/device-validation.gzl'
with zipfile.ZipFile(out, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9, allowZip64=False) as archive:
    for _, (data, info) in sorted(entries.items()):
        info.compress_type = zipfile.ZIP_DEFLATED
        archive.writestr(info, data)
print(out)
print('受测 ELF SHA256', hashlib.sha256(entries['bin/energy-island'][0]).hexdigest())
