#!/usr/bin/env python3
"""隔离测量启动／修复分项成本；同源包的profile开关比较不代替实体体验。"""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import shlex
import sys
import time

sys.dont_write_bytecode = True
PROJECT = Path(__file__).resolve().parent.parent
APP = 'io.github.jark006.energy-island-frame-cost-validation'
SAVE = '/run/gizlet/profile/apps/' + APP
BUILD = PROJECT / 'build/frame-cost-device/baseline'
EVIDENCE = PROJECT.parents[1] / 'docs/energy-island/p07/evidence/device-frame-cost/baseline'
PREFIX = '/tmp/energy-island-frame-cost-baseline'

spec = importlib.util.spec_from_file_location('frame_cost_performance_base',
                                            PROJECT / 'scripts/device_performance_supply.py')
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)
c = p.c
original_validation = c.validation_script
original_helpers = c.helper_start_script


def record(label, value):
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    path(label, '.json').write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n')


def path(label, suffix):
    return EVIDENCE / ('frame-cost-' + label + suffix)


def candidate():
    return json.loads(path('candidate', '.json').read_text())


def validation_script():
    script = original_validation().replace('/tmp/energy-island-performance', PREFIX)
    needle = 'scenario=$(cat ' + PREFIX + '-case)\n'
    assert script.count(needle) == 1
    return script.replace(needle, needle + 'export ENERGY_ISLAND_PROFILE=$(cat ' + PREFIX + '-profile)\n')


def helper_start_script():
    return original_helpers().replace('/tmp/energy-island-performance', PREFIX)


def configure(series):
    global BUILD, EVIDENCE, PREFIX
    assert re.fullmatch('[a-z0-9][a-z0-9-]{0,63}', series)
    BUILD = PROJECT / 'build/frame-cost-device' / series
    EVIDENCE = PROJECT.parents[1] / 'docs/energy-island/p07/evidence/device-frame-cost' / series
    PREFIX = '/tmp/energy-island-frame-cost-' + series
    BUILD.mkdir(parents=True, exist_ok=True)
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    for module in (p, c, c.d):
        module.BUILD, module.EVIDENCE, module.APP = BUILD, EVIDENCE, APP
        module.SAVE, module.PREFIX = SAVE, PREFIX
        module.record = record
    p.path = c.path = path
    p.baseline = c.baseline = baseline
    c.candidate = candidate
    c.validation_script = validation_script
    c.helper_start_script = helper_start_script


def baseline(remote, preserve=False):
    result = remote.sh('set -eu\ncat /proc/sys/kernel/random/boot_id\nsha256sum ' + c.NORMAL +
                       '/island.save ' + c.NORMAL + '/island.previous\ngizlet target\n'
                       'gizlet input resolve --json\nps -eo pid,ppid,uid,args', 'baseline')
    filename = path('baseline', '.json')
    actual = c.normal_hashes(result['stdout'])
    if filename.exists():
        expected = json.loads(filename.read_text())
        assert result['stdout'].splitlines()[0] == expected['stdout'].splitlines()[0], '设备boot变化，停止本批'
        assert actual == c.normal_hashes(expected['stdout']), '正式两档变化，停止本批'
        preserved = json.loads(path('original-preserved', '.json').read_text())
        assert {name: value['sha256'] for name, value in preserved.items()} == actual
        for name in ('save', 'previous'):
            assert c.snapshot(path('normal', '-' + name + '.save').read_bytes())['sha256'] == actual[name]
    else:
        assert preserve, '缺少只读基线；先执行install保全正式两档'
        assert not re.search(r'native-io\.github\.jark006\.energy-island[^ ]*/bin/energy-island$',
                             result['stdout'], re.M), '有能源岛Native正在运行，停止安装'
        record('baseline', result)
        snapshots = {}
        for name in ('save', 'previous'):
            destination = path('normal', '-' + name + '.save')
            assert not destination.exists(), '正式两档本地保全文件已存在'
            remote.download(c.NORMAL + '/island.' + name, destination, 'normal-' + name)
            snapshots[name] = c.snapshot(destination.read_bytes())
        assert {name: value['sha256'] for name, value in snapshots.items()} == actual
        record('original-preserved', snapshots)
        baseline(remote)
    record('baseline-latest', result)
    return result


def prepare(source):
    assert source.is_file(), '缺少冻结原生包'
    assert not path('candidate', '.json').exists(), '本series已有候选，请使用新--series保全历史'
    c.bundle(source)
    value = candidate()
    value['scope'] = '原ELF与原资源逐字节保留；启动／修复分项定位，不代表实体体验'
    value['series'] = BUILD.name
    value['source_code'] = {str(file.relative_to(PROJECT)): c.sha256(file.read_bytes())
                            for folder in ('src', 'scripts', 'tools')
                            for file in sorted((PROJECT / folder).rglob('*'))
                            if file.is_file() and '__pycache__' not in file.parts}
    record('candidate', value)
    c.helpers()
    print('本机临时包和输入／有界唤醒工具已构建；尚未设备安装。', flush=True)


def install(remote):
    assert not path('install-attempt', '.json').exists(), '本series已尝试安装；保全已知或未知回执，不重复安装'
    value = candidate()
    assert c.sha256((BUILD / 'bundle.gzl').read_bytes()) == value['bundle_sha256']
    baseline(remote, True)
    record('transfer', remote.upload(BUILD / 'bundle.gzl', value['remote_bundle'], 'transfer'))
    identity = remote.sh('sha256sum ' + shlex.quote(value['remote_bundle']), 'bundle-sha')
    assert identity['stdout'].split()[0] == value['bundle_sha256']
    record('bundle-sha', identity)
    record('install-attempt', {'bundle_sha256': value['bundle_sha256'], 'scope': '开始一次安装，未知回执不得自动重试'})
    record('install', remote.sh('gizlet install ' + shlex.quote(value['remote_bundle']), 'install', 60))
    helpers = json.loads((BUILD / 'helpers.json').read_text())
    for item in helpers['artifacts']:
        local = Path(item['local'])
        assert c.sha256(local.read_bytes()) == item['sha256']
        record('helper-' + item['name'] + '-transfer', remote.upload(local, item['remote'], 'helper-' + item['name']))
        result = remote.sh('sha256sum ' + shlex.quote(item['remote']) + '\nchmod 755 ' +
                           shlex.quote(item['remote']), 'helper-' + item['name'] + '-sha')
        assert result['stdout'].split()[0] == item['sha256']
        record('helper-' + item['name'] + '-sha', result)
    remote.upload(BUILD / 'start-input.sh', PREFIX + '-start-input.sh', 'helper-start-transfer')
    identity = remote.sh('sha256sum ' + PREFIX + '-start-input.sh', 'helper-start-sha')
    assert identity['stdout'].split()[0] == c.sha256((BUILD / 'start-input.sh').read_bytes())
    record('helper-start-sha', identity)
    record('helper-input-start', remote.sh('sh ' + PREFIX + '-start-input.sh', 'helper-input-start'))
    command = 'set -eu\nnohup sh -c ' + shlex.quote(PREFIX + '-awake 1800; printf "%s\\n" "$?" > ' +
                PREFIX + '-awake.status') + ' > ' + PREFIX + '-awake.log 2>&1 < /dev/null &\necho "$!"'
    record('helper-awake-start', remote.sh(command, 'helper-awake-start'))
    baseline(remote)


def run_case(remote, case, label, profile):
    assert not any(EVIDENCE.glob('frame-cost-' + label + '-*')), '本场标签已有证据，不重开或覆盖'
    baseline(remote)
    record(label + '-config', {'case': case, 'profile': profile, 'app': APP,
        'candidate_sha256': candidate()['bundle_sha256'], 'elf_sha256': candidate()['elf_sha256'],
        'scope': '同源实际Launcher与虚拟手柄；诊断库存／前置，不代替玩家完整闭环'})
    remote.sh('printf "%s\\n" ' + ('1' if profile else '0') + ' > ' + PREFIX +
              '-profile\nchmod 644 ' + PREFIX + '-profile', label + '-profile')
    base, app_pid, supervisor = c.start(remote, case, label)
    record(label + '-first-sample', c.sample(remote, base, label, app_pid, 0))
    if case == 'replay':
        c.wait_finished(remote, base, label, app_pid, 1100, 10)
    else:
        time.sleep(6)  # 首场加载曾达5.6秒；两种profile状态使用相同有界等待和输入。
        events = c.tap('BTN_EAST', 300) + c.tap('BTN_EAST', 3200)
        events += c.tap('BTN_EAST', 300) + c.tap('BTN_SOUTH', 1800) + c.menu_exit()
        c.send(remote, events, label, app_pid, supervisor)
        c.wait_finished(remote, base, label, app_pid, 30, 5)
    rows, summary = c.collect(remote, case, label, case != 'replay')
    assert summary['fnv_verified'] and summary['current_equals_final']
    metrics = next(row for row in rows if 'target_fps' in row)
    totals = next(row for row in rows if row.get('event') == 'feedback_totals')
    if case == 'replay':
        assert metrics['replay_complete'] and metrics['frames'] < 30000 and metrics['fixed_delta_ms'] == 50
        assert next(row for row in rows if row.get('event') == 'character_totals')['fallbacks'] == 0
        for place in ('landing_workshop', 'meadow_camp', 'sun_garden', 'wind_crossing', 'tide_gate', 'island_core'):
            assert 'place ' + place + ' 1 ' in summary['body']
        for place in ('sun_garden', 'wind_crossing', 'tide_gate', 'island_core'):
            assert 'place ' + place + ' 1 1 ' in summary['body']
        assert 'upgrades 1 1\n' in summary['body'] and 'ending 1\n' in summary['body']
        assert 'records 4 memory_seed memory_chime memory_tide memory_home\n' in summary['body']
    else:
        assert totals['repair_started'] == 1 and totals['ending'] == 0
        cost, place_id = {'garden': ([4, 2, 0, 1, 1], 'sun_garden'),
                          'wind': ([3, 4, 0, 1, 2], 'wind_crossing'),
                          'core': ([0, 6, 0, 2, 3], 'island_core')}[case]
        seed = candidate()['seeds'][case + '.save']['body']
        initial = next(line.split() for line in seed.splitlines() if line.startswith('inventory '))
        inventory = [int(initial[index]) - amount for index, amount in zip((2, 4, 6, 8, 10), cost)]
        assert 'inventory wood %d stone %d crystal %d brace %d wire %d\n' % tuple(inventory) in summary['body']
        assert 'place ' + place_id + ' 1 1 ' in summary['body']
        assert any(row.get('panel_after') == 4 for row in rows)
        record(label + '-repair-check', {'one_cost': True, 'one_feedback': True, 'inventory': inventory})
    profiles = [row for row in rows if row.get('event') == 'operation_profile']
    assert bool(profiles) == profile, 'profile开关与日志不一致'
    record(label + '-profiles', profiles)
    baseline(remote)
    c.progress(label, 'collected', generation=summary['generation'], frames=metrics['frames'])


def cleanup(remote):
    baseline(remote)
    c.cleanup(remote)
    paths = [PREFIX + '-profile']
    for case in ('wind', 'core', 'replay'):
        paths += [PREFIX + '-' + case + suffix for suffix in ('.log', '.save', '.png')]
    record('cleanup-extra', remote.sh('rm -f -- ' + ' '.join(shlex.quote(item) for item in paths), 'cleanup-extra'))
    cleanup_profile(remote)
    baseline(remote)


def cleanup_profile(remote):
    # rm不跟随最终或内部符号链接；仅删除固定临时ID，不依赖设备Python。
    assert SAVE == '/run/gizlet/profile/apps/' + APP
    command = 'set -eu\nrm -rf -- ' + shlex.quote(SAVE) + '\n'
    command += 'test ! -e ' + shlex.quote(SAVE) + '\ntest ! -L ' + shlex.quote(SAVE)
    record('cleanup-profile', remote.sh(command, 'cleanup-profile'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('prepare', 'install', 'run', 'cleanup'))
    parser.add_argument('--source', type=Path)
    parser.add_argument('--series', default='baseline', help='每个冻结候选独立目录；小写字母、数字、连字符')
    parser.add_argument('--cases', nargs='+', choices=('garden', 'wind', 'core', 'replay'), default=['garden'])
    parser.add_argument('--profile', choices=('on', 'off'), default='on')
    parser.add_argument('--label', '--batch', dest='label', default=time.strftime('%Y%m%d-%H%M%S', time.gmtime()))
    args = parser.parse_args()
    configure(args.series)
    assert re.fullmatch('[a-z0-9][a-z0-9-]{0,95}', args.label)
    if args.action == 'prepare':
        if args.source is None:
            parser.error('prepare需要--source冻结原生包')
        prepare(args.source.resolve())
        return
    remote = c.Remote()
    try:
        if args.action == 'install':
            install(remote)
        elif args.action == 'cleanup':
            cleanup(remote)
        else:
            for case in args.cases:
                label = args.label.rstrip('-') + '-' + case + '-profile-' + args.profile
                try:
                    run_case(remote, case, label, args.profile == 'on')
                except Exception as error:
                    record(label + '-runner-failure', {'case': case, 'error': repr(error),
                        'scope': '本场未收齐，停止批次；保全失败，不自动重开或清档'})
                    raise
    finally:
        remote.close()


if __name__ == '__main__':
    main()
