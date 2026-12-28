#!/usr/bin/env python3
"""从全部源码文案制作 Noto CJK SC 子集，保留 OFL 并给修改版更名。"""
import hashlib
import json
import os
from datetime import datetime, timezone
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parent.parent
SOURCE = Path(os.environ.get('GIZLET_FONT_SOURCE', '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'))
OUT = ROOT / 'assets' / 'fonts'
# OpenType 使用1904纪元；修改版固定2026年起点，避免导出时钟改变字节。
FIXED_TIMESTAMP = int((datetime(2026, 1, 1, tzinfo=timezone.utc) -
                       datetime(1904, 1, 1, tzinfo=timezone.utc)).total_seconds())


def main():
    if not SOURCE.is_file():
        raise SystemExit('缺少 Noto CJK 字体；设置 GIZLET_FONT_SOURCE 指向包含 SC face 的 TTC')
    OUT.mkdir(parents=True, exist_ok=True)
    text = ''.join(p.read_text() for p in sorted((ROOT / 'src').glob('*')) if p.suffix in ('.cpp', '.hpp'))
    text += ''.join(chr(n) for n in range(32, 127)) + '↑↓←→·—…×✓？！？：；，。中文存档暂停确认返回资源能源岛回澜'
    characters = ''.join(sorted(set(text)))
    (OUT / 'characters.txt').write_text(characters + '\n')
    font = TTFont(SOURCE, fontNumber=2, recalcTimestamp=False)
    options = subset.Options()
    options.name_IDs = ['*']
    options.name_legacy = True
    options.name_languages = ['*']
    sub = subset.Subsetter(options=options)
    sub.populate(text=characters)
    sub.subset(font)
    # 子集是修改版；更改展示名，原版权、许可及来源字段保持原样。
    names = {1: 'Energy Island Sans', 2: 'Regular', 3: 'EnergyIslandSans-Regular-Subset',
             4: 'Energy Island Sans Regular', 6: 'EnergyIslandSans-Regular',
             16: 'Energy Island Sans', 17: 'Regular'}
    for record in font['name'].names:
        if record.nameID in names:
            record.string = names[record.nameID].encode(record.getEncoding(), errors='replace')
    if 'CFF ' in font:
        font['CFF '].cff.fontNames = ['EnergyIslandSans-Regular']
        top = font['CFF '].cff.topDictIndex[0]
        top.FamilyName = 'Energy Island Sans'
        top.FullName = 'Energy Island Sans Regular'
    font['head'].created = FIXED_TIMESTAMP
    font['head'].modified = FIXED_TIMESTAMP
    destination = OUT / 'fallback.otf'
    font.save(destination)
    report = {'source': str(SOURCE), 'source_sha256': hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
              'source_face': 2, 'source_name': 'Noto Sans CJK SC', 'family': 'Energy Island Sans',
              'source_copyright': '© 2014-2021 Adobe (http://www.adobe.com/).',
              'license': 'OFL-1.1', 'characters': len(characters),
              'opentype_timestamp': FIXED_TIMESTAMP, 'timestamp_utc': '2026-01-01T00:00:00Z',
              'sha256': hashlib.sha256(destination.read_bytes()).hexdigest()}
    (OUT / 'font-report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(f'字体子集: {len(characters)} 字符，{destination.stat().st_size} 字节')


if __name__ == '__main__':
    main()
