"""独立核算镜头候选的真实设备文件；不收齐或失败场不得计入成功场。"""
import hashlib
import json
import math
import os
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parent
PREFIX = os.environ.get('ENERGY_ISLAND_CAMERA_RUN_PREFIX', '')
assert re.fullmatch('[a-z0-9-]*', PREFIX)
CASES = ['replay', 'combined', 'coast', 'wind-load',
         'workshop-roof', 'workshop-crossing', 'shelter-diagonal', 'shelter-lookdown',
         'shelter-north', 'shelter-east', 'shelter-south', 'shelter-west',
         'core-crossing', 'core-default', 'core-close', 'core-side',
         'workshop-orbit', 'shelter-orbit', 'core-orbit', 'core-lifecycle',
         'camera-continue', 'core-menu-exit']


def read(label, suffix):
    return ROOT / ('camera-device-' + PREFIX + label + suffix)


def snapshot(path):
    data = path.read_bytes()
    header, body = data.split(b'\n', 1)
    magic, schema, content, generation, length, expected = header.decode().split()
    assert magic == 'ENERGY_ISLAND' and len(body) == int(length)
    digest = 14695981039346656037
    for byte in f'{schema} {content} {generation}\n'.encode() + body:
        digest = ((digest ^ byte) * 1099511628211) & ((1 << 64) - 1)
    assert digest == int(expected)
    result = {'sha256': hashlib.sha256(data).hexdigest(), 'bytes': len(data),
              'generation': int(generation), 'fnv_verified': True}
    for line in body.decode().splitlines():
        parts = line.split()
        if parts[0] == 'inventory':
            result['inventory'] = {parts[i]: int(parts[i + 1]) for i in range(1, len(parts), 2)}
        elif parts[0] == 'place':
            result.setdefault('places', {})[parts[1]] = list(map(int, parts[2:]))
        elif parts[0] == 'player':
            result['player'] = list(map(float, parts[1:11]))
            result['player_ids'] = parts[11:]
        elif parts[0] in ('records', 'upgrades', 'ending', 'boosts', 'settings'):
            result[parts[0]] = parts[1:]
    return result


def samples(label):
    path = read(label, '-samples.json')
    if not path.exists():
        return None
    rows = json.loads(path.read_text())
    hwms = [int(match) for row in rows
            for match in re.findall(r'VmHWM:\s*(\d+) kB', row['stdout'])]
    available = [int(match) for row in rows
                 for match in re.findall(r'MemAvailable:\s*(\d+) kB', row['stdout'])]
    return {'rows': rows, 'hwm_peak_kib': max(hwms) if hwms else None,
            'mem_available_min_kib': min(available) if available else None}


def analyze(label, candidate):
    metrics = json.loads(read(label, '-metrics.json').read_text())
    camera = json.loads(read(label, '-camera-totals.json').read_text())
    totals = json.loads(read(label, '-feedback-totals.json').read_text())
    assert metrics['target_fps'] == 30 and metrics['audio_ok']
    assert camera['queries'] > 0 and camera['nodes_peak'] > 0
    assert camera['query_us_peak'] >= 0
    assert len(camera['eye']) == len(camera['target']) == 3
    assert all(math.isfinite(value) for value in camera['eye'] + camera['target'])
    assert read(label, '-current.save').read_bytes() == read(label, '-final.save').read_bytes()
    final = snapshot(read(label, '-final.save'))
    launcher = json.loads(read(label, '-launcher.json').read_text())
    assert 'finished with status 0' in launcher['stdout']
    if PREFIX:
        assert launcher['supervisor_pid'] > 0 and launcher['native_traced'] is False
        assert 'WEXITSTATUS(s) == 0' in launcher['wait4']
        assert launcher['stdout'].strip() in launcher['actual_console_after_wait4']
    events = [json.loads(line) for line in read(label, '.log').read_text().splitlines()
              if line.startswith('{')]
    result = {'metrics': metrics, 'camera_totals': camera, 'final': final,
              'current_equals_final': True, 'feedback_totals': totals,
              'launcher_exit0': True,
              'focus': [event for event in events if event.get('event') == 'focus'],
              'input': [event for event in events if event.get('event') == 'input']}
    for suffix in ('-previous.save', '-sigterm.json', '-identity.json', '-input-actions.json'):
        path = read(label, suffix)
        if path.exists():
            result[suffix[1:].split('.')[0]] = (snapshot(path) if suffix.endswith('.save')
                                              else json.loads(path.read_text()))
    sampled = samples(label)
    if sampled:
        result['samples'] = sampled
        assert all(candidate['elf_sha256'] in row['stdout'] for row in sampled['rows'])
    if 'identity' in result:
        assert candidate['elf_sha256'] in result['identity']['stdout']
    if label == 'replay':
        assert metrics['frames'] == 8425 and metrics['replay_complete'] and final['generation'] == 78
        assert final['ending'] == ['1'] and final['records'] == [
            '4', 'memory_seed', 'memory_chime', 'memory_tide', 'memory_home']
        assert final['upgrades'] == ['1', '1']
    if label in ('combined', 'coast', 'wind-load'):
        assert metrics['frames'] == 1800 and len(final['boosts']) == 4 and '-' not in final['boosts']
    if label == 'core-lifecycle':
        focus = result['focus']
        assert len(focus) == 2 and not focus[0]['active'] and focus[1]['active']
        result['focus_game_seconds_delta'] = focus[1]['game_seconds'] - focus[0]['game_seconds']
        # 日志仅保留3位小数，34ms可由约33.4ms的一帧舍入而来。
        # 独立门槛按已约定最大单步50ms，不把1.8秒FN驻留补入世界。
        assert 0 <= result['focus_game_seconds_delta'] <= 0.05
        assert any(event.get('panel_after') == 2 for event in result['input'])
    if label == 'camera-continue':
        source = read('core-lifecycle', '-final.save')
        assert read(label, '-previous.save').read_bytes() == source.read_bytes()
        assert totals['repair_started'] == totals['ending'] == 0
        result['ordinary_load_previous_equals_source_final'] = True
    return result


if __name__ == '__main__':
    candidate = json.loads((ROOT / 'camera-device-candidate.json').read_text())
    cases = {label: analyze(label, candidate) for label in CASES}
    count = sum(2 + ('previous' in case) for case in cases.values())
    result = {'source_sha256': candidate['source_sha256'], 'elf_sha256': candidate['elf_sha256'],
              'run_prefix': PREFIX,
              'bundle_sha256': candidate['bundle_sha256'], 'cases': cases,
              'successful_cases': len(cases), 'verified_runtime_snapshots': count,
              'device_images': sum(read(label, '.png').exists() for label in CASES),
              'scope': '工程、实际虚拟输入与同源设备渲染；诊断前置、自动事务与静止负载不代表玩家完整闭环或实体体验'}
    (ROOT / ('camera-device-' + PREFIX + 'report.json')).write_text(
        json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print('成功场', len(cases), '快照', count, '设备图', result['device_images'])
