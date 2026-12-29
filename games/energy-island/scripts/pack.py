#!/usr/bin/env python3
"""生成原生与 Web .gzl；版本严格读取 gizlet.toml，不追加构建号。"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tomllib
import zipfile

ROOT = Path(__file__).resolve().parent.parent


def package(metadata, spec):
    target = spec['target']
    stage = ROOT / 'build' / ('stage-web' if target.startswith('wasm32') else 'stage-aarch64')
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)
    if target.startswith('wasm32'):
        source = ROOT / 'dist/web'
        if not (source / 'game.wasm').is_file():
            raise SystemExit('缺少 Web 构建；运行 scripts/dev.sh web')
        for path in source.rglob('*'):
            if path.is_file():
                destination = stage / path.relative_to(source)
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(path, destination)
    else:
        binary = ROOT / 'build/aarch64/energy-island'
        if not binary.is_file():
            raise SystemExit('缺少 aarch64 构建')
        (stage / 'bin').mkdir()
        shutil.copyfile(binary, stage / spec['entry'])
        shutil.copytree(ROOT / 'assets', stage / 'assets')
        shutil.copytree(ROOT / 'packaging/licenses', stage / 'licenses')
    (stage / 'assets').mkdir(exist_ok=True)
    shutil.copyfile(ROOT / 'store/icon.png', stage / 'assets/icon.png')
    manifest = {'schema': 2, 'icon': 'assets/icon.png'}
    for key in ['id', 'name', 'names', 'version', 'description', 'descriptions', 'kind',
                'runtime', 'color', 'category', 'permissions', 'background']:
        if key in metadata:
            manifest[key] = metadata[key]
    for key in ['target', 'tier', 'entry']:
        manifest[key] = spec[key]
    (stage / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')
    files = sorted(p for p in stage.rglob('*') if p.is_file())
    lines = [f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(stage).as_posix()}\n' for p in files]
    (stage / 'CHECKSUMS').write_text(''.join(lines))
    out = ROOT / 'dist' / f"{metadata['id']}-{metadata['version']}-{target}-{spec['tier']}.gzl"
    with zipfile.ZipFile(out, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9, allowZip64=False) as archive:
        for path in sorted(p for p in stage.rglob('*') if p.is_file()):
            relative = path.relative_to(stage).as_posix()
            info = zipfile.ZipInfo(relative, date_time=(2024, 1, 1, 0, 0, 0))
            info.create_system = 3
            mode = 0o755 if relative == spec['entry'] and target.startswith('aarch64') else 0o644
            info.external_attr = (0o100000 | mode) << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, path.read_bytes(), compresslevel=9)
    print(out)
    print(f'sha256 {hashlib.sha256(out.read_bytes()).hexdigest()}')


def main():
    metadata = tomllib.loads((ROOT / 'gizlet.toml').read_text())
    if not re.fullmatch(r'(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)', metadata['version']):
        raise SystemExit('gizlet.toml version 必须是纯 SemVer')
    requested = set(sys.argv[1:])
    specs = [p for p in metadata['packages'] if not requested or p['target'] in requested]
    if requested - {p['target'] for p in specs}:
        raise SystemExit('存在未声明的 package target')
    (ROOT / 'dist').mkdir(exist_ok=True)
    for spec in specs:
        package(metadata, spec)


if __name__ == '__main__':
    main()
