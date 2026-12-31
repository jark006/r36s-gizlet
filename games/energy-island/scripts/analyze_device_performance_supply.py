#!/usr/bin/env python3
"""独立核算冻结的Launcher采证；只读设备文件，不把诊断输入当作实体体验。"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import sys
import zlib

sys.dont_write_bytecode = True
PROJECT = Path(__file__).resolve().parents[1]
DEFAULT_EVIDENCE = PROJECT.parents[1] / 'docs/energy-island/p07/evidence/device-performance-supply'
APP = 'io.github.jark006.energy-island-performance-validation'
PREFIX = '/tmp/energy-island-performance'
NORMAL = '/run/gizlet/profile/apps/io.github.jark006.energy-island'
SOURCE_SHA = '265e648eb91f6c8665876509afa159b856d28bab3ac252a2a4788da85fecdcc0'
ELF_SHA = '0038e4682bc1b60717b1d2ef4c34a586f7edb5dc3a47118d97f615b51b925663'
PLACES = ('landing_workshop', 'meadow_camp', 'sun_garden', 'wind_crossing', 'tide_gate', 'island_core')
RECORDS = ('memory_seed', 'memory_chime', 'memory_tide', 'memory_home')
BOOSTS = ('workshop', 'garden', 'wind', 'tide')
ITEMS = ('wood', 'stone', 'crystal', 'brace', 'wire')
MAIN_CASES = ('replay', 'shelter-diagonal', 'shelter-orbit', 'wall-walk', 'shelter-hop',
              'safe-return', 'garden-repair', 'wind-repair', 'tide-repair', 'core-repair',
              'core-lifecycle', 'camera-continue', 'core-menu-exit', 'hop-freeze',
              'combined', 'coast', 'wind-load')
KNOWN_CASES = (*MAIN_CASES, 'right-positive', 'right-negative', 'ending-menu', 'wall-contact')
LOADS = ('combined', 'coast', 'wind-load')
CHECKS = 0


def require(value, message):
    global CHECKS
    CHECKS += 1
    if not value:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


class Evidence:
    def __init__(self, root):
        self.root = root
        self.inputs = {}

    def read(self, name):
        data = (self.root / name).read_bytes()
        digest = sha(data)
        require(name not in self.inputs or self.inputs[name] == digest, '分析期间证据变化：' + name)
        self.inputs[name] = digest
        return data

    def json(self, name):
        return json.loads(self.read(name))

    def stable(self):
        return all(sha((self.root / name).read_bytes()) == digest for name, digest in self.inputs.items())


def snapshot(data, name):
    header, body = data.split(b'\n', 1)
    magic, schema, content, generation, length, expected = header.decode().split()
    require(magic == 'ENERGY_ISLAND' and schema == content == '1', name + '：快照身份不匹配')
    require(len(body) == int(length), name + '：快照长度错误')
    digest = 14695981039346656037
    for byte in f'{schema} {content} {generation}\n'.encode() + body:
        digest = ((digest ^ byte) * 1099511628211) & ((1 << 64) - 1)
    require(digest == int(expected), name + '：完整性FNV错误')
    result = {'sha256': sha(data), 'bytes': len(data), 'generation': int(generation),
              'fnv_verified': True, 'places': {}, 'nodes': {}}
    declared = {}
    for line in body.decode().splitlines():
        parts = line.split()
        key = parts[0]
        if key == 'player':
            require(len(parts) == 13, name + '：玩家字段数错误')
            values = list(map(float, parts[1:11]))
            require(all(math.isfinite(value) for value in values), name + '：玩家非有限值')
            result['player'], result['player_ids'] = values, parts[11:]
        elif key == 'inventory':
            require(parts[1::2] == list(ITEMS), name + '：物品身份／数量错误')
            result[key] = dict(zip(parts[1::2], map(int, parts[2::2])))
            require(all(0 <= value <= 999 for value in result[key].values()), name + '：库存越界')
        elif key == 'places' or key == 'nodes':
            declared[key] = int(parts[1])
        elif key == 'place':
            require(parts[1] in PLACES and parts[1] not in result['places'], name + '：地点身份错误')
            flags = list(map(int, parts[2:]))
            require(len(flags) == 3 and set(flags) <= {0, 1}, name + '：地点真值错误')
            result['places'][parts[1]] = flags
        elif key == 'node':
            require(parts[1] not in result['nodes'], name + '：重复节点')
            value = float(parts[2])
            require(math.isfinite(value) and 0 <= value <= 90.00001, name + '：节点进度错误')
            result['nodes'][parts[1]] = value
        elif key == 'records':
            result[key] = parts[2:]
            require(int(parts[1]) == len(result[key]) and len(set(result[key])) == len(result[key]) and
                    set(result[key]) <= set(RECORDS), name + '：记录身份错误')
        elif key == 'boosts':
            result[key] = parts[1:]
            require(len(result[key]) == 4 and set(result[key]) <= {*BOOSTS, '-'}, name + '：请求身份错误')
            selected = [value for value in result[key] if value != '-']
            require(len(selected) == len(set(selected)), name + '：重复请求')
        elif key in ('upgrades', 'ending', 'settings'):
            result[key] = list(map(int, parts[1:]))
    require(set(result['places']) == set(PLACES) and declared.get('places') == 6, name + '：地点集合不完整')
    require(declared.get('nodes') == len(result['nodes']), name + '：节点集合不完整')
    require(all(key in result for key in ('player', 'inventory', 'records', 'boosts', 'upgrades', 'ending', 'settings')),
            name + '：快照组缺失')
    require(len(result['upgrades']) == 2 and set(result['upgrades']) <= {0, 1} and
            result['ending'] in ([0], [1]), name + '：升级或结尾字段错误')
    require(len(result['settings']) == 2 and set(result['settings']) <= {0, 1}, name + '：设置字段错误')
    require(result['player_ids'][0] in PLACES and result['places'][result['player_ids'][0]][0] == 1 and
            result['player_ids'][1] in (*PLACES, '-'), name + '：玩家安全点或标记身份错误')
    require(not result['ending'][0] or result['places']['island_core'][1], name + '：结尾缺中枢事实')
    require(not result['places']['island_core'][1] or
            all(result['places'][place][1] for place in PLACES[2:5]), name + '：中枢缺地方前置')
    return result


def seed_snapshot(candidate, scenario):
    source = candidate['seeds'][scenario + '.save']
    body = source['body'].encode()
    prefix = f"1 1 {source['generation']}\n".encode()
    digest = 14695981039346656037
    for byte in prefix + body:
        digest = ((digest ^ byte) * 1099511628211) & ((1 << 64) - 1)
    data = f"ENERGY_ISLAND 1 1 {source['generation']} {len(body)} {digest}\n".encode() + body
    require(sha(data) == source['sha256'], '候选种子正文／代数与原SHA不符：' + scenario)
    return snapshot(data, 'seed-' + scenario)


def normal_hashes(text):
    matches = re.findall(r'^([0-9a-f]{64})  ' + re.escape(NORMAL) + r'/island\.(save|previous)$', text, re.M)
    require(len(matches) == 2, '正式两档SHA记录不完整')
    return {name: digest for digest, name in matches}


def native_rows(text):
    return re.findall(r'^\s*(\d+)\s+(\d+)\s+(\d+)\s+([^\n]*native-' + re.escape(APP) +
                      r'-[^\n]*/bin/energy-island)\s*$', text, re.M)


def native_identity(row, app_pid, supervisor_pid, uid=None):
    require(row['exit_code'] == 0, '采样请求失败')
    text = row['stdout']
    found = native_rows(text)
    require(len(found) == 1, '运行身份不是唯一原生进程')
    pid, ppid, actual_uid, command = found[0]
    require((int(pid), int(ppid)) == (app_pid, supervisor_pid), '采样原生／监督PID变化')
    require(20000 <= int(actual_uid) <= 59999 and (uid is None or int(actual_uid) == uid), '原生应用UID错误')
    require(re.search(r'^NoNewPrivs:\s+1\s*$', text, re.M) and
            re.search(r'^TracerPid:\s+0\s*$', text, re.M), '原生沙箱或无跟踪身份错误')
    require(re.search(r'^' + ELF_SHA + r'  [^\n]*native-' + re.escape(APP) +
                      r'-[^\n]*/bin/energy-island\s*$', text, re.M), '采样ELF不是冻结候选')
    return int(actual_uid), command


def png_size(data):
    require(data[:8] == b'\x89PNG\r\n\x1a\n', '截图不是PNG')
    offset, dimensions, ended, image_data = 8, None, False, False
    while offset + 12 <= len(data):
        length = struct.unpack('>I', data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        payload = data[offset + 8:offset + 8 + length]
        require(offset + 12 + length <= len(data), 'PNG块被截断')
        crc = struct.unpack('>I', data[offset + 8 + length:offset + 12 + length])[0]
        require(zlib.crc32(kind + payload) & 0xffffffff == crc, 'PNG块CRC错误')
        if kind == b'IHDR':
            require(dimensions is None and length == 13, 'PNG头错误')
            dimensions = list(struct.unpack('>II', payload[:8]))
        if kind == b'IDAT':
            image_data = True
        offset += length + 12
        if kind == b'IEND':
            require(length == 0, 'PNG结尾块错误')
            ended = True
            break
    require(ended and image_data and offset == len(data) and dimensions and min(dimensions) > 0, 'PNG不完整')
    return dimensions


def downloaded(evidence, label, suffix, calls):
    data = evidence.read('device-' + label + suffix)
    receipt_label = label + ('-previous' if suffix == '-previous.save' else '-image' if suffix == '.png' else suffix)
    receipt = evidence.json('device-' + receipt_label + '-download.json')
    require(receipt['exit_code'] == 0 and receipt['bytes'] == len(data) and receipt['sha256'] == sha(data),
            '下载回执与实际文件不符：' + suffix)
    require(receipt['source'].startswith((PREFIX + '-', '/run/gizlet/profile/apps/' + APP + '/')),
            '文件不属于本临时场：' + suffix)
    hashes = calls.get(receipt_label + '-download-sha', [])
    require(hashes and hashes[-1]['exit_code'] == 0 and hashes[-1]['stdout'].split()[0] == sha(data),
            '缺远端同SHA证明：' + suffix)
    return data, receipt['source']


def audit_delivery(evidence, expected, boot):
    transfer = evidence.json('transfer-original.json')
    require(transfer['sha256'] == SOURCE_SHA and transfer['destination'] == PREFIX + '-original.gzl',
            '正式交付上传的原包不符')
    install = evidence.json('install-formal.json')
    require(install['exit_code'] == 0 and not install.get('stdout_truncated', False) and
            'installed io.github.jark006.energy-island 0.1.0' in install['stdout'], '缺正常正式安装0')
    require(normal_hashes(install['stdout']) == expected, '正式安装改变普通两档')
    payload = evidence.json('formal-installed-elf.json')
    command = payload['executed_command']
    require(payload['exit_code'] == 0 and not payload.get('stdout_truncated', False) and
            'unsquashfs -cat /media/tf1/apps/io.github.jark006.energy-island/payload.sqfs bin/energy-island' in command,
            '安装ELF证明缺实际已安装payload的只读查询')
    first, remainder = payload['stdout'].split('\n', 1)
    require(first.split()[0] == ELF_SHA, '实际已安装payload的ELF不符')
    manifest, end = json.JSONDecoder().raw_decode(remainder)
    require(manifest['id'] == 'io.github.jark006.energy-island' and manifest['version'] == '0.1.0' and
            manifest['target'] == 'aarch64-unknown-linux-gnu' and manifest['tier'] == 'lite' and
            manifest['entry'] == 'bin/energy-island' and manifest['kind'] == 'app' and manifest['runtime'] == 1,
            '实际正式manifest不符')
    require(normal_hashes(remainder[end:]) == expected, '安装后普通两档变化')
    cleanup = evidence.json('device-cleanup.json')
    require(cleanup['exit_code'] == 0 and 'removed ' + APP in cleanup['stdout'], '临时应用未实际uninstall')
    removed = evidence.json('cleanup-extra-files.json')
    expected_paths = {'/run/gizlet/profile/apps/' + APP, PREFIX + '-original.gzl',
                      '/tmp/energy-island-collision-preflight-awake'}
    require(expected_paths <= {row['path'] for row in removed if row['entries_removed'] > 0},
            '临时profile／原包／旧保活文件删除回执不完整')
    final = evidence.json('final-audit.json')
    command = final['executed_command']
    predicates = ('set -eu', 'test ! -e /run/gizlet/profile/apps/' + APP,
                  'test ! -S ' + PREFIX + '-input.sock', 'test -z "$native_processes"',
                  'native-io.github.jark006.energy-island(-performance-validation)?',
                  'ls ' + PREFIX + '-*', '/tmp/energy-island-collision-preflight-awake',
                  'cat /proc/bus/input/devices', '/energy-collision/{print}')
    require(final['exit_code'] == 0 and not final.get('stdout_truncated', False) and
            all(predicate in command for predicate in predicates), '最后审计缺实际执行条件或请求失败')
    require(APP not in final['stdout'] and normal_hashes(final['stdout']) == expected and
            final['stdout'].splitlines()[-1] == boot, '清理后应用残留／普通档／boot不符')
    require('io.github.jark006.energy-island\t0.1.0\t' in final['stdout'], '最后应用列表缺正式本地应用')
    return {'status': 'passed', 'formal_install_exit0': True, 'installed_payload_elf_sha256': ELF_SHA,
            'manifest': manifest, 'normal_saves_unchanged': True, 'temporary_app_uninstalled': True,
            'temporary_profile_removed': True, 'input_socket_absent': True, 'test_tmp_absent': True,
            'temporary_and_formal_native_absent': True, 'test_virtual_input_absent': True,
            'boot_id': boot, 'formal_game_not_running_at_final_audit': True,
            'scope': '只读已安装payload与实际负向审计条件；没有正式游戏启动或实体听感确认'}


def analyze_case(evidence, case, label, candidate, boot, calls, labels, plan):
    start = evidence.json('device-' + label + '-start.json')
    require(start['exit_code'] == 0 and APP in start['stdout'], '没有实际Launcher启动响应')
    identity = evidence.json('device-' + label + '-identity.json')
    pid, supervisor = identity['app_pid'], identity['supervisor_pid']
    uid, command = native_identity(identity, pid, supervisor)
    samples = evidence.json('device-' + label + '-samples.json')
    # 短场wait_finished曾覆写samples列表；只从已保存原始调用恢复当时真实采样，不补造数据。
    original_samples = [row for name, values in calls.items() if name.startswith(label + '-sample-')
                        for row in values]
    all_samples = [identity, *samples, *original_samples]
    unique_samples, seen_samples = [], set()
    for sample in all_samples:
        key = (sample.get('utc'), sample['stdout'])
        if key not in seen_samples:
            unique_samples.append(sample)
            seen_samples.add(key)
    active, hwms, available, gpu_frequencies = [], [], [], set()
    for sample in unique_samples:
        require(sample['exit_code'] == 0, '样本请求失败')
        if not native_rows(sample['stdout']):
            require('VmHWM:' not in sample['stdout'], '缺运行PID但出现进程HWM')
            continue
        native_identity(sample, pid, supervisor, uid)
        active.append(sample)
        hwms.extend(map(int, re.findall(r'^VmHWM:\s+(\d+) kB\s*$', sample['stdout'], re.M)))
        available.extend(map(int, re.findall(r'^MemAvailable:\s+(\d+) kB\s*$', sample['stdout'], re.M)))
        gpu_frequencies.update(int(value) for value in re.findall(r'^([0-9]{7,10})\s*$', sample['stdout'], re.M))
    require(active and hwms and available, '未收齐实际运行PID／HWM／系统余量')
    log, _ = downloaded(evidence, label, '.log', calls)
    rows = [json.loads(line) for line in log.decode().splitlines() if line.startswith('{')]
    summaries = {}
    for name, condition in (('metrics', lambda row: 'target_fps' in row),
                            ('character-totals', lambda row: row.get('event') == 'character_totals'),
                            ('camera-totals', lambda row: row.get('event') == 'camera_totals'),
                            ('feedback-totals', lambda row: row.get('event') == 'feedback_totals')):
        selected = [row for row in rows if condition(row)]
        require(len(selected) == 1, '日志最终汇总缺失或重复：' + name)
        require(selected[0] == evidence.json('device-' + label + '-' + name + '.json'), '汇总JSON与原始日志不同')
        summaries[name] = selected[0]
    metrics, character, camera, feedback = (summaries[key] for key in
                                           ('metrics', 'character-totals', 'camera-totals', 'feedback-totals'))
    require(metrics['version'] == '0.1.0' and metrics['target_fps'] == 30 and metrics['audio_ok'], '目标帧率／版本／音频错误')
    require(metrics['frames'] > 0 and metrics['max_rss_kib'] > 0 and camera['queries'] > 0, '完整帧／RSS／镜头查询缺失')
    for key in ('startup_ms', 'p50_ms', 'p95_ms', 'p99_ms', 'max_ms'):
        require(math.isfinite(metrics[key]) and metrics[key] >= 0, '帧指标非有限：' + key)
    require(metrics['p50_ms'] <= metrics['p95_ms'] <= metrics['p99_ms'] <= metrics['max_ms'] + 0.100001,
            '帧分位数不一致（保留0.1ms直方图向上舍入）')
    require(len(camera['eye']) == len(camera['target']) == 3 and
            all(math.isfinite(value) for value in camera['eye'] + camera['target']), '镜头坐标非有限')
    final_data, source = downloaded(evidence, label, '-final.save', calls)
    current_data, _ = downloaded(evidence, label, '-current.save', calls)
    require(final_data == current_data, 'current不等于同场final')
    final = snapshot(final_data, label + '-final')
    current = snapshot(current_data, label + '-current')
    require(metrics['generation'] == final['generation'], '报告代数与快照不同')
    previous_path = evidence.root / ('device-' + label + '-previous.save')
    previous = None
    if previous_path.exists():
        previous_data, _ = downloaded(evidence, label, '-previous.save', calls)
        previous = snapshot(previous_data, label + '-previous')
        require(previous['generation'] <= final['generation'], 'previous代数高于final')
    before = evidence.json('device-' + label + '-session-before.json')
    launcher = evidence.json('device-' + label + '-launcher.json')
    require(before['boot_id'] == launcher['boot_id'] == boot and before['offset'] == launcher['offset'] and
            before['offset'] >= 0 and launcher['exit_code'] == 0, 'Launcher日志不属于同boot／启动前偏移')
    relevant = [line for line in launcher['stdout'].splitlines() if 'Gizlet launcher:' in line and APP in line]
    starts = [index for index, line in enumerate(relevant) if 'Gizlet launcher: starting ' + APP in line]
    finishes = [index for index, line in enumerate(relevant) if
                'Gizlet launcher: ' + APP + ' finished with status 0' in line]
    require(len(starts) == len(finishes) == 1 and starts[0] < finishes[0] and launcher['finished_status'] == 0,
            '没有唯一同场实际Launcher开始／退出0')
    focus = [row for row in rows if row.get('event') == 'focus']
    inputs = [row for row in rows if row.get('event') == 'input']
    result = {'status': 'passed', 'run_label': label,
              'kind': 'replay' if case == 'replay' else 'load' if case in LOADS else 'short',
              'app_pid': pid, 'supervisor_pid': supervisor, 'uid': uid, 'native_command': command,
              'native_traced': False, 'active_samples': len(active), 'hwm_peak_kib': max(hwms),
              'sample_sources': {'identity': True, 'samples_json': len(samples),
                                 'original_sampler_calls': len(original_samples)},
              'independent_loaded_runtime_sampling': case == 'replay' or case in LOADS,
              'sample_scope': '长场含持续运行采样' if case == 'replay' or case in LOADS else
                              '短场仅启动期的独立PID/HWM，完整峰值另列原生rusage，不称负载期HWM',
              'mem_available_min_kib': min(available), 'gpu_frequencies_hz': sorted(gpu_frequencies),
              'metrics': metrics, 'character': character, 'camera': camera, 'feedback': feedback,
              'camera_final_eye_target_distance_m': math.dist(camera['eye'], camera['target']),
              'current_equals_final': True, 'final': final, 'previous': previous,
              'launcher_offset': before['offset'], 'launcher_exit0': True, 'focus': focus, 'input': inputs}
    scenario = source.removeprefix(PREFIX + '-').removesuffix('.save')
    if case == 'replay':
        require(metrics['replay_complete'] and metrics['frames'] < 30000 and metrics['fixed_delta_ms'] == 50 and
                character['fallbacks'] == 0, '分帧路线未完成或依赖安全调位')
        require(all(final['places'][place][0] for place in PLACES) and
                all(final['places'][place][1] for place in PLACES[2:]), '完整路线地点事实缺失')
        require(final['upgrades'] == [1, 1] and set(final['records']) == set(RECORDS) and final['ending'] == [1],
                '完整路线升级／记录／结尾缺失')
        require(previous is not None, '完整路线缺上一有效快照')
    elif case in LOADS:
        require(metrics['frames'] == 1800 and metrics['fixed_delta_ms'] == 0 and previous is not None,
                '负载不是1800自然帧或缺上一档')
        seed = seed_snapshot(candidate, case)
        require(final['boosts'] == seed['boosts'] and set(final['boosts']) == set(BOOSTS), '负载请求列表与种子不同')
        require(all(final['places'][place][1:] == [1, 1] for place in PLACES[2:5]), '负载来源不全供能')
    else:
        require(metrics['fixed_delta_ms'] == 0 and metrics['frames'] < 6000 and metrics['screenshot_ok'], '短场达到帧上限或截图失败')
        image, _ = downloaded(evidence, label, '.png', calls)
        result['png'] = {'sha256': sha(image), 'bytes': len(image), 'dimensions': png_size(image)}
        actions = evidence.json('device-' + label + '-input-actions.json')
        require(actions['result']['exit_code'] == 0 and actions['result']['stdout'].startswith('OK\n'), '实际输入发送失败')
        if case in ('core-lifecycle', 'camera-continue'):
            matches = re.findall(r'SIGTERM process_and_supervisor_exit_ms=(\d+)', actions['result']['stdout'])
            require(actions['terminated_after_input'] and len(matches) == 1 and int(matches[0]) < 3000,
                    'SIGTERM未实测在3秒内结束')
            result['sigterm_exit_ms'] = int(matches[0])
        if case == 'core-lifecycle':
            require(len(focus) == 2 and not focus[0]['active'] and focus[1]['active'], 'FN失焦／恢复不完整')
            delta = focus[1]['game_seconds'] - focus[0]['game_seconds']
            require(-1e-9 <= delta <= 0.050000001, 'FN把驻留时间补入世界模拟')
            require(any(row['panel_after'] == 2 for row in inputs), '没有真实Pause输入')
            result['fn_world_seconds_delta'] = delta
        if case == 'camera-continue':
            source_data = evidence.read('device-' + labels['core-lifecycle'] + '-final.save')
            require(previous is not None and previous_data == source_data, '普通继续的previous不是来源场final')
            require(feedback['repair_started'] == feedback['ending'] == 0, '普通继续重播首次修复／结尾')
        if case.endswith('-repair'):
            place, cost = {'garden-repair': ('sun_garden', (4, 2, 0, 1, 1)),
                           'wind-repair': ('wind_crossing', (3, 4, 0, 1, 2)),
                           'tide-repair': ('tide_gate', (2, 5, 0, 1, 2)),
                           'core-repair': ('island_core', (0, 6, 0, 2, 3))}[case]
            seed = seed_snapshot(candidate, scenario)
            expected = {item: seed['inventory'][item] - amount for item, amount in zip(ITEMS, cost)}
            require(final['inventory'] == expected and final['places'][place][1] == 1 and
                    feedback['repair_started'] == 1 and feedback['ending'] == 0, '修复扣料／事实／一次反馈错误')
            require(any(row['panel_after'] == 4 for row in inputs), '没有真实设施面板输入')
            result['repair'] = {'place': place, 'seed_inventory': seed['inventory'], 'cost': dict(zip(ITEMS, cost)),
                                'final_inventory': final['inventory'], 'one_feedback': True}
        if case == 'hop-freeze':
            seed = seed_snapshot(candidate, scenario)
            rise = final['player'][1] - seed['player'][1]
            require(rise > 0.25 and any(row['panel_after'] == 2 for row in inputs), '没有腾空及暂停冻结证据')
            result['jump_rise_m'] = rise
        if case == 'wall-walk':
            seed = seed_snapshot(candidate, scenario)
            displacement = math.hypot(final['player'][0] - seed['player'][0], final['player'][2] - seed['player'][2])
            driven = any(abs(row.get('move_x', 0)) > 0.5 and abs(row.get('move_y', 0)) > 0.5 for row in inputs)
            result['wall'] = {'driven_input_seen': driven, 'contacts': character['contacts'],
                              'seed_to_final_distance_m': displacement,
                              'blocking_proved': False,
                              'scope': '输入、接触和端点位移仅作观测；无持续路径及独立终点几何，不能证明完整撞墙阻挡'}
        if case == 'wall-contact':
            seed = seed_snapshot(candidate, scenario)
            displacement = math.hypot(final['player'][0] - seed['player'][0], final['player'][2] - seed['player'][2])
            reference_name = plan.get('geometry_references', {}).get(case)
            require(reference_name, '静态接触场缺离线终点几何引用')
            reference = evidence.json(reference_name)
            require(reference['snapshot_sha256'] == final['sha256'] and reference['physical_device'] is False,
                    '离线几何引用不是本场快照或误标为真机执行')
            require(reference['final_clear'] and reference['ahead_hit'] and reference['ahead_converged'] and
                    0 < reference['ahead_distance_m'] <= 0.2, '离线终点清空／前方静态扫掠证明不完整')
            require(math.dist(reference['reference']['final'], final['player'][:3]) <= 0.000002,
                    '离线引用查询的位置不是Native最终脚点')
            frozen = evidence.json('../performance-supply/provenance.json')
            sources = reference['sources']
            required_sources = ('src/game.cpp', 'src/game.hpp', 'src/world_geometry.cpp',
                                'src/world_geometry.hpp', 'src/character_geometry.hpp',
                                'src/model_geometry.cpp', 'src/model_geometry.hpp', 'src/facility_pose.hpp')
            require(all(sources.get(name) == frozen['inputs'][name] for name in required_sources),
                    '离线引用的几何源码与冻结Native源码不符')
            models = [name for name in sources if name.startswith('assets/models/')]
            require(len(models) >= 10 and all(sources[name] == frozen['inputs'][name] for name in models),
                    '离线引用的模型及侧车与冻结资源不符')
            require(0.05 < displacement < 9.4 and character['fallbacks'] == 0, '静态接触缺实际有限位移或使用安全调位')
            axis = [list(map(int, line.split())) for line in actions['events'].splitlines()]
            north_value, north_ms = 0, 0
            for event_type, code, value, delay in axis:
                if event_type == 3 and code == 1:
                    north_value = value
                if north_value < -20000:
                    north_ms += delay
            require(north_ms >= 2500, '没有持续向北的实际左纵轴输入')
            result['wall'] = {'dynamic_contacts': character['contacts'], 'displacement_m': displacement,
                              'north_input_duration_ms': north_ms,
                              'static_endpoint_reference': reference, 'endpoint_clear': True,
                              'static_obstacle_ahead': True, 'continuous_path_independently_recorded': False,
                              'scope': '实际Native输入／位移与离线同源终点引用分别记录；动态接触0不否定静态阻挡'}
        if case in ('right-positive', 'right-negative'):
            seed = seed_snapshot(candidate, scenario)
            delta = final['player'][5] - seed['player'][5]
            yaw_delta = final['player'][4] - seed['player'][4]
            sign = 1 if case == 'right-positive' else -1
            axis = [list(map(int, line.split())) for line in actions['events'].splitlines()]
            require(any(row[0] == 3 and row[1] == 4 and row[2] * sign > 0 for row in axis), '没有真实右纵轴输入')
            require(any(row[0] == 3 and row[1] == 3 and row[2] * sign > 0 for row in axis), '没有真实右横轴输入')
            require(delta * sign < -0.01 and yaw_delta * sign < -0.2, '右横／纵轴没有按约定反向')
            result['right_pitch_delta'] = delta
            result['right_yaw_delta'] = yaw_delta
        if case == 'ending-menu':
            require(any(row['panel_after'] == 8 for row in inputs) and final['ending'] == [1], '没有实际结尾面板／已见事实')
            seed = seed_snapshot(candidate, scenario)
            expected = {item: seed['inventory'][item] - amount for item, amount in
                        zip(ITEMS, (0, 6, 0, 2, 3))}
            require(seed['ending'] == [0] and final['inventory'] == expected and
                    feedback['repair_started'] == feedback['ending'] == 1, '结尾首次修复／回应或重复阅读扣料错误')
            result['ending_menu'] = {'panel_seen': True, 'ending_seen': True, 'ending_events': feedback['ending'],
                                     'one_repair': True, 'one_ending': True, 'final_inventory': final['inventory']}
    result['p06_reference_percentiles_met'] = metrics['p95_ms'] <= 35 and metrics['p99_ms'] <= 50
    result['long_frame_above_50ms'] = metrics['max_ms'] > 50
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evidence', type=Path, default=DEFAULT_EVIDENCE)
    parser.add_argument('--batch', default='run-20270101-0038-')
    parser.add_argument('--cases', nargs='+', choices=KNOWN_CASES)
    parser.add_argument('--output', type=Path, help='可选JSON结果路径；默认只写stdout')
    args = parser.parse_args()
    require(re.fullmatch('[a-z0-9-]+', args.batch), 'batch不合法')
    batch = args.batch.rstrip('-') + '-'
    evidence = Evidence(args.evidence.resolve())
    candidate = evidence.json('device-candidate.json')
    require(candidate['app'] == APP and candidate['source_sha256'] == SOURCE_SHA and
            candidate['elf_sha256'] == ELF_SHA and candidate['original_payload_unchanged'] and candidate['checksums_verified'],
            '候选身份／原资源保护不符')
    transfer = evidence.json('transfer-bundle.json')
    require(transfer['sha256'] == candidate['bundle_sha256'] and transfer['destination'] == PREFIX + '-bundle.gzl',
            '上传的包不是本批候选')
    install = evidence.json('install-validation.json')
    require(install['exit_code'] == 0 and 'installed ' + APP + ' 0.1.0' in install['stdout'], '缺正常CLI安装0')
    initial = evidence.json('initial-readonly.json')
    require(initial['exit_code'] == 0 and not initial.get('stdout_truncated', False), '初始只读记录失败')
    boot = initial['stdout'].splitlines()[0]
    expected = normal_hashes(initial['stdout'])
    originals = {key: snapshot(evidence.read(name), name) for key, name in
                 (('save', 'normal-current.save'), ('previous', 'normal-previous.save'))}
    require({key: value['sha256'] for key, value in originals.items()} == expected, '正式两档保全与基线不同')
    latest = evidence.json('device-baseline-latest.json')
    require(latest['stdout'].splitlines()[0] == boot and normal_hashes(latest['stdout']) == expected,
            '最新正式两档／boot与基线不同')
    calls = {}
    for line in evidence.read('collision-device-calls.jsonl').decode().splitlines():
        row = json.loads(line)
        calls.setdefault(row['label'], []).append(row)
        if row['label'] == 'baseline' and row['exit_code'] == 0:
            require(row['stdout'].splitlines()[0] == boot and normal_hashes(row['stdout']) == expected,
                    '某场前后的正式档／boot变化')
    planned = list(MAIN_CASES)
    plan = {}
    if (evidence.root / 'matrix-plan.json').exists():
        plan = evidence.json('matrix-plan.json')
        require(plan['source_elf'] == ELF_SHA and plan['batch'] == batch, '矩阵计划不是本候选／batch')
        planned = [case for group in plan['groups'].values() for case in group]
        require(len(planned) == len(set(planned)) == plan['expected_cases'] and set(planned) <= set(KNOWN_CASES),
                '矩阵计划重复、未知或计数不符')
    selected = args.cases or planned
    require(len(selected) == len(set(selected)), '分析场重复')
    labels = {}
    for case in set(selected) | set(planned):
        value = plan.get('selected_runs', {}).get(case, batch + case)
        label = value['label'] if isinstance(value, dict) else value
        require(isinstance(label, str) and re.fullmatch('[a-z0-9-]+', label) and label.endswith('-' + case),
                '所选运行label不合法：' + case)
        labels[case] = label
    results = {}
    for case in selected:
        try:
            results[case] = analyze_case(evidence, case, labels[case], candidate, boot, calls, labels, plan)
        except FileNotFoundError as error:
            results[case] = {'status': 'incomplete', 'error': str(error)}
        except (ValueError, KeyError, IndexError, TypeError) as error:
            results[case] = {'status': 'failed', 'error': str(error)}
    all_snapshots = {path.name: snapshot(evidence.read(path.name), path.name)
                     for path in sorted(evidence.root.glob('*.save'))}
    delivery = {'status': 'not_supplied'}
    if (evidence.root / 'final-audit.json').exists():
        try:
            delivery = audit_delivery(evidence, expected, boot)
        except (FileNotFoundError, ValueError, KeyError, IndexError, TypeError) as error:
            delivery = {'status': 'failed', 'error': str(error)}
    require(evidence.stable(), '分析期间采证文件变化，结果不属于冻结集合')
    passed = [case for case in selected if results[case]['status'] == 'passed']
    complete = set(selected) == set(planned) and len(passed) == len(planned)
    valid = [result for result in results.values() if result['status'] == 'passed']
    output = {'status': 'passed' if complete else 'passed_selection' if len(passed) == len(selected) else 'incomplete_or_failed',
              'batch': batch, 'boot_id': boot, 'app': APP, 'source_package_sha256': SOURCE_SHA, 'elf_sha256': ELF_SHA,
              'planned_cases': planned, 'selected_cases': selected, 'passed_cases': passed, 'all_planned_complete': complete,
              'selected_runs': labels, 'retired_runs': plan.get('retired_runs', []),
              'delivery_audit': delivery,
              'all_snapshot_files': all_snapshots,
              'checks': CHECKS, 'originals': originals, 'formal_saves_unchanged_at_latest_baseline': True,
              'cases': results, 'hwm_peak_kib': max((value['hwm_peak_kib'] for value in valid), default=None),
              'mem_available_min_kib': min((value['mem_available_min_kib'] for value in valid), default=None),
              'inputs': evidence.inputs, 'analyzer_sha256': sha(Path(__file__).read_bytes()),
              'physical_buttons_audio_confirmed': False,
              'scope': '真实Launcher设备文件的独立关系核算；诊断库存／虚拟输入不代表玩家完整操作或实体听感',
              'limitations': ['单项导航与候选构建未独立计时，长帧不能由聚合指标归因',
                              'wall-contact的终点几何引用为离线CPU检查，未独立逐帧重建连续路径',
                              '短场含截图／菜单／FN，不能与无截图长场合并成帧预算',
                              'G07及完整玩家体验没有由本分析自动批准']}
    text = json.dumps(output, ensure_ascii=False, indent=2) + '\n'
    if args.output:
        args.output.write_text(text)
    print(text, end='')
    return 0 if len(passed) == len(selected) and delivery['status'] != 'failed' else 1


if __name__ == '__main__':
    raise SystemExit(main())
