#!/usr/bin/env python3
"""9aabf56同源候选的Launcher实机采证；新ID／目录保护正式存档。"""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import time

sys.dont_write_bytecode = True
PROJECT = Path(__file__).resolve().parent.parent
BUILD = PROJECT / 'build/performance-device'
EVIDENCE = PROJECT.parents[1] / 'docs/energy-island/p07/evidence/device-performance-supply'
APP = 'io.github.jark006.energy-island-performance-validation'
PREFIX = '/tmp/energy-island-performance'
SAVE = '/run/gizlet/profile/apps/' + APP
SOURCE_SHA = '265e648eb91f6c8665876509afa159b856d28bab3ac252a2a4788da85fecdcc0'
ELF_SHA = '0038e4682bc1b60717b1d2ef4c34a586f7edb5dc3a47118d97f615b51b925663'

spec = importlib.util.spec_from_file_location('performance_collision_base',
                                            PROJECT / 'scripts/device_collision.py')
c = importlib.util.module_from_spec(spec)
spec.loader.exec_module(c)
c.BUILD, c.EVIDENCE, c.APP, c.SAVE, c.PREFIX = BUILD, EVIDENCE, APP, SAVE, PREFIX
c.d.BUILD, c.d.EVIDENCE, c.d.APP, c.d.SAVE, c.d.PREFIX = BUILD, EVIDENCE, APP, SAVE, PREFIX


def record(label, value):
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    (EVIDENCE / ('device-' + label + '.json')).write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + '\n')


def path(label, suffix):
    return EVIDENCE / ('device-' + label + suffix)


c.record, c.path, c.d.record = record, path, record
original_script = c.validation_script
original_helpers = c.helper_start_script


def validation_script():
    script = original_script().replace('/tmp/energy-island-collision', PREFIX)
    script = script.replace('core-default|garden)', 'core-default|garden|wind|tide|core)')
    return script.replace('case "$scenario" in\n', '''case "$scenario" in
replay)
    export GIZLET_SDK_AUTOPLAY=1 GIZLET_SDK_FIXED_DELTA_MS=50 GIZLET_SDK_FRAMES=30000
    unset GIZLET_SDK_SCREENSHOT
    ;;
''')


def helper_start_script():
    return original_helpers().replace('/tmp/energy-island-collision', PREFIX)


c.validation_script, c.helper_start_script = validation_script, helper_start_script


def baseline(remote):
    result = remote.sh('set -eu\ncat /proc/sys/kernel/random/boot_id\nsha256sum ' + c.NORMAL +
        '/island.save ' + c.NORMAL + '/island.previous\ngizlet input resolve --json', 'baseline')
    expected = json.loads((EVIDENCE / 'initial-readonly.json').read_text())
    assert result['stdout'].splitlines()[0] == expected['stdout'].splitlines()[0], '设备boot变化，先重新保全'
    assert c.normal_hashes(result['stdout']) == c.normal_hashes(expected['stdout']), '正式两档变化，停止启动'
    if not path('baseline', '.json').exists():
        record('baseline', result)
    record('baseline-latest', result)


c.baseline = baseline


def prepare(source):
    assert c.sha256(source.read_bytes()) == SOURCE_SHA, '源包不是本轮冻结候选'
    c.bundle(source)
    candidate = c.candidate()
    assert candidate['source_sha256'] == SOURCE_SHA and candidate['elf_sha256'] == ELF_SHA
    candidate['scope'] = '同源ELF、原资源不变；当前完整分帧Replay、短场与供能负载；不代表实体体验'
    record('candidate', candidate)
    c.helpers()
    original = {}
    for suffix, local in (('save', 'normal-current.save'), ('previous', 'normal-previous.save')):
        original[suffix] = c.snapshot((EVIDENCE / local).read_bytes())
    expected = c.normal_hashes(json.loads((EVIDENCE / 'initial-readonly.json').read_text())['stdout'])
    assert {key:value['sha256'] for key,value in original.items()} == expected
    record('original-preserved', original)
    print('新临时包／工具已构建，正式两档长度及FNV已验证；尚未安装或启动。', flush=True)


def finish(remote, scenario, label, app_pid, screenshots=True, seconds=30):
    c.wait_finished(remote, PREFIX + '-' + scenario, label, app_pid, seconds, 5 if screenshots else 10)
    rows, summary = c.collect(remote, scenario, label, screenshots)
    assert summary['fnv_verified'] and summary['current_equals_final']
    c.baseline(remote)
    return rows, summary


def run_repair(remote, case, batch):
    label = batch + case
    assert not path(label + '-start', '.json').exists(), '本场已存在，不重开'
    place, scenario, cost = {
        'wind-repair': (3, 'wind', [3, 4, 0, 1, 2]),
        'tide-repair': (4, 'tide', [2, 5, 0, 1, 2]),
        'core-repair': (5, 'core', [0, 6, 0, 2, 3]),
    }[case]
    base, app_pid, supervisor = c.start(remote, scenario, label)
    time.sleep(3)
    events = c.tap('BTN_EAST', 300) + c.tap('BTN_EAST', 3200)
    events += c.tap('BTN_EAST', 300) + c.tap('BTN_SOUTH', 1800) + c.menu_exit()
    c.send(remote, events, label, app_pid, supervisor)
    rows, summary = finish(remote, scenario, label, app_pid)
    feedback = next(row for row in rows if row.get('event') == 'feedback_totals')
    assert feedback['repair_started'] == 1 and feedback['ending'] == 0
    seed = c.candidate()['seeds'][scenario + '.save']['body']
    seed_inventory = next(line.split() for line in seed.splitlines() if line.startswith('inventory '))
    inventory = [int(seed_inventory[index]) - amount for index, amount in zip((2, 4, 6, 8, 10), cost)]
    expected = 'inventory wood %d stone %d crystal %d brace %d wire %d\n' % tuple(inventory)
    assert expected in summary['body'], '实际菜单修复扣料与契约不一致'
    place_id = ('sun_garden', 'wind_crossing', 'tide_gate', 'island_core')[place - 2]
    assert 'place ' + place_id + ' 1 1 ' in summary['body']
    assert any(row.get('panel_after') == 4 for row in rows)
    record(label + '-repair-check', {'one_cost': True, 'one_feedback': True,
        'inventory': inventory, 'place': place_id, 'scope': '诊断库存/前置，真实A打开/确认/B反馈/菜单退出'})
    c.progress(label, 'collected', generation=summary['generation'])


def run_replay(remote, batch):
    label = batch + 'replay'
    assert not path(label + '-start', '.json').exists(), '本场已存在，不重开'
    base, app_pid, supervisor = c.start(remote, 'replay', label)
    record(label + '-first-sample', c.sample(remote, base, label, app_pid, 0))
    rows, summary = finish(remote, 'replay', label, app_pid, False, 1100)
    metrics = next(row for row in rows if 'target_fps' in row)
    character = next(row for row in rows if row.get('event') == 'character_totals')
    assert metrics['replay_complete'] and metrics['frames'] < 30000 and metrics['fixed_delta_ms'] == 50
    assert character['fallbacks'] == 0, '真实路线依赖安全调位'
    body = summary['body']
    for place in ('landing_workshop', 'meadow_camp', 'sun_garden', 'wind_crossing', 'tide_gate', 'island_core'):
        assert 'place ' + place + ' 1 ' in body
    for place in ('sun_garden', 'wind_crossing', 'tide_gate', 'island_core'):
        assert 'place ' + place + ' 1 1 ' in body
    assert 'upgrades 1 1\n' in body
    assert 'records 4 memory_seed memory_chime memory_tide memory_home\n' in body
    assert 'ending 1\n' in body
    record(label + '-complete-check', {'six_discovered': True, 'four_repaired': True,
        'two_upgrades': True, 'four_records': True, 'ending_seen': True,
        'fallbacks': 0, 'scope': '实际Game走路/采集/制造/事务；自动诊断，不代替玩家按钮闭环'})
    c.progress(label, 'collected', generation=summary['generation'], frames=metrics['frames'])


def run_hop_freeze(remote, batch):
    label = batch + 'hop-freeze'
    assert not path(label + '-start', '.json').exists(), '本场已存在，不重开'
    scenario = 'core-default'
    base, app_pid, supervisor = c.start(remote, scenario, label)
    time.sleep(3)
    events = c.tap('BTN_NORTH', 120) + c.tap('BTN_START', 800)
    events += c.tap('BTN_DPAD_DOWN') * 4 + c.tap('BTN_EAST', 400)
    c.send(remote, events, label, app_pid, supervisor)
    rows, summary = finish(remote, scenario, label, app_pid)
    seed = c.candidate()['seeds'][scenario + '.save']['body']
    initial = next(line.split() for line in seed.splitlines() if line.startswith('player '))
    final = next(line.split() for line in summary['body'].splitlines() if line.startswith('player '))
    rise = float(final[2]) - float(initial[2])
    assert rise > 0.25 and any(row.get('panel_after') == 2 for row in rows), '小跳未在空中冻结'
    record(label + '-jump-check', {'rise_m': rise, 'paused_in_air': True,
        'scope': '真实输入及模拟腾空/暂停，非实体按键手感'})
    c.progress(label, 'collected', generation=summary['generation'])


def run_axes(remote, case, batch):
    label = batch + case
    assert not path(label + '-start', '.json').exists(), '本场已存在，不重开'
    direction = 1 if case == 'right-positive' else -1
    scenario = 'core-default'
    base, app_pid, supervisor = c.start(remote, scenario, label)
    time.sleep(3)
    events = [(3, c.code('ABS_RX'), direction * 32767, 650), (3, c.code('ABS_RX'), 0, 300),
              (3, c.code('ABS_RY'), direction * 32767, 500), (3, c.code('ABS_RY'), 0, 300)]
    c.send(remote, events + c.menu_exit(), label, app_pid, supervisor)
    rows, summary = finish(remote, scenario, label, app_pid)
    seed = c.candidate()['seeds'][scenario + '.save']['body']
    initial = next(line.split() for line in seed.splitlines() if line.startswith('player '))
    final = next(line.split() for line in summary['body'].splitlines() if line.startswith('player '))
    yaw_change, pitch_change = float(final[5]) - float(initial[5]), float(final[6]) - float(initial[6])
    assert direction * yaw_change < -0.2 and direction * pitch_change < -0.02, '真实右轴反向不符'
    record(label + '-axes-check', {'direction': direction, 'yaw_change': yaw_change,
        'pitch_change': pitch_change, 'scope': '真实官方输入与受测进程状态；不代替实体摇杆手感'})
    c.progress(label, 'collected', generation=summary['generation'])


def run_ending(remote, batch):
    label = batch + 'ending-menu'
    assert not path(label + '-start', '.json').exists(), '本场已存在，不重开'
    scenario = 'core'
    base, app_pid, supervisor = c.start(remote, scenario, label)
    time.sleep(3)
    events = c.tap('BTN_EAST', 300) + c.tap('BTN_EAST', 3200) + c.tap('BTN_SOUTH', 1800)
    for repeat in range(2):
        events += c.tap('BTN_EAST', 300) + c.tap('BTN_DPAD_DOWN', 300) + c.tap('BTN_EAST', 400)
        events += c.tap('BTN_EAST', 400) + c.tap('BTN_EAST', 1000)
    c.send(remote, events + c.tap('BTN_SOUTH', 400) + c.menu_exit(), label, app_pid, supervisor)
    rows, summary = finish(remote, scenario, label, app_pid)
    totals = next(row for row in rows if row.get('event') == 'feedback_totals')
    assert totals['repair_started'] == totals['ending'] == 1, '结尾回看重复提交或反馈缺失'
    assert 'ending 1\n' in summary['body'] and any(row.get('panel_after') == 8 for row in rows)
    assert 'inventory wood 91 stone 83 crystal 100 brace 95 wire 92\n' in summary['body']
    record(label + '-ending-check', {'one_repair': True, 'one_ending': True,
        'actual_ending_panel': True, 'repeated_read': True,
        'scope': '诊断前置与库存，真实修复/结尾两页/回看/普通退出'})
    c.progress(label, 'collected', generation=summary['generation'])


def run_wall_contact(remote, batch):
    label = batch + 'wall-contact'
    assert not path(label + '-start', '.json').exists(), '本场已存在，不重开'
    scenario = 'core-default'
    base, app_pid, supervisor = c.start(remote, scenario, label)
    time.sleep(3)
    events = [(3, c.code('ABS_Y'), -32767, 3000), (3, c.code('ABS_Y'), 0, 1000)]
    c.send(remote, events + c.menu_exit(), label, app_pid, supervisor)
    rows, summary = finish(remote, scenario, label, app_pid)
    seed = c.candidate()['seeds'][scenario + '.save']['body']
    initial = next(line.split() for line in seed.splitlines() if line.startswith('player '))
    final = next(line.split() for line in summary['body'].splitlines() if line.startswith('player '))
    forward = float(initial[3]) - float(final[3])
    assert 0.5 < forward < 6 and abs(float(final[1]) - float(initial[1])) < 0.1
    reference = subprocess.check_output([str(BUILD / 'wall-probe'), str(path(label, '-final.save'))],
                                        cwd=PROJECT, text=True)
    geometry = json.loads(reference)
    assert geometry['clear'] and geometry['static_ahead_hit'] and geometry['static_converged']
    inputs = [PROJECT / 'src' / name for name in ('game.cpp', 'production_content.cpp', 'game.hpp', 'world_geometry.cpp',
              'world_geometry.hpp', 'character_geometry.hpp', 'model_geometry.cpp',
              'model_geometry.hpp', 'content.cpp', 'content.hpp', 'facility_pose.hpp')]
    inputs += [PROJECT / 'tools/device-wall-probe.cpp']
    for model in ('workshop', 'sun-garden', 'windmill', 'tide-gate', 'island-core'):
        inputs += [PROJECT / 'assets/models' / (model + suffix) for suffix in ('.eim', '.eim.geom')]
    record(label + '-geometry-check', {'snapshot_sha256': summary['sha256'], 'physical_device': False,
        'final_clear': geometry['clear'], 'ahead_hit': geometry['static_ahead_hit'],
        'ahead_converged': geometry['static_converged'], 'ahead_distance_m': 0.16,
        'reference': geometry, 'sources': {str(p.relative_to(PROJECT)): c.sha256(p.read_bytes()) for p in inputs},
        'scope': '实际Native最终位置的CPU同源几何引用，非实机插桩'})
    record(label + '-wall-check', {'native_forward_m': forward, 'requested_seconds': 3,
        'unobstructed_distance_m': 9.6, 'actual_input_receipt': True,
        'scope': '持续实际前进后停止在中枢实体前，CPU引用证明终点无穿入及前方静态障碍'})
    c.progress(label, 'collected', generation=summary['generation'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('prepare', 'run', 'cleanup'))
    parser.add_argument('--source', type=Path)
    parser.add_argument('--batch', default='run-' + time.strftime('%Y%m%d-%H%M%S', time.gmtime()))
    parser.add_argument('--cases', nargs='+', choices=(*c.CASES, 'wind-repair', 'tide-repair', 'core-repair',
        'replay', 'hop-freeze', 'right-positive', 'right-negative', 'ending-menu', 'wall-contact'),
        default=['shelter-diagonal', 'shelter-orbit', 'wall-contact', 'shelter-hop', 'safe-return',
                 'garden-repair', 'wind-repair', 'tide-repair', 'core-repair',
                 'core-lifecycle', 'camera-continue', 'core-menu-exit', 'hop-freeze',
                 'right-positive', 'right-negative', 'ending-menu',
                 'combined', 'coast', 'wind-load', 'replay'])
    args = parser.parse_args()
    BUILD.mkdir(parents=True, exist_ok=True)
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    if args.action == 'prepare':
        if not args.source: parser.error('prepare需要--source冻结原生包')
        prepare(args.source.resolve())
        return
    assert re.fullmatch('[a-z0-9-]+', args.batch)
    batch = args.batch.rstrip('-') + '-'
    remote = c.Remote()
    try:
        baseline(remote)
        if args.action == 'cleanup':
            c.cleanup(remote)
            files = [PREFIX + '-' + scenario + suffix for scenario in ('wind', 'tide', 'core', 'replay', 'hop')
                     for suffix in ('.log', '.save', '.png')]
            record('cleanup-extra', remote.sh('rm -f -- ' + ' '.join(shlex.quote(name) for name in files),
                                             'cleanup-extra'))
            return
        record(batch + 'config', {'cases': args.cases, 'batch': batch, 'app': APP,
            'elf_sha256': ELF_SHA, 'scope': '有限同源诊断，未替代实体体验'})
        for case in args.cases:
            try:
                if case == 'replay': run_replay(remote, batch)
                elif case == 'wall-contact': run_wall_contact(remote, batch)
                elif case == 'hop-freeze': run_hop_freeze(remote, batch)
                elif case in ('right-positive', 'right-negative'): run_axes(remote, case, batch)
                elif case == 'ending-menu': run_ending(remote, batch)
                elif case in ('wind-repair', 'tide-repair', 'core-repair'): run_repair(remote, case, batch)
                else:
                    c.run_case(remote, case, batch)
                    baseline(remote)
            except Exception as error:
                record(batch + case + '-runner-failure', {'case': case, 'error': repr(error),
                    'scope': '未收齐，停止批次；不盲重launch或清档'})
                raise
    finally:
        remote.close()


if __name__ == '__main__':
    main()
