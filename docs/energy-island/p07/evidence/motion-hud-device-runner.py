"""本轮冻结4257候选的真实输入与有限场景采集；原始失败单列，不替代实体体验。"""
import importlib.util
import json
from pathlib import Path
import re
import shlex
import sys
import time

ROOT = Path(__file__).resolve().parents[4]
spec = importlib.util.spec_from_file_location('device', ROOT / 'games/energy-island/scripts/device-motion-hud.py')
d = importlib.util.module_from_spec(spec)
spec.loader.exec_module(d)
header = Path('/usr/include/linux/input-event-codes.h').read_text()

def code(name):
    return int(re.search(r'^#define\s+' + name + r'\s+(0x[0-9a-fA-F]+|[0-9]+)\b', header, re.M)[1], 0)

def tap(name, wait=180):
    return [(1, code(name), 1, 100), (1, code(name), 0, wait)]

def axis(name, value, duration, released=0):
    return [(3, code(name), value, duration), (3, code(name), 0, released)]

def start(r, case, label, keep=False):
    base = d.PREFIX + '-' + case
    command = 'set -eu\n'
    if not keep:
        command += 'rm -f ' + d.SAVE + '/island.save ' + d.SAVE + '/island.previous\n'
    command += 'rm -f ' + base + '.log ' + base + '.save ' + base + '.png\n'
    command += 'printf "%s\\n" ' + case + ' > ' + d.PREFIX + '-case\n'
    command += 'chmod 644 ' + d.PREFIX + '-case\ngizlet start ' + d.APP
    d.record(label + '-start', r.sh(command, label + '-start'))
    time.sleep(5)
    identity = r.sh("ps -eo pid,ppid,uid,args | awk '$NF ~ /native-io.github.jark006.energy-island-validation-.*\\/bin\\/energy-island$/ {print; p=$1; system(\"sed -n \\\"/VmRSS:/p; /NoNewPrivs:/p\\\" /proc/\"p\"/status\"); system(\"sha256sum \"$NF)}'\ntail -10 " + base + '.log', label + '-identity')
    assert '4257e9201fa42521af7f1cd7a7b0c4d035b01eafb1ebc487b41842631e23ae11' in identity['stdout']
    d.record(label + '-identity', identity)

def send(r, events, label, terminate=False):
    request = ''.join(f'{a} {b} {c} {t}\n' for a, b, c, t in events)
    command = d.PREFIX + '-input ' + shlex.quote(request)
    if terminate:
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
printf 'SIGTERM process_and_supervisor_exit_ms=%s\n' "$((($(date +%s%N)-started_ns)/1000000))"
'''
    result = r.sh(command, label + '-input', 50)
    assert result['stdout'].startswith('OK\n')
    d.record(label + '-input-actions', {'events': request, 'result': result,
                                      'terminated_after_input': terminate})
    if terminate:
        d.record(label + '-sigterm', result)

def rows(label):
    return [json.loads(line) for line in (d.EVIDENCE / ('motion-hud-device-' + label + '.log')).read_text().splitlines()
            if line.startswith('{')]

def repair_once(label, index):
    events = rows(label)
    feedback = [x for x in events if x.get('event') == 'feedback' and x.get('repair_started')]
    assert len(feedback) == 1 and feedback[0]['repair_place'] == index
    assert any(x.get('panel_after') == 4 for x in events)

def run(case):
    r = d.Remote()
    try:
        if case in ('wind-early-retry', 'tide-early'):
            scenario = 'wind' if case.startswith('wind') else 'tide'
            start(r, scenario, case)
            send(r, tap('BTN_EAST') + tap('BTN_EAST', 3200) + tap('BTN_SOUTH', 150), case, True)
            d.collect(r, scenario, case)
            repair_once(case, 3 if scenario == 'wind' else 4)
            print('实际菜单修复／3.2秒面板等待／归位初段通过', case, flush=True)
        elif case.endswith('-continue'):
            original = {'wind-continue': 'wind-early-retry', 'tide-continue': 'tide-early',
                        'garden-continue': 'garden-lifecycle', 'core-continue': 'core-ending'}[case]
            final = d.EVIDENCE / ('motion-hud-device-' + original + '-final.save')
            r.upload(final, d.SAVE + '/island.save', case + '-actual-current')
            previous = d.EVIDENCE / ('motion-hud-device-' + original + '-previous.save')
            if previous.exists():
                r.upload(previous, d.SAVE + '/island.previous', case + '-actual-previous')
            else:
                r.sh('rm -f ' + d.SAVE + '/island.previous', case + '-no-previous')
            start(r, case, case, True)
            send(r, tap('BTN_EAST', 800), case, True)
            d.collect(r, case, case)
            assert (d.EVIDENCE / ('motion-hud-device-' + case + '-previous.save')).read_bytes() == final.read_bytes()
            totals = json.loads((d.EVIDENCE / ('motion-hud-device-' + case + '-feedback-totals.json')).read_text())
            assert totals['repair_started'] == 0 and totals['ending'] == 0
            print('普通Saves.load／标题继续，无修复或结尾重播', case, flush=True)
        elif case in ('idle', 'walk', 'sprint', 'stop', 'hop', 'collect', 'beacon'):
            start(r, case, case)
            if case == 'walk':
                events = axis('ABS_Y', 32767, 600)
            elif case == 'sprint':
                events = [(1, code('BTN_SOUTH'), 1, 0)] + axis('ABS_Y', 32767, 600) + [(1, code('BTN_SOUTH'), 0, 0)]
            elif case == 'stop':
                events = axis('ABS_Y', 32767, 600, 800)
            elif case == 'hop':
                events = [(1, code('BTN_NORTH'), 1, 100), (1, code('BTN_NORTH'), 0, 100)]
            elif case == 'collect':
                events = tap('BTN_EAST', 500)
            else:
                events = [(0, 0, 0, 150)]
            send(r, events, case, True)
            d.collect(r, case, case)
            print('实际输入／渲染图收齐', case, flush=True)
        elif case == 'garden-lifecycle':
            start(r, 'garden', case)
            send(r, tap('BTN_EAST') + tap('BTN_EAST', 3200), case + '-panel')
            panel = r.sh('cat ' + d.PREFIX + '-garden.log', case + '-panel-log')['stdout']
            (d.EVIDENCE / ('motion-hud-device-' + case + '-panel.log')).write_text(panel)
            assert not any(json.loads(x).get('repair_started') for x in panel.splitlines() if x.startswith('{'))
            events = tap('BTN_SOUTH', 100) + tap('BTN_START', 1500) + tap('BTN_SOUTH', 1600)
            events += tap('BTN_EAST') + tap('BTN_DPAD_DOWN') + tap('BTN_DPAD_DOWN') + tap('BTN_EAST') + tap('BTN_SOUTH')
            events += axis('ABS_Y', 32767, 2300, 150)
            events += tap('BTN_MODE', 1800) + tap('BTN_DPAD_DOWN', 500) + tap('BTN_SOUTH', 500)
            events += tap('BTN_SELECT') + tap('BTN_TR') + tap('BTN_DPAD_DOWN') * 5 + tap('BTN_EAST', 1000)
            events += tap('BTN_SOUTH') + tap('BTN_SOUTH')
            send(r, events, case, True)
            d.collect(r, 'garden', case)
            repair_once(case, 2)
            events = rows(case)
            focus = [x for x in events if x.get('event') == 'focus']
            assert any(not x['active'] for x in focus) and any(x['active'] for x in focus)
            assert any(x.get('panel_after') == 13 for x in events)
            print('修复／Pause／停供／FN／砾页／SIGTERM收齐', flush=True)
        elif case == 'core-ending':
            start(r, 'core', case)
            events = tap('BTN_EAST') + tap('BTN_EAST', 3200) + tap('BTN_SOUTH', 1500)
            events += tap('BTN_EAST') + tap('BTN_DPAD_DOWN') + tap('BTN_EAST') + tap('BTN_EAST') + tap('BTN_EAST') + tap('BTN_SOUTH')
            events += tap('BTN_START') + tap('BTN_DPAD_DOWN') * 4 + tap('BTN_EAST', 1000)
            send(r, events, case)
            d.collect(r, 'core', case)
            repair_once(case, 5)
            totals = json.loads((d.EVIDENCE / ('motion-hud-device-' + case + '-feedback-totals.json')).read_text())
            assert totals['ending'] == 1
            print('实际中枢修复／结尾事务／菜单保存退出通过', flush=True)
        else:
            raise ValueError(case)
    finally:
        r.close()

if __name__ == '__main__':
    for value in sys.argv[1:]:
        run(value)
