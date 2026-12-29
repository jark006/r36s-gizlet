"""核对冻结候选真实文件；失败场与观察器部分结果不进入成功场统计。"""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
CASES = ['replay', 'wind-early-retry', 'wind-continue', 'tide-early', 'tide-continue',
         'idle', 'walk', 'sprint', 'stop', 'hop', 'collect', 'beacon', 'garden-lifecycle',
         'garden-continue', 'core-ending', 'core-continue', 'combined', 'coast', 'wind-load']


def read(label, suffix):
    return ROOT / ('motion-hud-device-' + label + suffix)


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


def analyze(label):
    metrics = json.loads(read(label, '-metrics.json').read_text())
    totals = json.loads(read(label, '-feedback-totals.json').read_text())
    assert metrics['target_fps'] == 30 and metrics['audio_ok']
    assert read(label, '-current.save').read_bytes() == read(label, '-final.save').read_bytes()
    final = snapshot(read(label, '-final.save'))
    launcher = json.loads(read(label, '-launcher.json').read_text())
    assert 'finished with status 0' in launcher['stdout']
    events = [json.loads(line) for line in read(label, '.log').read_text().splitlines()
              if line.startswith('{')]
    feedback = [event for event in events if event.get('event') == 'feedback']
    if not label.endswith('-continue'):
        assert sum(event.get('repair_started', False) for event in feedback) == totals['repair_started']
    result = {'metrics': metrics, 'final': final, 'current_equals_final': True,
              'feedback_totals': totals, 'launcher_exit0': True,
              'focus': [event for event in events if event.get('event') == 'focus'],
              'input': [event for event in events if event.get('event') == 'input']}
    for suffix in ('-previous.save', '-sigterm.json', '-identity.json', '-samples.json', '-input-actions.json'):
        path = read(label, suffix)
        if path.exists():
            result[suffix[1:].split('.')[0]] = snapshot(path) if suffix.endswith('.save') else json.loads(path.read_text())
    if label == 'replay':
        assert metrics['frames'] == 8425 and metrics['replay_complete'] and final['generation'] == 78
        assert final['ending'] == ['1'] and final['records'] == ['4', 'memory_seed', 'memory_chime', 'memory_tide', 'memory_home']
        assert final['upgrades'] == ['1', '1']
    if label in ('combined', 'coast', 'wind-load'):
        assert metrics['frames'] == 1800 and len(final['boosts']) == 4 and '-' not in final['boosts']
    expected = {
        'garden-lifecycle': ('sun_garden', [96, 98, 100, 99, 99]),
        'wind-early-retry': ('wind_crossing', [97, 96, 100, 99, 98]),
        'tide-early': ('tide_gate', [98, 95, 100, 99, 98]),
        'core-ending': ('island_core', [91, 83, 100, 95, 92]),
    }
    if label in expected:
        place, inventory = expected[label]
        assert totals['repair_started'] == 1 and final['places'][place][1] == 1
        assert list(final['inventory'].values()) == inventory
    if label == 'core-ending':
        assert totals['ending'] == 1 and final['ending'] == ['1']
    if label == 'garden-lifecycle':
        assert final['places']['sun_garden'] == [1, 1, 0]
        assert len(result['focus']) == 2 and not result['focus'][0]['active'] and result['focus'][1]['active']
        assert abs(result['focus'][1]['game_seconds'] - result['focus'][0]['game_seconds'] - 0.033) < 0.001
        assert any(event.get('panel_after') == 2 for event in result['input'])
        assert any(event.get('panel_after') == 13 for event in result['input'])
    if label.endswith('-continue'):
        source = {'wind-continue': 'wind-early-retry', 'tide-continue': 'tide-early',
                  'garden-continue': 'garden-lifecycle', 'core-continue': 'core-ending'}[label]
        assert read(label, '-previous.save').read_bytes() == read(source, '-final.save').read_bytes()
        assert totals['repair_started'] == totals['ending'] == 0
        result['ordinary_load_previous_equals_source_final'] = True
    return result


if __name__ == '__main__':
    candidate = json.loads((ROOT / 'motion-hud-device-candidate.json').read_text())
    assert candidate['source_sha256'] == '99214a3445a692314eafd7e23b220ad496f1a4cf44c023589d2fd28b401edffc'
    assert candidate['elf_sha256'] == '4257e9201fa42521af7f1cd7a7b0c4d035b01eafb1ebc487b41842631e23ae11'
    cases = {label: analyze(label) for label in CASES}
    count = sum(2 + ('previous' in case) for case in cases.values())
    result = {'source_sha256': candidate['source_sha256'], 'elf_sha256': candidate['elf_sha256'],
              'bundle_sha256': candidate['bundle_sha256'], 'cases': cases,
              'successful_cases': len(cases), 'verified_runtime_snapshots': count,
              'device_images': sum(read(label, '.png').exists() for label in CASES),
              'excluded': ['wind-early: no A/repair event', 'stop observer 143: incomplete first collection'],
              'scope': '工程/实际虚拟输入与同源设备渲染；诊断前置、自动事务和静止负载不代表玩家完整闭环或实体体验'}
    (ROOT / 'motion-hud-device-report.json').write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print('成功场', len(cases), '快照', count, '设备图', result['device_images'])
