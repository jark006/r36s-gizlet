#!/usr/bin/env python3
"""隔离比较365850d与组合建树候选；每次安装先保全当前普通两档。"""
import argparse
import importlib.util
from pathlib import Path
import re
import subprocess
import sys
import time

sys.dont_write_bytecode = True
PROJECT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('build_cost_device_base',
                                            PROJECT / 'scripts/device_frame_cost.py')
base = importlib.util.module_from_spec(spec)
spec.loader.exec_module(base)


def configure(series):
    base.configure(series)
    base.BUILD = PROJECT / 'build/build-cost-device' / series
    base.EVIDENCE = PROJECT.parents[1] / 'docs/energy-island/p07/evidence/device-build-cost' / series
    base.BUILD.mkdir(parents=True, exist_ok=True)
    base.EVIDENCE.mkdir(parents=True, exist_ok=True)
    for module in (base.p, base.c, base.c.d):
        module.BUILD, module.EVIDENCE = base.BUILD, base.EVIDENCE


def prepare(source, source_ref):
    base.prepare(source)
    if source_ref is None:
        return
    # 旧ELF来自已冻结提交；诊断种子／工具则由当前源码生成，分别记录。
    reference = subprocess.check_output(['git', 'rev-parse', '--verify', source_ref + '^{commit}'],
                                        cwd=PROJECT, text=True).strip()
    paths = subprocess.check_output(['git', 'ls-tree', '-r', '--name-only', reference, '--',
        'games/energy-island/src', 'games/energy-island/scripts', 'games/energy-island/tools'],
        cwd=PROJECT.parents[1], text=True).splitlines()
    value = base.candidate()
    value['diagnostic_source_code'] = value['source_code']
    value['source_code'] = {str(Path(path).relative_to('games/energy-island')):
        base.c.sha256(subprocess.check_output(['git', 'show', reference + ':' + path],
                                             cwd=PROJECT.parents[1])) for path in paths}
    value['source_ref'] = reference
    base.record('candidate', value)


def lifecycle(remote):
    remote.sh('printf "0\\n" > ' + base.PREFIX + '-profile', 'life-profile-off')
    for case in ('core-lifecycle', 'camera-continue', 'core-menu-exit'):
        base.baseline(remote)
        base.record('life-' + case + '-config', {
            'case': case, 'profile': False, 'elf_sha256': base.candidate()['elf_sha256']})
        base.c.run_case(remote, case, 'life-')
        base.baseline(remote)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('prepare', 'install', 'run', 'lifecycle', 'cleanup'))
    parser.add_argument('--source', type=Path)
    parser.add_argument('--source-ref', help='旧原包的源码提交；省略则使用当前工作区')
    parser.add_argument('--series', choices=('baseline', 'reuse'), default='baseline')
    parser.add_argument('--cases', nargs='+', choices=('garden', 'wind', 'core', 'replay'),
                        default=['garden'])
    parser.add_argument('--profile', choices=('on', 'off'), default='on')
    parser.add_argument('--label', default=time.strftime('%Y%m%d-%H%M%S', time.gmtime()))
    args = parser.parse_args()
    assert re.fullmatch('[a-z0-9][a-z0-9-]{0,95}', args.label)
    configure(args.series)
    if args.action == 'prepare':
        if args.source is None:
            parser.error('prepare需要--source冻结原生包')
        prepare(args.source.resolve(), args.source_ref)
        return
    remote = base.c.Remote()
    try:
        if args.action == 'install':
            base.install(remote)
        elif args.action == 'cleanup':
            base.cleanup(remote)
            remote.sh('rm -f -- ' + base.PREFIX + '-terrain-probe', 'cleanup-terrain-probe')
        elif args.action == 'lifecycle':
            lifecycle(remote)
        else:
            for case in args.cases:
                label = args.label.rstrip('-') + '-' + case + '-profile-' + args.profile
                base.run_case(remote, case, label, args.profile == 'on')
    finally:
        remote.close()


if __name__ == '__main__':
    main()
