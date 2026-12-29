#!/usr/bin/env python3
"""按实际固定源和构建工具链收集游戏包通知，不改写第三方许可。"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tomllib

ROOT = Path(__file__).resolve().parent.parent
SDK = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
OUT = ROOT / 'packaging' / 'licenses'
EMSDK = Path(os.environ.get('GIZLET_EMSDK_DIR', '/home/jark006/.cache/energy-island-tools/emsdk'))
RAYLIB = Path(os.environ.get('GIZLET_WEB_RAYLIB_SOURCE', '/home/jark006/.cache/energy-island-tools/raylib'))
REPORT = []
ORIGINAL_CONTENT = '''能源岛：回澜 — JARK006
Copyright (c) 2026 JARK006

原创地形、模型、动画、音乐、音效、剧情、对白与商店插画采用 CC BY 4.0。
来源：本项目 tools/、src/与models/bob/。Bob PIPE为原创模型源，GLB及EIM为其导出；分发时署名、保留许可并标明修改。
P07苗圃、风轮、水闸、漏能预警与结尾短音源来自tools/gen_assets.py，导出为assets/sfx-garden.wav、sfx-wind.wav、sfx-tide.wav、sfx-warning.wav与sfx-ending.wav。
https://creativecommons.org/licenses/by/4.0/
源代码及生成器为 MIT，字体、SDK与运行库适用各自许可。
'''


def copy(source, destination):
    source = Path(source)
    if not source.is_file():
        raise SystemExit(f'缺少许可来源: {source}')
    shutil.copyfile(source, OUT / destination)
    REPORT.append({'file': destination, 'source': str(source)})


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    copy(ROOT / 'LICENSE', 'energy-island-MIT.txt')
    copy(SDK / 'LICENSE', 'gizlet-sdk-MIT.txt')
    copy(SDK / 'third_party/raylib/LICENSE', 'raylib-zlib.txt')
    copy(SDK / 'third_party/device-input/LICENSE', 'device-input-MIT.txt')
    lock = tomllib.loads((SDK / 'third_party/device-input/Cargo.lock').read_text())
    packages = {p['name']: p['version'] for p in lock['package']}
    registry = Path(os.environ.get('CARGO_HOME', str(Path.home() / '.cargo'))) / 'registry/src'
    for name in ['libc', 'serde_json', 'itoa', 'memchr', 'serde_core', 'zmij']:
        paths = list(registry.glob(f'*/{name}-{packages[name]}/LICENSE-MIT'))
        if len(paths) != 1:
            raise SystemExit(f'需要唯一的真实 crate 许可: {name}-{packages[name]}')
        copy(paths[0], f'{name}-{packages[name]}-MIT.txt')
        if name == 'memchr':
            copy(paths[0].parent / 'COPYING', f'{name}-{packages[name]}-COPYING.txt')
    rust_root = Path(subprocess.check_output(['rustc', '--print', 'sysroot'], text=True).strip())
    copy(rust_root / 'share/doc/rust/COPYRIGHT-library.html', 'Rust-standard-library-copyright.html')
    for source in sorted((rust_root / 'share/doc/rust/licenses').glob('*')):
        copy(source, 'Rust-' + source.name)
    copy('/usr/share/doc/gcc-15-aarch64-linux-gnu/copyright', 'GCC-15-copyright-and-runtime-exception.txt')
    copy('/usr/share/common-licenses/GPL-3', 'GPL-3.0.txt')
    # 源字体记录实际 Adobe 版权；Debian 来源还列 Google，完整保留。
    copyright = Path('/usr/share/doc/fonts-noto-cjk/copyright').read_text()
    start = copyright.index('License: SIL-1.1\n -----------------------------------------------------------')
    end = copyright.index('\nLicense: GPL-3+', start)
    raw = copyright[start:end].splitlines()[1:]
    text = '\n'.join('' if line.strip() == '.' else line[1:] if line.startswith(' ') else line for line in raw)
    (OUT / 'Noto-CJK-OFL-1.1.txt').write_text('© 2014-2021 Adobe (http://www.adobe.com/).\nCopyright 2010-2012 Google Corporation\n\n' + text + '\n')
    REPORT.append({'file': 'Noto-CJK-OFL-1.1.txt', 'source': '/usr/share/doc/fonts-noto-cjk/copyright + font name table'})
    em = EMSDK / 'upstream/emscripten'
    copy(em / 'LICENSE', 'Emscripten-license.txt')
    copy(em / 'system/lib/libc/musl/COPYRIGHT', 'musl-COPYRIGHT.txt')
    for name in ['libcxx', 'libcxxabi', 'compiler-rt', 'libunwind']:
        copy(em / f'system/lib/{name}/LICENSE.TXT', f'Llvm-{name}-LICENSE.txt')
    copy(RAYLIB / 'src/external/glfw/LICENSE.md', 'GLFW-zlib.txt')
    for name in ['stb_image.h', 'stb_image_write.h', 'stb_truetype.h', 'stb_rect_pack.h',
                 'stb_perlin.h', 'stb_vorbis.c', 'miniaudio.h', 'dr_flac.h', 'dr_mp3.h', 'dr_wav.h']:
        source = RAYLIB / 'src/external' / name
        text = source.read_text()
        marker = text.rfind('This software is available')
        if marker < 0:
            raise SystemExit(f'上游许可段未识别: {source}')
        (OUT / f'Raylib-external-{name}.txt').write_text(text[marker:])
        REPORT.append({'file': f'Raylib-external-{name}.txt', 'source': str(source) + ' license tail'})
    content = OUT / 'CC-BY-4.0.txt'
    if not content.is_file() or 'Attribution 4.0 International' not in content.read_text()[:1000]:
        raise SystemExit('缺少标准 CC BY4.0 legalcode.txt')
    (OUT / 'ORIGINAL-CONTENT.txt').write_text(ORIGINAL_CONTENT)
    (OUT / 'sources.json').write_text(json.dumps(REPORT, ensure_ascii=False, indent=2) + '\n')
    print(f'收集 {len(REPORT)} 项第三方与代码许可，另含原创内容 CC BY4.0')


if __name__ == '__main__':
    main()
