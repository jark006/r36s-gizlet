#!/usr/bin/env python3
"""验证真实包的字段、checksum、目标、权限、许可与原生依赖。"""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import tomllib
import zipfile

ROOT = Path(__file__).resolve().parent.parent
STORE_FIELDS = {'hosted','subcategories','tags','cover','pattern','screenshots','about','links','controls','license','publish','web_play'}


def check(package, metadata):
    with zipfile.ZipFile(package) as archive:
        entries = archive.infolist()
        names = [p.filename for p in entries]
        assert len(names) == len(set(names)), '包内重名'
        assert 'manifest.json' in names and 'CHECKSUMS' in names, '清单缺失'
        for p in entries:
            assert p.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED), '不支持压缩算法'
            assert len(p.filename) <= 200 and not p.filename.startswith('/'), '不合法路径'
            assert not {'', '.', '..'} & set(p.filename.split('/')), '不合法路径段'
            assert (p.external_attr >> 16) & 0o170000 == 0o100000, '只允许普通文件'
            assert not (p.external_attr >> 16) & 0o6000, '不允许setuid/setgid'
        manifest = json.loads(archive.read('manifest.json'))
        assert not STORE_FIELDS & manifest.keys(), 'manifest误含商店字段'
        spec = next(p for p in metadata['packages'] if p['target'] == manifest['target'])
        for key in ['id', 'name', 'names', 'version', 'kind', 'runtime', 'description', 'descriptions', 'color', 'category']:
            if key in metadata:
                assert manifest[key] == metadata[key], f'字段不同步: {key}'
        for key in ['permissions', 'background']:
            assert manifest.get(key, []) == metadata.get(key, []), f'权限不同步: {key}'
        for key in ['tier', 'entry']:
            assert manifest[key] == spec[key], f'包字段不同步: {key}'
        assert manifest['entry'] in names and manifest['icon'] in names
        expected = {}
        for line in archive.read('CHECKSUMS').decode().splitlines():
            digest, relative = line.split('  ', 1)
            assert relative not in expected and re.fullmatch('[0-9a-f]{64}', digest)
            expected[relative] = digest
        assert set(expected) == set(names) - {'CHECKSUMS'}, 'CHECKSUMS文件集合不同步'
        for name, digest in expected.items():
            assert hashlib.sha256(archive.read(name)).hexdigest() == digest, f'校验和不符: {name}'
        for name in ['energy-island-MIT.txt', 'gizlet-sdk-MIT.txt', 'device-input-MIT.txt',
                     'raylib-zlib.txt', 'CC-BY-4.0.txt', 'ORIGINAL-CONTENT.txt', 'Noto-CJK-OFL-1.1.txt']:
            assert f'licenses/{name}' in names, f'缺少许可: {name}'
        if manifest['target'].startswith('aarch64'):
            data = archive.read(manifest['entry'])
            assert data[:4] == b'\x7fELF' and int.from_bytes(data[18:20], 'little') == 183, '不是aarch64 ELF'
            assert (archive.getinfo(manifest['entry']).external_attr >> 16) & 0o111, '入口不可执行'
            with tempfile.TemporaryDirectory(dir=ROOT / 'build') as temporary:
                binary = Path(temporary) / 'entry'
                binary.write_bytes(data)
                info = subprocess.check_output(['readelf','-d',str(binary)],text=True)
            needed = set(re.findall(r'\(NEEDED\).*?\[(.*?)\]', info))
            allowed = {'libraylib.so.600','libc.so.6','libm.so.6','libpthread.so.0','libdl.so.2','libgcc_s.so.1','ld-linux-aarch64.so.1'}
            assert 'libraylib.so.600' in needed and not needed - allowed, f'未知原生依赖: {needed}'
            assert not re.search(r'\((RPATH|RUNPATH)\)', info), '设备入口含主机RPATH'
            assert 'assets/fonts/fallback.otf' in names and 'assets/music-explore.wav' in names
        else:
            assert archive.read('game.wasm')[:4] == b'\0asm', '不是wasm'
            assert all(name in names for name in ['index.html','bootstrap.js','style.css','game.js'])
    print(f'校验通过: {package.name}')


def main():
    metadata = tomllib.loads((ROOT / 'gizlet.toml').read_text())
    packages = [Path(p) for p in sys.argv[1:]] or sorted((ROOT / 'dist').glob('*.gzl'))
    assert packages, '缺少可校验包'
    for package in packages:
        check(package, metadata)


if __name__ == '__main__':
    main()
