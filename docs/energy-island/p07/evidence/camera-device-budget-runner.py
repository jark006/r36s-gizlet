"""定时收集同源Launcher场；本机观察器独立运行，模型等待不影响采样窗口。"""
import importlib.util
import json
from pathlib import Path
import sys
import time

ROOT = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('camera_runner', ROOT / 'camera-device-runner.py')
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)
d = runner.d


def progress(case, stage, **extra):
    value = {'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
             'case': case, 'stage': stage, **extra}
    d.record('progress', value)
    print(json.dumps(value, ensure_ascii=False), flush=True)


def run_budget(case):
    remote = d.Remote()
    samples = []
    try:
        progress(case, 'starting')
        runner.start(remote, case, case)
        base = d.PREFIX + '-' + case
        candidate = json.loads((d.EVIDENCE / 'camera-device-candidate.json').read_text())
        sample_command = "date -u +%FT%TZ\nps -eo pid,ppid,uid,args | awk '$NF ~ /native-" + d.APP
        sample_command += r'''-.*\/bin\/energy-island$/ {print; p=$1; system("sed -n \"/VmRSS:/p; /VmHWM:/p; /Threads:/p; /NoNewPrivs:/p\" /proc/"p"/status"); system("sha256sum "$NF)}'
cat /sys/class/devfreq/ff400000.gpu/cur_freq
head -4 /proc/meminfo
'''
        sample_command += 'tail -4 ' + base + '.log\n'
        sample_command += 'if test -f ' + base + '.save; then echo CAMERA_SCENE_FINISHED; fi'
        for index in range(90):
            sample = remote.sh(sample_command, case + '-timed-sample-' + str(index))
            if 'VmHWM:' in sample['stdout']:
                assert candidate['elf_sha256'] in sample['stdout']
                samples.append(sample)
                d.record(case + '-samples', samples)
            progress(case, 'sampling', samples=len(samples), index=index)
            if 'CAMERA_SCENE_FINISHED' in sample['stdout']:
                break
            time.sleep(10)
        else:
            raise RuntimeError('未在有限采样窗口内结束')
        assert samples
        d.collect(remote, case, case)
        progress(case, 'collected', samples=len(samples))
    except Exception as error:
        d.record(case + '-budget-failure', {'error': repr(error), 'samples': len(samples),
                                          'scope': '未收齐场，不计入成功预算'})
        progress(case, 'failed', error=repr(error))
        raise
    finally:
        remote.close()


if __name__ == '__main__':
    for case in sys.argv[1:]:
        if case in ('replay', 'combined', 'coast', 'wind-load'):
            run_budget(case)
        else:
            progress(case, 'input-starting')
            runner.run(case)
            progress(case, 'input-collected')
    progress('all', 'finished')
