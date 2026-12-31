#!/usr/bin/env python3
"""隔离碰撞候选的真机采证；bundle/helpers仅操作本机，run/cleanup使用root SSH。"""
import argparse
import copy
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import time
import zipfile

sys.dont_write_bytecode = True
PROJECT = Path(__file__).resolve().parent.parent
BUILD = PROJECT / 'build/collision-device'
EVIDENCE = PROJECT.parents[1] / 'docs/energy-island/p07/evidence/collision-device'
APP = 'io.github.jark006.energy-island-collision-validation'
SAVE = '/run/gizlet/profile/apps/' + APP
NORMAL = '/run/gizlet/profile/apps/io.github.jark006.energy-island'
PREFIX = '/tmp/energy-island-collision'
SESSION = '/run/gizlet-session.log'
CASES = ('shelter-diagonal', 'shelter-orbit', 'core-lifecycle', 'camera-continue',
         'core-menu-exit', 'wall-walk', 'shelter-hop', 'safe-return', 'garden-repair',
         'combined', 'coast', 'wind-load')
LOADS = ('combined', 'coast', 'wind-load')

spec = importlib.util.spec_from_file_location('collision_camera_base',
                                             PROJECT / 'scripts/device-camera.py')
d = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d)
d.BUILD, d.EVIDENCE, d.APP, d.SAVE, d.PREFIX = BUILD, EVIDENCE, APP, SAVE, PREFIX
sha256, snapshot = d.sha256, d.snapshot


def record(label, value):
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    (EVIDENCE / ('collision-device-' + label + '.json')).write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + '\n')


d.record = record


def path(label, suffix):
    return EVIDENCE / ('collision-device-' + label + suffix)


def progress(label, stage, **extra):
    value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
             'case': label, 'stage': stage, **extra}
    record('progress', value)
    print(json.dumps(value, ensure_ascii=False), flush=True)


def candidate():
    # 主Agent先部署的同源包保留其原凭据；工具自测包不可冒充已部署包。
    deployed = EVIDENCE / 'camera-device-candidate.json'
    source = deployed if deployed.exists() else path('candidate', '.json')
    return json.loads(source.read_text())


class Remote(d.Remote):
    """只复用已有SSH凭据入口；所有调用记录写入本批隔离目录。"""
    def run(self, program, arguments, timeout, label):
        began = time.monotonic()
        try:
            result = subprocess.run(['setsid', '-w', program, *self.options, *arguments],
                                    env=self.env, capture_output=True, timeout=timeout)
            value = {'exit_code': result.returncode, 'stdout': result.stdout.decode(errors='replace'),
                     'stderr': result.stderr.decode(errors='replace')}
        except subprocess.TimeoutExpired as error:
            value = {'exit_code': None, 'timed_out': True,
                     'stdout': (error.stdout or b'').decode(errors='replace'),
                     'stderr': (error.stderr or b'').decode(errors='replace')}
        value.update(utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                     transport=program, arguments=arguments,
                     duration_seconds=time.monotonic() - began)
        with (EVIDENCE / 'collision-device-calls.jsonl').open('a') as output:
            output.write(json.dumps({'label': label, **value}, ensure_ascii=False) + '\n')
        if value['exit_code'] != 0:
            record(label + '-failure', value)
            raise RuntimeError(json.dumps(value, ensure_ascii=False))
        return value

    def download(self, source, destination, label):
        began = time.monotonic()
        result = subprocess.run(['setsid', '-w', 'ssh', *self.options,
                                 'root@192.168.43.201', 'cat -- ' + shlex.quote(source)],
                                env=self.env, capture_output=True, timeout=40)
        value = {'source': source, 'destination': str(destination),
                 'exit_code': result.returncode, 'bytes': len(result.stdout),
                 'sha256': sha256(result.stdout), 'duration_seconds': time.monotonic() - began,
                 'stderr': result.stderr.decode(errors='replace')}
        record(label + '-download', value)
        if result.returncode:
            raise RuntimeError(json.dumps(value, ensure_ascii=False))
        identity = self.sh('sha256sum ' + shlex.quote(source), label + '-download-sha')
        assert identity['stdout'].split()[0] == value['sha256']
        destination.write_bytes(result.stdout)
        return value


def validation_script():
    return '''#!/bin/sh
set -eu
scenario=$(cat /tmp/energy-island-collision-case)
export GIZLET_SDK_AUDIO=1 ENERGY_ISLAND_TEST_SAVE=1 GIZLET_SDK_AUTOPLAY=0
export GIZLET_SDK_FIXED_DELTA_MS=0 GIZLET_SDK_FRAMES=6000 GIZLET_SDK_DEBUG_STATE=play
export ENERGY_ISLAND_STATE_OUT="/tmp/energy-island-collision-$scenario.save"
export GIZLET_SDK_SCREENSHOT="/tmp/energy-island-collision-$scenario.png"
unset ENERGY_ISLAND_CAPTURE_SAVE GIZLET_SDK_FPS
case "$scenario" in
combined|coast|wind-load)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/collision-seeds/$scenario.save"
    export GIZLET_SDK_FRAMES=1800
    unset GIZLET_SDK_SCREENSHOT
    ;;
camera-continue)
    unset GIZLET_SDK_DEBUG_STATE
    ;;
shelter-diagonal|workshop-crossing|core-close|core-default|garden)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/collision-seeds/$scenario.save"
    ;;
*) echo "未知碰撞诊断场: $scenario" >&2; exit 64 ;;
esac
exec "$GIZLET_RUNTIME_1/bin/gizlet-run" "$GIZLET_APP_DIR/bin/energy-island" > "/tmp/energy-island-collision-$scenario.log" 2>&1
'''


def bundle(source):
    """同源种子单独编译；正式ELF及其原有资源逐字节保留。"""
    source = source.resolve()
    BUILD.mkdir(parents=True, exist_ok=True)
    before = Path.cwd()
    try:
        os.chdir(PROJECT)
        seed_report = d.generate_seeds()
    finally:
        os.chdir(before)
    frozen = BUILD / 'frozen.gzl'
    frozen.write_bytes(source.read_bytes())
    with zipfile.ZipFile(frozen) as archive:
        assert len(archive.namelist()) == len(set(archive.namelist()))
        entries = {info.filename: (archive.read(info), copy.copy(info))
                   for info in archive.infolist() if info.filename != 'CHECKSUMS'}
    original = {name: data for name, (data, _) in entries.items()}
    manifest = json.loads(entries['manifest.json'][0])
    assert manifest['id'] == 'io.github.jark006.energy-island'
    manifest.update(id=APP, name='Energy Island Collision Validation',
                    names={'zh-CN': '能源岛碰撞内部验证'}, entry='bin/validation.sh')
    entries['manifest.json'] = (json.dumps(manifest, ensure_ascii=False, indent=2).encode() + b'\n',
                                entries['manifest.json'][1])

    def add(name, data, mode=0o644):
        assert name not in entries
        info = zipfile.ZipInfo(name, (2024, 1, 1, 0, 0, 0))
        info.create_system = 3
        info.external_attr = (0o100000 | mode) << 16
        entries[name] = (data, info)

    seeds = sorted((BUILD / 'seeds').glob('*.save'))
    for seed in seeds:
        snapshot(seed.read_bytes())
        add('assets/collision-seeds/' + seed.name, seed.read_bytes())
    script = validation_script()
    subprocess.run(['sh', '-n'], input=script.encode(), check=True)
    add('bin/validation.sh', script.encode(), 0o755)
    add('CHECKSUMS', ''.join(f'{sha256(data)}  {name}\n'
                            for name, (data, _) in sorted(entries.items())).encode())
    output = BUILD / 'bundle.gzl'
    with zipfile.ZipFile(output, 'w', compression=zipfile.ZIP_DEFLATED,
                         compresslevel=9, allowZip64=False) as archive:
        for name, (data, info) in sorted(entries.items()):
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)
    with zipfile.ZipFile(output) as archive:
        for name, data in original.items():
            if name != 'manifest.json':
                assert archive.read(name) == data, name
        for line in archive.read('CHECKSUMS').decode().splitlines():
            digest, name = line.split('  ', 1)
            assert sha256(archive.read(name)) == digest, name
    value = {'source': str(source), 'source_sha256': sha256(frozen.read_bytes()),
             'bundle': str(output), 'bundle_sha256': sha256(output.read_bytes()),
             'elf_sha256': sha256(original['bin/energy-island']),
             'app': APP, 'remote_bundle': PREFIX + '-bundle.gzl',
             'original_payload_unchanged': True, 'original_files_verified': len(original) - 1,
             'checksums_verified': True, 'script': script, 'seed_generation': seed_report,
             'seeds': {seed.name: snapshot(seed.read_bytes()) for seed in seeds},
             'scope': '诊断前置与库存不算玩家成果；没有运行8425帧Replay'}
    record('candidate', value)
    (BUILD / 'candidate.json').write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps({key: value[key] for key in ('bundle', 'source_sha256', 'bundle_sha256',
                                                'elf_sha256', 'remote_bundle')}, ensure_ascii=False))


def helper_start_script():
    return '''#!/bin/sh
set -eu
chmod 755 /tmp/energy-island-collision-input
test ! -e /tmp/energy-island-collision-input.sock
nohup sh -c '/tmp/energy-island-collision-input; printf "%s\\n" "$?" > /tmp/energy-island-collision-input.status' > /tmp/energy-island-collision-input.log 2>&1 < /dev/null &
echo "$!"
count=0
while test ! -f /tmp/energy-island-collision-input.ready; do
    count=$((count+1)); test "$count" -le 30; sleep 0.1
done
cat /tmp/energy-island-collision-input.ready
'''


def helpers():
    BUILD.mkdir(parents=True, exist_ok=True)
    original = (PROJECT / 'tools/device_input_probe.cpp').read_bytes()
    derived = original
    replacements = {b'native-io.github.jark006.energy-island-validation-': ('native-' + APP + '-').encode(),
                    b'/tmp/energy-island-input.sock': (PREFIX + '-input.sock').encode(),
                    b'/tmp/energy-island-input.ready': (PREFIX + '-input.ready').encode(),
                    b'energy-island-qa': b'energy-collision'}
    for old, new in replacements.items():
        assert old in derived
        derived = derived.replace(old, new)
    # 原名称比较长度是16字节；新名称同为16字节，保持匹配规则。
    assert len(b'energy-collision') == 16
    source = BUILD / 'collision-input-probe.cpp'
    source.write_bytes(derived)
    artifacts = []
    for name, cpp in (('input', source), ('awake', PROJECT / 'tools/device_awake.cpp')):
        output = BUILD / ('qa-' + name)
        subprocess.run(['aarch64-linux-gnu-g++', '-std=c++23', '-O2', '-Wall', '-Wextra',
                        '-Wpedantic', '-Werror', str(cpp), '-o', str(output)], check=True)
        artifacts.append({'name': name, 'local': str(output), 'remote': PREFIX + '-' + name,
                          'sha256': sha256(output.read_bytes())})
    script = helper_start_script()
    subprocess.run(['sh', '-n'], input=script.encode(), check=True)
    (BUILD / 'start-input.sh').write_text(script)
    (BUILD / 'start-input.sh').chmod(0o755)
    value = {'artifacts': artifacts, 'start_input': script,
             'original_input_source_sha256': sha256(original), 'derived_input_source_sha256': sha256(derived),
             'input_socket': PREFIX + '-input.sock', 'input_ready': PREFIX + '-input.ready',
             'scope': '仅本机构建；主Agent上传并启动input，已有awake租约时不启动第二份'}
    record('helpers', value)
    (BUILD / 'helpers.json').write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(value, ensure_ascii=False, indent=2))


def normal_hashes(text):
    found = re.findall(r'^([0-9a-f]{64})  ' + re.escape(NORMAL) + r'/island\.(save|previous)$', text, re.M)
    assert len(found) == 2
    return {name: digest for digest, name in found}


def baseline(remote):
    result = remote.sh('set -eu\ncat /proc/sys/kernel/random/boot_id\nsha256sum ' + NORMAL +
                       '/island.save ' + NORMAL + '/island.previous\ngizlet input resolve --json', 'baseline')
    actual = normal_hashes(result['stdout'])
    filename = path('baseline', '.json')
    if filename.exists():
        expected = normal_hashes(json.loads(filename.read_text())['stdout'])
    else:
        # 本轮主Agent已保全的新启动普通档；不用历史镜头批次的9b520/73c2。
        protected = EVIDENCE.parent / 'collision-device-baseline.json'
        source = json.loads(protected.read_text())
        expected = {name.removeprefix('island.'): item['sha256']
                    for name, item in source['original'].items()}
    assert actual == expected, '普通存档与本轮保全基线不一致，停止启动'
    if not filename.exists():
        record('baseline', result)
    record('baseline-latest', result)


HEADER = Path('/usr/include/linux/input-event-codes.h').read_text()


def code(name):
    return int(re.search(r'^#define\s+' + name + r'\s+(0x[0-9a-fA-F]+|[0-9]+)\b', HEADER, re.M)[1], 0)


def tap(name, wait=180):
    return [(1, code(name), 1, 100), (1, code(name), 0, wait)]


def menu_exit():
    return tap('BTN_START') + tap('BTN_DPAD_DOWN') * 4 + tap('BTN_EAST', 400)


def sample_command(base, app_pid=None):
    pattern = 'native-' + APP + r'-.*\/bin\/energy-island$'
    command = "date -u +%FT%TZ\nps -eo pid,ppid,uid,args | awk '$NF ~ /" + pattern
    command += r'''/ {print; p=$1; system("sed -n \"/VmRSS:/p; /VmHWM:/p; /Threads:/p; /NoNewPrivs:/p; /TracerPid:/p\" /proc/"p"/status"); system("sha256sum "$NF)}'
head -4 /proc/meminfo
if test -r /sys/class/devfreq/ff400000.gpu/cur_freq; then cat /sys/class/devfreq/ff400000.gpu/cur_freq; fi
'''
    command += 'tail -4 ' + base + '.log 2>/dev/null || true\n'
    command += 'if test -f ' + base + '.save; then echo COLLISION_SCENE_FINISHED; fi\n'
    if app_pid:
        command += 'if test -r /proc/' + str(app_pid) + '/status; then echo COLLISION_NATIVE_ALIVE; fi\n'
    return command


def sample(remote, base, label, app_pid, index):
    result = remote.sh(sample_command(base, app_pid), label + '-sample-' + str(index))
    if 'VmHWM:' in result['stdout']:
        assert candidate()['elf_sha256'] in result['stdout']
        assert re.search(r'^\s*' + str(app_pid) + r'\s+', result['stdout'], re.M)
        assert re.search(r'NoNewPrivs:\s+1\b', result['stdout'])
        assert re.search(r'TracerPid:\s+0\b', result['stdout'])
    return result


def start(remote, scenario, label, keep=False):
    base = PREFIX + '-' + scenario
    # 启动前记下本boot日志字节偏移；后续只认该偏移之后的本场一对日志。
    log = remote.sh('set -eu\ncat /proc/sys/kernel/random/boot_id\nwc -c < ' + SESSION,
                    label + '-session-before')
    lines = log['stdout'].splitlines()
    boot, offset = lines[0], int(lines[1])
    record(label + '-session-before', {'boot_id': boot, 'offset': offset, 'result': log})
    command = 'set -eu\n'
    command += "test -z \"$(ps -eo args | awk '$NF ~ /native-" + APP
    command += r'''-.*\/bin\/energy-island$/ {print}')"''' + '\n'
    command += 'test -S ' + PREFIX + '-input.sock\n'
    if not keep:
        command += 'rm -f ' + SAVE + '/island.save ' + SAVE + '/island.previous\n'
    command += 'rm -f ' + base + '.log ' + base + '.save ' + base + '.png\n'
    command += 'printf "%s\\n" ' + shlex.quote(scenario) + ' > ' + PREFIX + '-case\n'
    command += 'chmod 644 ' + PREFIX + '-case\ngizlet start ' + APP
    record(label + '-start', remote.sh(command, label + '-start'))
    for attempt in range(15):
        result = remote.sh(sample_command(base), label + '-startup-' + str(attempt))
        if candidate()['elf_sha256'] in result['stdout']:
            match = re.search(r'^\s*(\d+)\s+(\d+)\s+\d+\s+.*native-' + re.escape(APP), result['stdout'], re.M)
            assert match and re.search(r'TracerPid:\s+0\b', result['stdout'])
            app_pid, supervisor_pid = map(int, match.groups())
            record(label + '-identity', {**result, 'app_pid': app_pid, 'supervisor_pid': supervisor_pid})
            return base, app_pid, supervisor_pid
        time.sleep(1)
    raise RuntimeError('15次有限身份探测未收齐；不得盲重launch或清档')


def send(remote, events, label, app_pid, supervisor_pid, terminate=False):
    request = ''.join(f'{kind} {button} {value} {delay}\n' for kind, button, value, delay in events)
    assert len(request.encode()) < 8192
    command = 'set -eu\n' + PREFIX + '-input ' + shlex.quote(request)
    if terminate:
        command += '\nstarted_ns=$(date +%s%N)\nkill -TERM ' + str(app_pid) + '\n'
        command += 'count=0\nwhile kill -0 ' + str(app_pid) + ' 2>/dev/null || kill -0 '
        command += str(supervisor_pid) + ' 2>/dev/null; do\n'
        command += 'count=$((count+1)); test "$count" -le 100; sleep 0.05\ndone\n'
        command += 'printf "SIGTERM process_and_supervisor_exit_ms=%s\\n" "$((($(date +%s%N)-started_ns)/1000000))"\n'
    result = remote.sh(command, label + '-input', 50)
    record(label + '-input-actions', {'events': request, 'result': result,
                                      'terminated_after_input': terminate})
    assert result['stdout'].startswith('OK\n')


def launcher(remote, label):
    before = json.loads(path(label + '-session-before', '.json').read_text())
    command = 'set -eu\ntest "$(cat /proc/sys/kernel/random/boot_id)" = '
    command += shlex.quote(before['boot_id']) + '\n'
    command += 'test "$(wc -c < ' + SESSION + ')" -ge ' + str(before['offset']) + '\n'
    command += 'tail -c +' + str(before['offset'] + 1) + ' ' + SESSION
    starting = 'Gizlet launcher: starting ' + APP
    finished = 'Gizlet launcher: ' + APP + ' finished with status 0'
    for attempt in range(30):
        result = remote.sh(command, label + '-launcher-' + str(attempt), 8)
        path(label + '-launcher', '.log').write_text(result['stdout'])
        relevant = [line for line in result['stdout'].splitlines() if 'Gizlet launcher:' in line and APP in line]
        starts = [i for i, line in enumerate(relevant) if starting in line]
        if len(starts) > 1:
            raise RuntimeError('同偏移后出现多个本ID启动；本场Launcher归属不再唯一')
        if starts and any(finished in line for line in relevant[starts[0] + 1:]):
            record(label + '-launcher', {**result, 'source': '本boot启动前字节偏移后的实际Launcher日志',
                                         'offset': before['offset'], 'boot_id': before['boot_id'],
                                         'actual_starting': relevant[starts[0]], 'finished_status': 0})
            return
        if any('finished with status' in line and finished not in line for line in relevant):
            raise RuntimeError('本场Launcher返回非0')
        time.sleep(1)
    raise RuntimeError('30次有限轮询未收齐本场Launcher退出0，保留未知且不重开场')


def collect(remote, scenario, label, screenshots=True):
    base = PREFIX + '-' + scenario
    check = remote.sh('set -eu\ncmp ' + base + '.save ' + SAVE + '/island.save\nsha256sum ' +
                      base + '.save ' + SAVE + '/island.save', label + '-save-check')
    record(label + '-save-check', check)
    for source, suffix in ((base + '.log', '.log'), (base + '.save', '-final.save'),
                           (SAVE + '/island.save', '-current.save')):
        remote.download(source, path(label, suffix), label + suffix)
    final = path(label, '-final.save').read_bytes()
    assert final == path(label, '-current.save').read_bytes()
    summary = snapshot(final)
    summary['current_equals_final'] = True
    record(label + '-snapshot', summary)
    present = remote.sh('if test -f ' + SAVE + '/island.previous; then echo present; fi', label + '-previous-probe')
    if 'present' in present['stdout']:
        remote.download(SAVE + '/island.previous', path(label, '-previous.save'), label + '-previous')
        record(label + '-previous-snapshot', snapshot(path(label, '-previous.save').read_bytes()))
    rows = [json.loads(line) for line in path(label, '.log').read_text().splitlines() if line.startswith('{')]
    for name, selected in (('metrics', [row for row in rows if 'target_fps' in row]),
                           ('feedback-totals', [row for row in rows if row.get('event') == 'feedback_totals']),
                           ('character-totals', [row for row in rows if row.get('event') == 'character_totals']),
                           ('camera-totals', [row for row in rows if row.get('event') == 'camera_totals'])):
        assert len(selected) == 1, name
        record(label + '-' + name, selected[0])
        if name == 'metrics':
            assert selected[0]['audio_ok']
        elif name == 'camera-totals':
            assert selected[0]['queries'] > 0
    if screenshots:
        remote.download(base + '.png', path(label, '.png'), label + '-image')
    launcher(remote, label)
    return rows, summary


def wait_finished(remote, base, label, app_pid, seconds, interval):
    samples = []
    deadline = time.monotonic() + seconds
    index = 0
    while time.monotonic() < deadline:
        began = time.monotonic()
        result = sample(remote, base, label, app_pid, index)
        samples.append(result)
        record(label + '-samples', samples)
        progress(label, 'sampling', samples=len(samples), app_pid=app_pid)
        if 'COLLISION_SCENE_FINISHED' in result['stdout'] and 'COLLISION_NATIVE_ALIVE' not in result['stdout']:
            return samples
        index += 1
        time.sleep(max(0, min(interval - (time.monotonic() - began), deadline - time.monotonic())))
    raise RuntimeError('有限采样窗口未结束；保全样本，不发补偿输入或重launch')


def run_case(remote, case, batch):
    label = batch + case
    assert not path(label + '-start', '.json').exists(), '该场标签已有记录，请换--batch并保留旧证据'
    scenario = {'shelter-orbit': 'shelter-diagonal', 'shelter-hop': 'shelter-diagonal',
                'safe-return': 'shelter-diagonal', 'wall-walk': 'workshop-crossing',
                'garden-repair': 'garden', 'core-lifecycle': 'core-close',
                'core-menu-exit': 'core-default'}.get(case, case)
    progress(label, 'starting')
    if case == 'camera-continue':
        source = path(batch + 'core-lifecycle', '-final.save')
        snapshot(source.read_bytes())
        remote.upload(source, SAVE + '/island.save', label + '-continue-current')
        previous = path(batch + 'core-lifecycle', '-previous.save')
        if previous.exists():
            remote.upload(previous, SAVE + '/island.previous', label + '-continue-previous')
        else:
            remote.sh('rm -f ' + SAVE + '/island.previous', label + '-continue-no-previous')
    base, app_pid, supervisor_pid = start(remote, scenario, label, case == 'camera-continue')
    first = sample(remote, base, label, app_pid, 0)
    record(label + '-samples', [first])
    if case in LOADS:
        samples = wait_finished(remote, base, label, app_pid, 120, 10)
        assert any('VmHWM:' in item['stdout'] for item in samples)
        rows, summary = collect(remote, scenario, label, False)
        metrics = next(row for row in rows if 'target_fps' in row)
        assert metrics['frames'] == 1800 and metrics['fixed_delta_ms'] == 0
    else:
        time.sleep(3)  # ELF出现早于资源及首帧就绪。
        terminate = case in ('core-lifecycle', 'camera-continue')
        if case == 'core-lifecycle':
            events = tap('BTN_START', 1200) + tap('BTN_SOUTH', 600)
            events += tap('BTN_MODE', 1800) + tap('BTN_DPAD_DOWN', 500) + tap('BTN_SOUTH', 500)
        elif case == 'camera-continue':
            events = tap('BTN_EAST', 800)
        elif case == 'shelter-orbit':
            events = [(3, code('ABS_RX'), 32767, 2800), (3, code('ABS_RX'), 0, 1000)] + menu_exit()
        elif case == 'wall-walk':
            events = [(3, code('ABS_X'), round(-.754 * 32767), 0),
                      (3, code('ABS_Y'), round(.656 * 32767), 3000),
                      (3, code('ABS_X'), 0, 0), (3, code('ABS_Y'), 0, 1000)] + menu_exit()
        elif case == 'shelter-hop':
            events = tap('BTN_NORTH', 1800) + menu_exit()
        elif case == 'safe-return':
            events = tap('BTN_WEST', 300) + tap('BTN_EAST', 1000) + menu_exit()
        elif case == 'garden-repair':
            events = tap('BTN_EAST', 300) + tap('BTN_EAST', 3200)
            events += tap('BTN_EAST', 300) + tap('BTN_SOUTH', 1800) + menu_exit()
        else:
            events = [(0, 0, 0, 1000)] + menu_exit()
        send(remote, events, label, app_pid, supervisor_pid, terminate)
        wait_finished(remote, base, label, app_pid, 25, 5)
        rows, summary = collect(remote, scenario, label)
        if case == 'core-lifecycle':
            focus = [row for row in rows if row.get('event') == 'focus']
            assert len(focus) == 2 and not focus[0]['active'] and focus[1]['active']
            assert any(row.get('panel_after') == 2 for row in rows)
        elif case == 'camera-continue':
            assert path(label, '-previous.save').read_bytes() == source.read_bytes()
            totals = next(row for row in rows if row.get('event') == 'feedback_totals')
            assert totals['repair_started'] == totals['ending'] == 0
        elif case == 'garden-repair':
            totals = next(row for row in rows if row.get('event') == 'feedback_totals')
            assert totals['repair_started'] == 1 and totals['ending'] == 0
            assert 'inventory wood 96 stone 98 crystal 100 brace 99 wire 99\n' in summary['body']
            assert 'place sun_garden 1 1 ' in summary['body']
            assert any(row.get('panel_after') == 4 for row in rows)
            record(label + '-repair-check', {'one_cost': True, 'one_feedback': True,
                                            'inventory': [96, 98, 100, 99, 99],
                                            'scope': '100库存及前置为诊断；实际A开面板/确认/B回世界/菜单退出'})
        elif case == 'safe-return':
            assert any(row.get('panel_after') == 7 for row in rows)
        elif case == 'wall-walk':
            assert any(abs(row.get('move_x', 0)) > .5 and abs(row.get('move_y', 0)) > .5 for row in rows)
    progress(label, 'collected', generation=summary['generation'], scope='同源工程采证；实体体验仍待')


def cleanup(remote):
    baseline(remote)
    command = 'set -eu\n'
    command += "test -z \"$(ps -eo args | awk '$NF ~ /native-" + APP
    command += r'''-.*\/bin\/energy-island$/ {print}')"''' + '\n'
    command += 'for name in input awake; do\n'
    command += 'helper_pid=$(ps -eo pid,args | awk -v target="' + PREFIX + '-$name" \'$2 == target {print $1}\')\n'
    command += 'if test -n "$helper_pid"; then kill -TERM $helper_pid; fi\ndone\nsleep 1\n'
    command += 'test ! -S ' + PREFIX + '-input.sock\ntest ! -f ' + PREFIX + '-input.ready\n'
    command += 'gizlet uninstall ' + APP + '\nrm -f ' + SAVE + '/island.save ' + SAVE + '/island.previous\n'
    record('cleanup', remote.sh(command, 'cleanup', 60))
    final = remote.sh('sha256sum ' + NORMAL + '/island.save ' + NORMAL + '/island.previous\ngizlet list\n'
                      'cat /proc/bus/input/devices', 'cleanup-final')
    assert normal_hashes(final['stdout']) == normal_hashes(json.loads(path('baseline', '.json').read_text())['stdout'])
    assert 'energy-collision' not in final['stdout']
    assert APP not in final['stdout']
    record('cleanup-final', final)
    files = [PREFIX + suffix for suffix in ('-bundle.gzl', '-case', '-input', '-awake', '-input.log',
                                          '-awake.log', '-input.status', '-awake.status', '-start-input.sh')]
    for scenario in ('shelter-diagonal', 'workshop-crossing', 'core-close', 'core-default', 'garden',
                     'camera-continue', *LOADS):
        files.extend(PREFIX + '-' + scenario + suffix for suffix in ('.log', '.save', '.png'))
    remote.sh('rm -f ' + ' '.join(shlex.quote(item) for item in files), 'cleanup-files')
    print('本临时ID与输入工具已清理，普通两档SHA与保全基线一致。', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('bundle', 'helpers', 'run', 'cleanup'))
    parser.add_argument('--source', type=Path, help='冻结的正式原生.gzl，仅bundle使用')
    parser.add_argument('--cases', nargs='+', choices=CASES,
                        default=['shelter-diagonal', 'wall-walk', 'shelter-hop', 'safe-return',
                                 'garden-repair', 'core-lifecycle', 'camera-continue', 'core-menu-exit'])
    parser.add_argument('--batch', help='小写字母/数字/连字符；同一批继续场须沿用本批前缀')
    args = parser.parse_args()
    BUILD.mkdir(parents=True, exist_ok=True)
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    if args.action == 'bundle':
        if not args.source:
            parser.error('bundle需要--source正式原生包')
        bundle(args.source)
        return
    if args.action == 'helpers':
        helpers()
        return
    if args.action == 'run':
        batch = args.batch or os.environ.get('ENERGY_ISLAND_COLLISION_RUN_PREFIX')
        batch = batch or ('run-' + time.strftime('%Y%m%d-%H%M%S', time.gmtime()))
        assert re.fullmatch('[a-z0-9-]+', batch)
        batch = batch.rstrip('-') + '-'
        (BUILD / 'run-prefix').write_text(batch + '\n')
        record(batch + 'config', {'cases': args.cases, 'batch': batch, 'app': APP,
                                  'scope': '有限诊断场，不运行裸中心Replay，不声称玩家闭环完成'})
    remote = Remote()
    try:
        if args.action == 'cleanup':
            cleanup(remote)
        else:
            baseline(remote)
            for case in args.cases:
                try:
                    run_case(remote, case, batch)
                except Exception as error:
                    record(batch + case + '-runner-failure', {'error': repr(error), 'case': case,
                           'scope': '本场未收齐，停止批次，不计入成功，不盲重launch'})
                    raise
    finally:
        remote.close()


if __name__ == '__main__':
    main()
