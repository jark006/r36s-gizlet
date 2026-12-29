"""冻结镜头候选的实际虚拟输入；合成前置、截图与自动路线不替代实体体验。"""
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import sys
import time

ROOT = Path(__file__).resolve().parents[4]
spec = importlib.util.spec_from_file_location(
    'camera_device', ROOT / 'games/energy-island/scripts/device-camera.py')
d = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d)
HEADER = Path('/usr/include/linux/input-event-codes.h').read_text()


def case_label(case):
    prefix = os.environ.get('ENERGY_ISLAND_CAMERA_RUN_PREFIX', '')
    assert re.fullmatch('[a-z0-9-]*', prefix)
    return prefix + case


def code(name):
    return int(re.search(r'^#define\s+' + name + r'\s+(0x[0-9a-fA-F]+|[0-9]+)\b',
                         HEADER, re.M)[1], 0)


def tap(name, wait=180):
    return [(1, code(name), 1, 100), (1, code(name), 0, wait)]


def axis(name, value, duration, released=0):
    return [(3, code(name), value, duration), (3, code(name), 0, released)]


def start(remote, case, label, keep=False):
    candidate = json.loads((d.EVIDENCE / 'camera-device-candidate.json').read_text())
    base = d.PREFIX + '-' + case
    command = 'set -eu\n'
    if not keep:
        command += 'rm -f ' + d.SAVE + '/island.save ' + d.SAVE + '/island.previous\n'
    command += 'rm -f ' + base + '.log ' + base + '.save ' + base + '.png\n'
    command += 'printf "%s\\n" ' + shlex.quote(case) + ' > ' + d.PREFIX + '-case\n'
    command += 'chmod 644 ' + d.PREFIX + '-case\ngizlet start ' + d.APP
    d.record(label + '-start', remote.sh(command, label + '-start'))
    pattern = 'native-' + d.APP + r'-.*\/bin\/energy-island$'
    command = "ps -eo pid,ppid,uid,args | awk '$NF ~ /" + pattern
    command += "/ {print; p=$1; system(\"sed -n \\\"/VmRSS:/p; /NoNewPrivs:/p\\\" /proc/\"p\"/status\"); system(\"sha256sum \"$NF)}'\n"
    command += 'head -4 /proc/meminfo\ntail -10 ' + base + '.log 2>/dev/null || true'
    for attempt in range(15):
        identity = remote.sh(command, label + '-startup-probe-' + str(attempt))
        d.record(label + '-startup-probe-' + str(attempt), identity)
        if candidate['elf_sha256'] in identity['stdout']:
            d.record(label + '-identity', identity)
            return identity
        time.sleep(1)
    raise RuntimeError('本场启动身份在有限只读轮询后仍未知；不得重launch或清档')


def send(remote, events, label, terminate=False):
    request = ''.join(f'{kind} {button} {value} {delay}\n'
                      for kind, button, value, delay in events)
    command = d.PREFIX + '-input ' + shlex.quote(request)
    if terminate:
        pattern = 'native-' + d.APP + r'-.*\/bin\/energy-island$'
        command += "\napp_pid=$(ps -eo pid,args | awk '$NF ~ /" + pattern + "/ {print $1}')\n"
        command += r'''[ -n "$app_pid" ] || exit 71
supervisor_pid=$(ps -o ppid= -p "$app_pid" | tr -d ' ')
started_ns=$(date +%s%N)
kill -TERM "$app_pid"
count=0
while kill -0 "$app_pid" 2>/dev/null || kill -0 "$supervisor_pid" 2>/dev/null; do
    count=$((count+1)); [ "$count" -le 100 ] || exit 72; sleep 0.05
done
printf 'SIGTERM process_and_supervisor_exit_ms=%s\n' "$((($(date +%s%N)-started_ns)/1000000))"
'''
    result = remote.sh(command, label + '-input', 50)
    d.record(label + '-input-actions', {'events': request, 'result': result,
                                      'terminated_after_input': terminate})
    assert result['stdout'].startswith('OK\n')
    if terminate:
        d.record(label + '-sigterm', result)


def rows(label):
    path = d.EVIDENCE / ('camera-device-' + label + '.log')
    return [json.loads(line) for line in path.read_text().splitlines()
            if line.startswith('{')]


def continue_actual(remote, label):
    source = d.EVIDENCE / ('camera-device-' + case_label('core-lifecycle') + '-final.save')
    assert source.exists()
    remote.upload(source, d.SAVE + '/island.save', 'camera-continue-current')
    previous = d.EVIDENCE / ('camera-device-' + case_label('core-lifecycle') + '-previous.save')
    if previous.exists():
        remote.upload(previous, d.SAVE + '/island.previous', 'camera-continue-previous')
    else:
        remote.sh('rm -f ' + d.SAVE + '/island.previous', 'camera-continue-no-previous')
    start(remote, 'camera-continue', label, True)
    time.sleep(3)
    send(remote, tap('BTN_EAST', 800), label, True)
    d.collect(remote, 'camera-continue', label)
    actual = d.EVIDENCE / ('camera-device-' + label + '-previous.save')
    assert actual.read_bytes() == source.read_bytes()
    totals = json.loads((d.EVIDENCE / ('camera-device-' + label + '-feedback-totals.json')).read_text())
    assert totals['repair_started'] == totals['ending'] == 0


def run(case):
    remote = d.Remote()
    label = case_label(case)
    try:
        if case == 'camera-continue':
            continue_actual(remote, label)
            return
        scenario = 'core-default' if case in ('core-orbit', 'core-lifecycle', 'core-menu-exit') else case
        if case == 'core-lifecycle':
            scenario = 'core-close'
        if case == 'workshop-orbit':
            scenario = 'workshop-crossing'
        elif case == 'shelter-orbit':
            scenario = 'shelter-diagonal'
        start(remote, scenario, label)
        # ELF出现早于资源/首帧就绪；留出真实初始化时间再发送输入。
        time.sleep(3)
        terminate = True
        if case == 'core-orbit':
            events = axis('ABS_RX', 32767, 2100, 600)
        elif case == 'core-lifecycle':
            events = tap('BTN_START', 1200) + tap('BTN_SOUTH', 600)
            events += tap('BTN_MODE', 1800) + tap('BTN_DPAD_DOWN', 500) + tap('BTN_SOUTH', 500)
        elif case == 'core-menu-exit':
            events = tap('BTN_START') + tap('BTN_DPAD_DOWN') * 4 + tap('BTN_EAST', 1200)
            terminate = False
        elif case in ('workshop-orbit', 'shelter-orbit'):
            events = axis('ABS_RX', 32767, 2800, 1000)
        else:
            events = [(0, 0, 0, 150)]
        send(remote, events, label, terminate)
        d.collect(remote, scenario, label)
        events = rows(label)
        if case == 'core-lifecycle':
            focus = [event for event in events if event.get('event') == 'focus']
            assert len(focus) == 2 and not focus[0]['active'] and focus[1]['active']
            assert any(event.get('panel_after') == 2 for event in events)
        print('实际输入、同源身份、保存与Launcher退出0收齐:', case, flush=True)
    except Exception as error:
        d.record(label + '-runner-failure', {'error': repr(error), 'case': case,
                                          'scope': '本场未收齐；不得计入成功场'})
        raise
    finally:
        remote.close()


if __name__ == '__main__':
    for case in sys.argv[1:]:
        run(case)
