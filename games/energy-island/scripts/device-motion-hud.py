#!/usr/bin/env python3
"""本地冻结候选的 Launcher 真机验证；凭据由环境提供，诊断不替代实体体验。"""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import time
import zipfile

PROJECT = Path(__file__).resolve().parent.parent
EVIDENCE = PROJECT.parent.parent / 'docs/energy-island/p07/evidence'
BUILD = PROJECT / 'build/device-motion-hud'
APP = 'io.github.jark006.energy-island-validation'
SAVE = '/run/gizlet/profile/apps/' + APP
NORMAL = '/run/gizlet/profile/apps/io.github.jark006.energy-island'
PREFIX = '/tmp/energy-island-motion-hud'


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def record(label, value):
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    (EVIDENCE / ('motion-hud-device-' + label + '.json')).write_text(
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
                        '-o', 'ControlMaster=auto', '-o', 'ControlPersist=120',
                        '-o', 'ControlPath=' + str(Path(self.directory.name) / 'control')]

    def close(self):
        subprocess.run(['ssh', *self.options, '-O', 'exit', 'root@192.168.43.201'],
                       env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       timeout=10, check=False)
        self.directory.cleanup()

    def run(self, program, arguments, timeout, label):
        began = time.monotonic()
        result = subprocess.run(['setsid', '-w', program, *self.options, *arguments],
                                env=self.env, capture_output=True, timeout=timeout)
        value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
                 'transport': program, 'arguments': arguments, 'exit_code': result.returncode,
                 'duration_seconds': time.monotonic() - began,
                 'stdout': result.stdout.decode(errors='replace'),
                 'stderr': result.stderr.decode(errors='replace')}
        with (EVIDENCE / 'motion-hud-device-calls.jsonl').open('a') as file:
            file.write(json.dumps({'label': label, **value}, ensure_ascii=False) + '\n')
        if result.returncode:
            record(label + '-failure', value)
            raise RuntimeError(json.dumps(value, ensure_ascii=False))
        return value

    def sh(self, command, label='command', timeout=30):
        return self.run('ssh', ['root@192.168.43.201', command], timeout, label)

    def upload(self, source, destination, label):
        return self.run('scp', ['-l', '512', str(source), 'root@192.168.43.201:' + destination],
                        240, label)

    def download(self, source, destination, label):
        return self.run('scp', ['root@192.168.43.201:' + source, str(destination)], 40, label)


def bundle(source):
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
        add('assets/motion-hud-seeds/' + path.name, path.read_bytes())
    script = '''#!/bin/sh
set -eu
scenario=$(cat /tmp/energy-island-motion-hud-case)
export GIZLET_SDK_AUDIO=1 ENERGY_ISLAND_TEST_SAVE=1 GIZLET_SDK_AUTOPLAY=0
export GIZLET_SDK_FIXED_DELTA_MS=0 GIZLET_SDK_FRAMES=6000 GIZLET_SDK_DEBUG_STATE=play
export ENERGY_ISLAND_STATE_OUT="/tmp/energy-island-motion-hud-$scenario.save"
export GIZLET_SDK_SCREENSHOT="/tmp/energy-island-motion-hud-$scenario.png"
unset ENERGY_ISLAND_CAPTURE_SAVE GIZLET_SDK_FPS
case "$scenario" in
replay)
    export GIZLET_SDK_AUTOPLAY=1 GIZLET_SDK_FIXED_DELTA_MS=50 GIZLET_SDK_FRAMES=20000
    unset GIZLET_SDK_SCREENSHOT
    ;;
combined|coast|wind-load)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/motion-hud-seeds/$scenario.save"
    export GIZLET_SDK_FRAMES=1800
    unset GIZLET_SDK_SCREENSHOT
    ;;
garden-continue|core-continue|wind-continue|tide-continue)
    unset GIZLET_SDK_DEBUG_STATE
    ;;
*)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/motion-hud-seeds/$scenario.save"
    ;;
esac
exec "$GIZLET_RUNTIME_1/bin/gizlet-run" "$GIZLET_APP_DIR/bin/energy-island" > "/tmp/energy-island-motion-hud-$scenario.log" 2>&1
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
        remote.download(source, EVIDENCE / ('motion-hud-device-' + label + suffix), label + suffix)
    current = (EVIDENCE / ('motion-hud-device-' + label + '-current.save')).read_bytes()
    final = (EVIDENCE / ('motion-hud-device-' + label + '-final.save')).read_bytes()
    assert current == final
    record(label + '-snapshot', snapshot(final))
    present = remote.sh('if test -f ' + SAVE + '/island.previous; then echo present; fi')['stdout']
    if 'present' in present:
        previous = EVIDENCE / ('motion-hud-device-' + label + '-previous.save')
        remote.download(SAVE + '/island.previous', previous, label + '-previous')
        snapshot(previous.read_bytes())
    rows = [json.loads(line) for line in (EVIDENCE / ('motion-hud-device-' + label + '.log')).read_text().splitlines()
            if line.startswith('{')]
    metrics = [row for row in rows if 'target_fps' in row]
    totals = [row for row in rows if row.get('event') == 'feedback_totals']
    assert len(metrics) == len(totals) == 1 and metrics[0]['audio_ok']
    record(label + '-metrics', metrics[0])
    record(label + '-feedback-totals', totals[0])
    if scenario not in ('replay', 'combined', 'coast', 'wind-load'):
        remote.download(base + '.png', EVIDENCE / ('motion-hud-device-' + label + '.png'), label + '-image')
    launcher = remote.sh("sed -n '/Gizlet launcher:.*energy-island-validation/p' /run/gizlet-session.log | tail -n 2",
                         label + '-launcher')
    record(label + '-launcher', launcher)
    assert 'finished with status 0' in launcher['stdout']
    print(json.dumps(metrics[0]), flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('action', choices=['bundle', 'baseline', 'upload', 'install', 'helpers',
                                         'start', 'sample', 'collect', 'input', 'sigterm', 'cleanup'])
    parser.add_argument('--source', type=Path)
    parser.add_argument('--case', default='replay')
    parser.add_argument('--label')
    parser.add_argument('--keep-save', action='store_true')
    parser.add_argument('--events', help='每行type code value delay，遵循device_input_probe协议')
    parser.add_argument('--terminate', action='store_true', help='输入结束立即SIGTERM，捕获退出帧的实际姿势')
    args = parser.parse_args()
    assert re.fullmatch('[a-z-]+', args.case)
    label = args.label or args.case
    assert re.fullmatch('[a-z-]+', label)
    if args.action == 'bundle':
        assert args.source
        bundle(args.source)
        return
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    remote = Remote()
    base = PREFIX + '-' + args.case
    try:
        if args.action == 'baseline':
            record('baseline-current', remote.sh('date -u\ngizlet target\nsha256sum ' + NORMAL +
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
                subprocess.run(['aarch64-linux-gnu-g++', '-std=c++23', '-O2', '-Wall', '-Wextra',
                                '-Wpedantic', '-Werror', str(PROJECT / 'tools' / source), '-o', str(local)], check=True)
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
            command = "date -u +%FT%TZ\nps -eo pid,ppid,uid,args | awk '$NF ~ /native-io.github.jark006.energy-island-validation-.*\\/bin\\/energy-island$/ {print; p=$1; system(\"sed -n \\\"/VmRSS:/p; /VmHWM:/p; /Threads:/p; /NoNewPrivs:/p\\\" /proc/\"p\"/status\"); system(\"sha256sum \"$NF)}'\ncat /sys/class/devfreq/ff400000.gpu/cur_freq\nhead -4 /proc/meminfo\ntail -4 " + base + '.log'
            result = remote.sh(command, label + '-sample')
            path = EVIDENCE / ('motion-hud-device-' + label + '-samples.json')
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
app_pid=$(ps -eo pid,args | awk '$NF ~ /native-io.github.jark006.energy-island-validation-.*\/bin\/energy-island$/ {print $1}')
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
app_pid=$(ps -eo pid,args | awk '$NF ~ /native-io.github.jark006.energy-island-validation-.*\/bin\/energy-island$/ {print $1}')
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
        elif args.action == 'cleanup':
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
            record('uninstall', remote.sh('gizlet uninstall ' + APP, 'uninstall', 60))
            remote.sh('rm -f ' + SAVE + '/island.save ' + SAVE + '/island.previous', 'clear-test-save')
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
            candidate = json.loads((EVIDENCE / 'motion-hud-device-candidate.json').read_text())
            assert installed['stdout'].split()[0] == candidate['elf_sha256']
            final = remote.sh('sha256sum ' + NORMAL + '/island.save ' + NORMAL +
                              '/island.previous\ngizlet list\n'
                              "ps -eo pid,ppid,uid,args | sed -n '/native-io.github.jark006.energy-island\\|energy-island-motion-hud/p'", 'final')
            record('final', final)
            baseline = json.loads((EVIDENCE / 'motion-hud-device-baseline.json').read_text())
            expected = re.findall(r'^([0-9a-f]{64})  .*island\.(?:save|previous)$', baseline['stdout'], re.M)
            actual = re.findall(r'^([0-9a-f]{64})  .*island\.(?:save|previous)$', final['stdout'], re.M)
            assert len(expected) == 2 and expected == actual
            paths = [PREFIX + suffix for suffix in ('-case', '-bundle.gzl', '-original.gzl', '-input',
                                                    '-awake', '-input.log', '-awake.log', '-input.status', '-awake.status')]
            scenarios = {Path(name).stem for name in candidate['seeds']}
            scenarios.update(('replay', 'garden-continue', 'core-continue', 'wind-continue', 'tide-continue'))
            for scenario in sorted(scenarios):
                paths.extend(PREFIX + '-' + scenario + suffix for suffix in ('.log', '.save', '.png'))
            remote.sh('rm -f ' + ' '.join(shlex.quote(path) for path in paths), 'remove-test-files')
            print('临时身份已清理，正式同源候选已安装，原两档未改，正式游戏未启动', flush=True)
    finally:
        remote.close()


if __name__ == '__main__':
    main()
