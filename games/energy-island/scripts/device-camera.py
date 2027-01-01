#!/usr/bin/env python3
"""镜头冻结候选的 Launcher 真机验证；凭据由环境提供，诊断不替代实体体验。"""
import argparse
import ast
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile
import time
import zipfile

PROJECT = Path(__file__).resolve().parent.parent
EVIDENCE = PROJECT.parent.parent / 'docs/energy-island/p07/evidence'
BUILD = PROJECT / 'build/device-camera'
APP = 'io.github.jark006.energy-island-camera-validation'
SAVE = '/run/gizlet/profile/apps/' + APP
NORMAL = '/run/gizlet/profile/apps/io.github.jark006.energy-island'
PREFIX = '/tmp/energy-island-camera'


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def record(label, value):
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    (EVIDENCE / ('camera-device-' + label + '.json')).write_text(
        json.dumps(value, ensure_ascii=False, indent=2) + '\n')


def snapshot(data):
    head, body = data.split(b'\n', 1)
    magic, schema, content, generation, length, expected = head.decode().split()
    assert magic == 'ENERGY_ISLAND' and len(body) == int(length)
    digest = 14695981039346656037
    for byte in f'{schema} {content} {generation}\n'.encode() + body:
        digest = ((digest ^ byte) * 1099511628211) & ((1 << 64) - 1)
    assert digest == int(expected)
    return {'sha256': sha256(data), 'bytes': len(data), 'generation': int(generation),
            'fnv_verified': True, 'body': body.decode()}


class Remote:
    def __init__(self):
        self.directory = tempfile.TemporaryDirectory(prefix='energy-island-ssh-',
                                                     dir=Path.home() / '.cache')
        askpass = Path(self.directory.name) / 'askpass.sh'
        askpass.write_text('#!/bin/sh\nprintf "%s\\n" "$ENERGY_ISLAND_TEST_PASSWORD"\n')
        askpass.chmod(0o700)
        self.env = os.environ.copy()
        self.env.update(SSH_ASKPASS=str(askpass), SSH_ASKPASS_REQUIRE='force', DISPLAY=':0')
        self.options = ['-o', 'ConnectTimeout=8', '-o', 'ConnectionAttempts=1',
                        '-o', 'ServerAliveInterval=5', '-o', 'ServerAliveCountMax=2',
                        '-o', 'ControlMaster=auto', '-o', 'ControlPersist=120',
                        '-o', 'ControlPath=' + str(Path(self.directory.name) / 'control')]

    def close(self):
        subprocess.run(['ssh', *self.options, '-O', 'exit', 'root@192.168.43.201'],
                       env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       timeout=10, check=False)
        self.directory.cleanup()

    def run(self, program, arguments, timeout, label):
        began = time.monotonic()
        try:
            result = subprocess.run(['setsid', '-w', program, *self.options, *arguments],
                                    env=self.env, capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired as error:
            value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                     'transport': program, 'arguments': arguments, 'exit_code': None,
                     'timed_out': True, 'duration_seconds': time.monotonic() - began,
                     'stdout': (error.stdout or b'').decode(errors='replace'),
                     'stderr': (error.stderr or b'').decode(errors='replace')}
            with (EVIDENCE / 'camera-device-calls.jsonl').open('a') as file:
                file.write(json.dumps({'label': label, **value}, ensure_ascii=False) + '\n')
            record(label + '-timeout', value)
            raise
        value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                 'transport': program, 'arguments': arguments, 'exit_code': result.returncode,
                 'duration_seconds': time.monotonic() - began,
                 'stdout': result.stdout.decode(errors='replace'),
                 'stderr': result.stderr.decode(errors='replace')}
        with (EVIDENCE / 'camera-device-calls.jsonl').open('a') as file:
            file.write(json.dumps({'label': label, **value}, ensure_ascii=False) + '\n')
        if result.returncode:
            record(label + '-failure', value)
            raise RuntimeError(json.dumps(value, ensure_ascii=False))
        return value

    def sh(self, command, label='command', timeout=30):
        return self.run('ssh', ['root@192.168.43.201', command], timeout, label)

    def upload(self, source, destination, label):
        limit = int(os.environ.get('ENERGY_ISLAND_TEST_UPLOAD_KBIT', '1024'))
        assert 128 <= limit <= 8192
        return self.run('scp', ['-l', str(limit), str(source), 'root@192.168.43.201:' + destination],
                        240, label)

    def download(self, source, destination, label):
        # 设备SFTP连接曾中断；SSH直接读取二进制，成功且SHA一致后才替换本地证据。
        began = time.monotonic()
        try:
            result = subprocess.run(['setsid', '-w', 'ssh', *self.options,
                                     'root@192.168.43.201', 'cat -- ' + shlex.quote(source)],
                                    env=self.env, capture_output=True, timeout=40)
        except subprocess.TimeoutExpired as error:
            value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                     'transport': 'ssh-cat', 'source': source, 'destination': str(destination),
                     'exit_code': None, 'timed_out': True,
                     'duration_seconds': time.monotonic() - began,
                     'bytes': len(error.stdout or b''), 'sha256': sha256(error.stdout or b''),
                     'stderr': (error.stderr or b'').decode(errors='replace')}
            with (EVIDENCE / 'camera-device-calls.jsonl').open('a') as file:
                file.write(json.dumps({'label': label, **value}, ensure_ascii=False) + '\n')
            record(label + '-download-timeout', value)
            raise
        value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                 'transport': 'ssh-cat', 'source': source, 'destination': str(destination),
                 'exit_code': result.returncode, 'duration_seconds': time.monotonic() - began,
                 'bytes': len(result.stdout), 'sha256': sha256(result.stdout),
                 'stderr': result.stderr.decode(errors='replace')}
        with (EVIDENCE / 'camera-device-calls.jsonl').open('a') as file:
            file.write(json.dumps({'label': label, **value}, ensure_ascii=False) + '\n')
        record(label + '-download', value)
        if result.returncode:
            raise RuntimeError(json.dumps(value, ensure_ascii=False))
        identity = self.sh('sha256sum ' + shlex.quote(source), label + '-download-sha')
        assert identity['stdout'].split()[0] == value['sha256']
        destination.write_bytes(result.stdout)
        return value


def launch_observer(cases):
    """旧场完整保全后另开新场；缺失旧Launcher日志明确保留unknown。"""
    recovery = (BUILD / 'recovery-prefix').read_text().strip()
    assert re.fullmatch('[a-z0-9-]+', recovery)
    protected = json.loads((EVIDENCE / ('camera-device-' + recovery + '-protected.json')).read_text())
    assert protected['current_equals_final'] and protected['installed_elf_sha256'] == protected['elf_sha256']
    assert protected['history_launcher_exit'] in ('unknown', '0')
    current = EVIDENCE / ('camera-device-' + recovery + '-current.save')
    final = EVIDENCE / ('camera-device-' + recovery + '-final.save')
    previous = EVIDENCE / ('camera-device-' + recovery + '-previous.save')
    assert current.exists() and final.exists() and current.read_bytes() == final.read_bytes()
    snapshot(final.read_bytes())
    snapshot(previous.read_bytes())
    assert (EVIDENCE / ('camera-device-' + recovery + '-replay.log')).exists()
    prefix = os.environ.setdefault('ENERGY_ISLAND_CAMERA_RUN_PREFIX',
                                   'recovery-run-' + time.strftime('%Y%m%d-%H%M%S-', time.gmtime()))
    assert re.fullmatch('[a-z0-9-]+', prefix)
    assert os.environ.get('ENERGY_ISLAND_CAMERA_TRACE_PATH')
    BUILD.mkdir(parents=True, exist_ok=True)
    (BUILD / 'run-prefix').write_text(prefix + '\n')
    record('recovery-observer-config', {'prefix': prefix, 'cases': cases,
                                      'trace_path': os.environ['ENERGY_ISLAND_CAMERA_TRACE_PATH'],
                                      'preserved_first_prefix': recovery,
                                      'history_launcher_exit': protected['history_launcher_exit']})
    child = os.fork()
    if child:
        _, status = os.waitpid(child, 0)
        assert os.waitstatus_to_exitcode(status) == 0
        print('独立观察器已安排；实际进度见camera-device-progress.json，日志见build/device-camera/batch.log')
        return
    os.setsid()
    if os.fork():
        os._exit(0)
    with open(os.devnull, 'rb') as source, (BUILD / ('batch-' + prefix + '.log')).open('wb') as output:
        os.dup2(source.fileno(), 0)
        os.dup2(output.fileno(), 1)
        os.dup2(output.fileno(), 2)
    (BUILD / 'observer.pid').write_text(str(os.getpid()) + '\n')
    runner = EVIDENCE / 'camera-device-budget-runner.py'
    os.execvpe(sys.executable, [sys.executable, '-B', str(runner), *cases], os.environ)


def generate_seeds(output=None):
    """只构建无窗口种子工具，不重建生产候选。"""
    sdk = PROJECT.parent.parent / 'sdk'
    record_result = output is None
    output = BUILD / 'seeds' if output is None else Path(output)
    build = output.parent
    build.mkdir(parents=True, exist_ok=True)
    executable = build / 'seed-gen'
    subprocess.run([os.environ.get('CXX', 'g++'), '-std=c++23', '-O2', '-Wall', '-Wextra',
                    '-Wpedantic', '-Werror', '-ffunction-sections', '-fdata-sections',
                    '-I', str(PROJECT / 'src'), '-I', str(sdk / 'include'),
                    '-isystem', str(sdk / 'third_party/raylib'),
                    str(PROJECT / 'tools/device-camera-seeds.cpp'),
                    str(PROJECT / 'src/production_content.cpp'), str(PROJECT / 'src/game.cpp'), str(PROJECT / 'src/content.cpp'),
                    str(PROJECT / 'src/world_geometry.cpp'),
                    str(PROJECT / 'src/model_geometry.cpp'),
                    str(sdk / 'build/host/libgizlet-sdk.a'),
                    str(sdk / 'build/third_party/device-input/x86_64-unknown-linux-gnu/release/libgizlet_device_input.a'),
                    '-Wl,--gc-sections', '-lpthread', '-ldl', '-lm', '-o', str(executable)],
                   check=True)
    output.mkdir(parents=True, exist_ok=True)
    for path in output.glob('*.save'):
        path.unlink()
    subprocess.run([str(executable), str(output)], check=True)
    report = {'count': len(list(output.glob('*.save'))),
              'source_sha256': {str(path.relative_to(PROJECT)): sha256(path.read_bytes())
                                for path in (PROJECT / 'tools/device-camera-seeds.cpp',
                                             PROJECT / 'src/game.cpp', PROJECT / 'src/game.hpp',
                                             PROJECT / 'src/content.cpp', PROJECT / 'src/content.hpp',
                                             PROJECT / 'src/world_geometry.cpp',
                                             PROJECT / 'src/world_geometry.hpp',
                                             PROJECT / 'src/model_geometry.cpp',
                                             PROJECT / 'src/model_geometry.hpp',
                                             PROJECT / 'src/facility_pose.hpp')}}
    if record_result:
        record('seed-generation', report)
    assert report['count'] == 26
    return report


def bundle(source):
    generate_seeds()
    BUILD.mkdir(parents=True, exist_ok=True)
    frozen = BUILD / 'frozen.gzl'
    frozen.write_bytes(source.read_bytes())
    with zipfile.ZipFile(frozen) as archive:
        entries = {i.filename: (archive.read(i), copy.copy(i)) for i in archive.infolist()
                   if i.filename != 'CHECKSUMS'}
    original = {name: sha256(data) for name, (data, _) in entries.items()}
    manifest = json.loads(entries['manifest.json'][0])
    manifest.update(id=APP, name='Energy Island Validation',
                    names={'zh-CN': '能源岛内部验证'}, entry='bin/validation.sh')
    entries['manifest.json'] = (json.dumps(manifest, ensure_ascii=False, indent=2).encode() + b'\n',
                                entries['manifest.json'][1])

    def add(name, data, mode=0o644):
        info = zipfile.ZipInfo(name, (2024, 1, 1, 0, 0, 0))
        info.create_system = 3
        info.external_attr = (0o100000 | mode) << 16
        entries[name] = (data, info)

    seeds = BUILD / 'seeds'
    assert seeds.is_dir() and list(seeds.glob('*.save'))
    for path in sorted(seeds.glob('*.save')):
        snapshot(path.read_bytes())
        add('assets/camera-seeds/' + path.name, path.read_bytes())
    script = '''#!/bin/sh
set -eu
scenario=$(cat /tmp/energy-island-camera-case)
export GIZLET_SDK_AUDIO=1 ENERGY_ISLAND_TEST_SAVE=1 GIZLET_SDK_AUTOPLAY=0
export GIZLET_SDK_FIXED_DELTA_MS=0 GIZLET_SDK_FRAMES=6000 GIZLET_SDK_DEBUG_STATE=play
export ENERGY_ISLAND_STATE_OUT="/tmp/energy-island-camera-$scenario.save"
export GIZLET_SDK_SCREENSHOT="/tmp/energy-island-camera-$scenario.png"
unset ENERGY_ISLAND_CAPTURE_SAVE GIZLET_SDK_FPS
case "$scenario" in
replay)
    export GIZLET_SDK_AUTOPLAY=1 GIZLET_SDK_FIXED_DELTA_MS=50 GIZLET_SDK_FRAMES=20000
    unset GIZLET_SDK_SCREENSHOT
    ;;
combined|coast|wind-load)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/camera-seeds/$scenario.save"
    export GIZLET_SDK_FRAMES=1800
    unset GIZLET_SDK_SCREENSHOT
    ;;
garden-continue|core-continue|wind-continue|tide-continue|camera-continue)
    unset GIZLET_SDK_DEBUG_STATE
    ;;
*)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/camera-seeds/$scenario.save"
    ;;
esac
exec "$GIZLET_RUNTIME_1/bin/gizlet-run" "$GIZLET_APP_DIR/bin/energy-island" > "/tmp/energy-island-camera-$scenario.log" 2>&1
'''
    add('bin/validation.sh', script.encode(), 0o755)
    add('CHECKSUMS', ''.join(f'{sha256(data)}  {name}\n'
                             for name, (data, _) in sorted(entries.items())).encode())
    path = BUILD / 'bundle.gzl'
    with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED,
                         compresslevel=9, allowZip64=False) as archive:
        for name, (data, info) in sorted(entries.items()):
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)
    assert all(sha256(entries[name][0]) == digest for name, digest in original.items()
               if name != 'manifest.json')
    value = {'source_sha256': sha256(frozen.read_bytes()), 'bundle_sha256': sha256(path.read_bytes()),
             'elf_sha256': sha256(entries['bin/energy-island'][0]),
             'original_payload_unchanged': True, 'script': script,
             'seeds': {p.name: snapshot(p.read_bytes()) for p in sorted(seeds.glob('*.save'))},
             'scope': '材料、前置与取景为诊断输入；真实菜单和成本另行核对'}
    record('candidate', value)
    print(json.dumps({key: value[key] for key in ('source_sha256', 'bundle_sha256', 'elf_sha256')}))


def collect(remote, scenario, label):
    base = PREFIX + '-' + scenario
    value = remote.sh('set -eu\ncmp ' + base + '.save ' + SAVE + '/island.save\n'
                      'sha256sum ' + base + '.save ' + SAVE + '/island.save\n'
                      'if test -f ' + SAVE + '/island.previous; then sha256sum ' +
                      SAVE + '/island.previous; fi', label + '-save-check')
    record(label + '-save-check', value)
    for source, suffix in ((base + '.log', '.log'), (base + '.save', '-final.save'),
                           (SAVE + '/island.save', '-current.save')):
        remote.download(source, EVIDENCE / ('camera-device-' + label + suffix), label + suffix)
    current = (EVIDENCE / ('camera-device-' + label + '-current.save')).read_bytes()
    final = (EVIDENCE / ('camera-device-' + label + '-final.save')).read_bytes()
    assert current == final
    record(label + '-snapshot', snapshot(final))
    present = remote.sh('if test -f ' + SAVE + '/island.previous; then echo present; fi')['stdout']
    if 'present' in present:
        previous = EVIDENCE / ('camera-device-' + label + '-previous.save')
        remote.download(SAVE + '/island.previous', previous, label + '-previous')
        snapshot(previous.read_bytes())
    rows = [json.loads(line) for line in (EVIDENCE / ('camera-device-' + label + '.log')).read_text().splitlines()
            if line.startswith('{')]
    metrics = [row for row in rows if 'target_fps' in row]
    totals = [row for row in rows if row.get('event') == 'feedback_totals']
    camera = [row for row in rows if row.get('event') == 'camera_totals']
    assert len(metrics) == len(totals) == 1 and metrics[0]['audio_ok']
    assert len(camera) == 1 and camera[0]['queries'] > 0
    record(label + '-metrics', metrics[0])
    record(label + '-feedback-totals', totals[0])
    record(label + '-camera-totals', camera[0])
    if scenario not in ('replay', 'combined', 'coast', 'wind-load'):
        remote.download(base + '.png', EVIDENCE / ('camera-device-' + label + '.png'), label + '-image')
    trace_path = os.environ.get('ENERGY_ISLAND_CAMERA_TRACE_PATH')
    if trace_path:
        identity = json.loads((EVIDENCE / ('camera-device-' + label + '-identity.json')).read_text())
        match = re.search(r'^\s*(\d+)\s+(\d+)\s+\d+\s+.*native-' + re.escape(APP),
                          identity['stdout'], re.M)
        assert match
        app_pid, supervisor_pid = map(int, match.groups())
        def console_text(source_lines):
            return ''.join(ast.literal_eval(value) for line in source_lines
                           if re.search(r'write(?:v)?\(1,', line)
                           for value in re.findall(r'"(?:[^"\\]|\\.)*"', line))
        expected = 'Gizlet launcher: ' + APP + ' finished with status 0'
        deadline = time.monotonic() + 30
        attempt = 0
        while time.monotonic() < deadline:
            trace = remote.sh('cat -- ' + shlex.quote(trace_path),
                              label + '-launcher-trace-' + str(attempt),
                              min(5, max(1, int(deadline - time.monotonic()))))
            (EVIDENCE / ('camera-device-' + label + '-launcher-trace.log')).write_text(trace['stdout'])
            lines = trace['stdout'].splitlines()
            exits = [i for i, line in enumerate(lines)
                     if 'wait4' in line and 'WEXITSTATUS(s) == 0' in line
                     and re.search(r'=\s*' + str(supervisor_pid) + r'\s*$', line)]
            if exits and expected in console_text(lines[exits[-1] + 1:]).split('Gizlet launcher: starting ', 1)[0]:
                break
            attempt += 1
            time.sleep(min(1, max(0, deadline - time.monotonic())))
        else:
            raise RuntimeError('本场快照已保全，但30秒内未收齐实际Launcher退出0；不得重开场')
        assert exits, '缺本场实际Launcher监督PID的wait4退出0'
        before = console_text(lines[:exits[-1]])
        starting = 'Gizlet launcher: starting ' + APP
        assert starting in before, '缺实际Launcher stdout starting'
        console = []
        for line in lines[exits[-1] + 1:]:
            if re.search(r'write(?:v)?\(1,', line):
                console.extend(ast.literal_eval(value) for value in re.findall(r'"(?:[^"\\]|\\.)*"', line))
        text = ''.join(console).split('Gizlet launcher: starting ', 1)[0]
        assert expected in text, '缺本场真实Launcher stdout finished0'
        launcher = {'source': 'strace session父进程write/writev/wait4/waitid，无-f，无原生附加',
                    'app_pid': app_pid, 'supervisor_pid': supervisor_pid,
                    'trace_path': trace_path, 'wait4': lines[exits[-1]], 'stdout': expected + '\n',
                    'actual_console_after_wait4': text, 'actual_starting': starting,
                    'finished_trace': [line for line in lines[exits[-1] + 1:]
                                       if expected in line],
                    'native_traced': False}
    else:
        launcher = remote.sh("sed -n '/Gizlet launcher:.*energy-island-camera-validation/p' /run/gizlet-session.log | tail -n 2",
                             label + '-launcher')
    record(label + '-launcher', launcher)
    assert 'finished with status 0' in launcher['stdout']
    print(json.dumps(metrics[0]), flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('action', choices=['observe', 'seeds', 'bundle', 'baseline', 'upload', 'install', 'helpers',
                                         'start', 'sample', 'collect', 'input', 'sigterm', 'cleanup', 'install-original'])
    parser.add_argument('--source', type=Path)
    parser.add_argument('--cases', nargs='+', default=['replay', 'combined', 'coast', 'wind-load',
                         'workshop-roof', 'workshop-crossing', 'shelter-diagonal', 'shelter-lookdown',
                         'shelter-north', 'shelter-east', 'shelter-south', 'shelter-west',
                         'core-crossing', 'core-default', 'core-close', 'core-side',
                         'workshop-orbit', 'shelter-orbit', 'core-orbit', 'core-lifecycle',
                         'camera-continue', 'core-menu-exit'])
    parser.add_argument('--case', default='replay')
    parser.add_argument('--label')
    parser.add_argument('--keep-save', action='store_true')
    parser.add_argument('--events', help='每行type code value delay，遵循device_input_probe协议')
    parser.add_argument('--terminate', action='store_true', help='输入结束立即SIGTERM，捕获退出帧的实际姿势')
    args = parser.parse_args()
    assert re.fullmatch('[a-z-]+', args.case)
    label = args.label or args.case
    assert re.fullmatch('[a-z-]+', label)
    if args.action == 'observe':
        assert all(re.fullmatch('[a-z-]+', case) for case in args.cases)
        launch_observer(args.cases)
        return
    if args.action == 'seeds':
        generate_seeds()
        return
    if args.action == 'bundle':
        assert args.source
        bundle(args.source)
        return
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    remote = Remote()
    base = PREFIX + '-' + args.case
    try:
        if args.action == 'baseline':
            record('baseline', remote.sh('date -u\ngizlet target\nsha256sum ' + NORMAL +
                   '/island.save ' + NORMAL + '/island.previous\ngizlet input resolve --json\n'
                   "ps -eo pid,ppid,uid,args | sed -n '/energy-island/p'", 'baseline'))
        elif args.action == 'upload':
            record('bundle-transfer', remote.upload(BUILD / 'bundle.gzl', PREFIX + '-bundle.gzl', 'bundle-transfer'))
            identity = remote.sh('sha256sum ' + PREFIX + '-bundle.gzl', 'bundle-sha')
            record('bundle-remote-sha', identity)
            assert identity['stdout'].split()[0] == sha256((BUILD / 'bundle.gzl').read_bytes())
        elif args.action == 'install':
            identity = remote.sh('sha256sum ' + PREFIX + '-bundle.gzl', 'preinstall-sha')
            assert identity['stdout'].split()[0] == sha256((BUILD / 'bundle.gzl').read_bytes())
            record('bundle-install', remote.sh('gizlet install ' + PREFIX + '-bundle.gzl', 'bundle-install', 60))
        elif args.action == 'helpers':
            for name, source in [('input', 'device_input_probe.cpp'), ('awake', 'device_awake.cpp')]:
                local = BUILD / ('qa-' + name)
                source_path = PROJECT / 'tools' / source
                if name == 'input':
                    # 原工具只接受旧临时ID；派生源码仅调整测试身份，原工具不改写。
                    original = source_path.read_bytes()
                    token = b'native-io.github.jark006.energy-island-validation-'
                    assert original.count(token) == 1
                    derived = original.replace(token, ('native-' + APP + '-').encode())
                    source_path = BUILD / 'camera-input-probe.cpp'
                    source_path.write_bytes(derived)
                    record('input-source', {'original_sha256': sha256(original),
                                            'derived_sha256': sha256(derived),
                                            'target': APP, 'only_target_literal_changed': True})
                subprocess.run(['aarch64-linux-gnu-g++', '-std=c++23', '-O2', '-Wall', '-Wextra',
                                '-Wpedantic', '-Werror', str(source_path), '-o', str(local)], check=True)
                remote.upload(local, PREFIX + '-' + name, 'helper-' + name)
                command = 'chmod 755 ' + PREFIX + '-' + name + '\n'
                if name == 'input':
                    record('input-before', remote.sh(PREFIX + '-input --state /dev/input/event4', 'input-before'))
                executable = PREFIX + '-' + name
                if name == 'awake':
                    executable += ' 1800'
                child = executable + '; printf "%s\\n" "$?" > ' + PREFIX + '-' + name + '.status'
                command += 'nohup sh -c ' + shlex.quote(child)
                command += ' > ' + PREFIX + '-' + name + '.log 2>&1 < /dev/null &\necho $!'
                result = remote.sh(command, 'helper-start-' + name)
                record('helper-' + name, result)
        elif args.action == 'start':
            command = 'set -eu\n'
            if not args.keep_save:
                command += 'rm -f ' + SAVE + '/island.save ' + SAVE + '/island.previous\n'
            command += 'rm -f ' + base + '.log ' + base + '.save ' + base + '.png\n'
            command += 'printf "%s\\n" ' + shlex.quote(args.case) + ' > ' + PREFIX + '-case\n'
            command += 'chmod 644 ' + PREFIX + '-case\ngizlet start ' + APP
            record(label + '-start', remote.sh(command, label + '-start'))
        elif args.action == 'sample':
            command = "date -u +%FT%TZ\nps -eo pid,ppid,uid,args | awk '$NF ~ /native-io.github.jark006.energy-island-camera-validation-.*\\/bin\\/energy-island$/ {print; p=$1; system(\"sed -n \\\"/VmRSS:/p; /VmHWM:/p; /Threads:/p; /NoNewPrivs:/p\\\" /proc/\"p\"/status\"); system(\"sha256sum \"$NF)}'\ncat /sys/class/devfreq/ff400000.gpu/cur_freq\nhead -4 /proc/meminfo\ntail -4 " + base + '.log'
            result = remote.sh(command, label + '-sample')
            path = EVIDENCE / ('camera-device-' + label + '-samples.json')
            samples = json.loads(path.read_text()) if path.exists() else []
            record(label + '-samples', samples + [result])
            print(result['stdout'], flush=True)
        elif args.action == 'collect':
            collect(remote, args.case, label)
        elif args.action == 'input':
            assert args.events and len(args.events) < 8192
            for line in args.events.splitlines():
                assert re.fullmatch(r'[0-9]+ [0-9]+ -?[0-9]+ [0-9]+', line)
            command = PREFIX + '-input ' + shlex.quote(args.events)
            if args.terminate:
                command += r'''
app_pid=$(ps -eo pid,args | awk '$NF ~ /native-io.github.jark006.energy-island-camera-validation-.*\/bin\/energy-island$/ {print $1}')
[ -n "$app_pid" ] || exit 71
supervisor_pid=$(ps -o ppid= -p "$app_pid" | tr -d ' ')
started_ns=$(date +%s%N)
kill -TERM "$app_pid"
count=0
while kill -0 "$app_pid" 2>/dev/null || kill -0 "$supervisor_pid" 2>/dev/null; do
    count=$((count+1)); [ "$count" -le 100 ] || exit 72; sleep 0.05
done
finished_ns=$(date +%s%N)
printf 'SIGTERM process_and_supervisor_exit_ms=%s\n' "$(((finished_ns-started_ns)/1000000))"
'''
            result = remote.sh(command, label + '-input', 50)
            assert result['stdout'].startswith('OK\n')
            record(label + '-input-actions', {'events': args.events, 'terminated_after_input': args.terminate,
                                             'result': result})
            if args.terminate:
                record(label + '-sigterm', result)
                collect(remote, args.case, label)
        elif args.action == 'sigterm':
            command = r'''set -eu
app_pid=$(ps -eo pid,args | awk '$NF ~ /native-io.github.jark006.energy-island-camera-validation-.*\/bin\/energy-island$/ {print $1}')
[ -n "$app_pid" ]
supervisor_pid=$(ps -o ppid= -p "$app_pid" | tr -d ' ')
started_ns=$(date +%s%N)
kill -TERM "$app_pid"
count=0
while kill -0 "$app_pid" 2>/dev/null || kill -0 "$supervisor_pid" 2>/dev/null; do
    count=$((count+1)); [ "$count" -le 100 ] || exit 71; sleep 0.05
done
finished_ns=$(date +%s%N)
printf 'SIGTERM process_and_supervisor_exit_ms=%s\n' "$(((finished_ns-started_ns)/1000000))"
'''
            record(label + '-sigterm', remote.sh(command, label + '-sigterm', 12))
            collect(remote, args.case, label)
        elif args.action == 'install-original':
            original = BUILD / 'frozen.gzl'
            record('original-transfer', remote.upload(original, PREFIX + '-original.gzl', 'original-transfer'))
            identity = remote.sh('sha256sum ' + PREFIX + '-original.gzl', 'original-sha')
            assert identity['stdout'].split()[0] == sha256(original.read_bytes())
            record('original-remote-sha', identity)
            record('original-install', remote.sh('gizlet install ' + PREFIX + '-original.gzl', 'original-install', 60))
            command = 'set -eu\nmkdir -p ' + PREFIX + '-installed\n'
            command += 'mount -t squashfs -o loop,ro /media/tf1/apps/io.github.jark006.energy-island/payload.sqfs ' + PREFIX + '-installed\n'
            command += 'sha256sum ' + PREFIX + '-installed/bin/energy-island\numount ' + PREFIX + '-installed\nrmdir ' + PREFIX + '-installed'
            installed = remote.sh(command, 'installed-elf')
            record('installed-elf', installed)
            candidate = json.loads((EVIDENCE / 'camera-device-candidate.json').read_text())
            assert installed['stdout'].split()[0] == candidate['elf_sha256']
        elif args.action == 'cleanup':
            candidate = json.loads((EVIDENCE / 'camera-device-candidate.json').read_text())
            # 只脱离本轮Launcher父进程的strace，保留OS会话及原日志。
            detach = r'''set -eu
trace_pid=$(awk '/TracerPid:/ {print $2}' /proc/498/status)
if test "$trace_pid" != 0; then
    trace_command=$(tr '\0' ' ' < /proc/$trace_pid/cmdline)
    case "$trace_command" in
        /tmp/energy-island-camera-recovery-tools/strace\ *) kill -TERM "$trace_pid" ;;
        *) echo '存在非本轮tracer，停止清理' >&2; exit 74 ;;
    esac
fi
sleep 1
grep 'TracerPid:' /proc/498/status
'''
            detached = remote.sh(detach, 'recovery-trace-cleanup')
            record('recovery-trace-cleanup', detached)
            assert re.search(r'TracerPid:\s+0\b', detached['stdout'])
            remote.download(PREFIX + '-recovery-batch.trace',
                            EVIDENCE / 'camera-device-recovery-batch-full.trace',
                            'recovery-batch-full-trace')
            remote.download(PREFIX + '-recovery-batch.trace.stderr',
                            EVIDENCE / 'camera-device-recovery-batch-full.stderr',
                            'recovery-batch-full-stderr')
            command = 'set -eu\n' + PREFIX + '-input --state /dev/input/event4\n'
            command += "for name in input awake; do\n"
            command += "    helper_pid=$(ps -eo pid,args | awk -v target=\"" + PREFIX + "-$name\" '$2 == target {print $1}')\n"
            command += '    if test -n "$helper_pid"; then kill -TERM "$helper_pid"; fi\ndone\nsleep 1\n'
            command += 'cat ' + PREFIX + '-input.status ' + PREFIX + '-awake.status\n'
            command += PREFIX + '-input --state /dev/input/event4\n'
            command += 'cat /proc/bus/input/devices\nls /tmp/energy-island-input.sock /tmp/energy-island-input.ready 2>/dev/null || true\n'
            cleanup = remote.sh(command, 'helper-cleanup')
            record('helper-cleanup', cleanup)
            for name in ('input', 'awake'):
                status = remote.sh('cat ' + PREFIX + '-' + name + '.status', name + '-exit-status')
                assert status['stdout'].strip() == '0'
            new_awake = remote.sh('cat ' + PREFIX + '-recovery-awake.status', 'recovery-awake-exit-status')
            record('recovery-awake-exit-status', new_awake)
            assert new_awake['stdout'].strip() == '0'
            record('uninstall', remote.sh('gizlet uninstall ' + APP, 'uninstall', 60))
            remote.sh('rm -f ' + SAVE + '/island.save ' + SAVE + '/island.previous', 'clear-test-save')
            final = remote.sh('sha256sum ' + NORMAL + '/island.save ' + NORMAL +
                              '/island.previous\ngizlet list\n'
                              "ps -eo pid,ppid,uid,args | sed -n '/native-io.github.jark006.energy-island\\|energy-island-camera/p'", 'final')
            record('final', final)
            baseline = json.loads((EVIDENCE / 'camera-device-baseline.json').read_text())
            expected = re.findall(r'^([0-9a-f]{64})  .*island\.(?:save|previous)$', baseline['stdout'], re.M)
            actual = re.findall(r'^([0-9a-f]{64})  .*island\.(?:save|previous)$', final['stdout'], re.M)
            assert len(expected) == 2 and expected == actual
            paths = [PREFIX + suffix for suffix in ('-case', '-bundle.gzl', '-original.gzl', '-input',
                                                    '-awake', '-input.log', '-awake.log', '-input.status', '-awake.status')]
            scenarios = {Path(name).stem for name in candidate['seeds']}
            scenarios.update(('replay', 'garden-continue', 'core-continue', 'wind-continue',
                              'tide-continue', 'camera-continue'))
            for scenario in sorted(scenarios):
                paths.extend(PREFIX + '-' + scenario + suffix for suffix in ('.log', '.save', '.png'))
            paths.extend(PREFIX + suffix for suffix in ('-recovery-probe.trace', '-recovery-probe.trace.stderr',
                         '-recovery-batch.trace', '-recovery-batch.trace.stderr',
                         '-recovery-awake.log', '-recovery-awake.status'))
            remote.sh('rm -f ' + ' '.join(shlex.quote(path) for path in paths), 'remove-test-files')
            remote.sh('rm -f ' + PREFIX + '-recovery-tools/strace\nrmdir ' + PREFIX + '-recovery-tools',
                      'remove-recovery-tools')
            print('临时身份已清理，原两档未改，正式游戏未启动；正式安装需单独install-original', flush=True)
    finally:
        remote.close()


if __name__ == '__main__':
    main()
