#!/usr/bin/env python3
"""在真实wasm和官方隔离guest中验证镜头；诊断种子与虚拟轴不替代实体体验。"""
import argparse
from datetime import datetime, timezone
import hashlib
import importlib.util
from http.server import ThreadingHTTPServer
import json
import math
from pathlib import Path
import struct
from threading import Thread

import test_web as test
from test_controls import gamepad
from test_slice_web import envelope, observe_console, require_panel, tap_action


SEEDS = test.ROOT / 'build/camera-web/seeds'
SAMPLES = ('core-default', 'core-close', 'core-side', 'core-crossing',
           'workshop-roof', 'workshop-crossing', 'shelter-diagonal', 'shelter-lookdown',
           'shelter-north', 'shelter-east', 'shelter-south', 'shelter-west')
SHORTENED = {'workshop-roof', 'workshop-crossing', 'shelter-diagonal',
             'shelter-lookdown', 'core-crossing'}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def interaction_seed(original):
    """从真实C++种子生成2.39米互动位置，保留float32规范文本和同代FNV。"""
    _, body = original.split('\n', 1)
    lines = body.splitlines()
    player = lines[0].split()
    assert player[0] == 'player' and float(player[1]) == 0
    value = struct.unpack('<f', struct.pack('<f', -42 + 2.39))[0]
    player[3] = format(value, '.9g')
    lines[0] = ' '.join(player)
    return envelope('\n'.join(lines) + '\n',
                    generation=int(test.fields(original)['ENERGY_ISLAND'][2]))


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def mul(a, factor):
    return tuple(x * factor for x in a)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def unit(a):
    length = math.sqrt(dot(a, a))
    assert length > 0, '镜头方向为零'
    return mul(a, 1 / length)


def point_distance_squared(point, triangle):
    """独立点到三角距离，检验实际Web眼点与工作坊表面的间隔。"""
    a, b, c = triangle
    ab, ac = sub(b, a), sub(c, a)
    normal = cross(ab, ac)
    normal_squared = dot(normal, normal)
    if normal_squared:
        offset = sub(point, a)
        projection = sub(point, mul(normal, dot(offset, normal) / normal_squared))
        delta = sub(projection, a)
        aa, bb, cc = dot(ab, ab), dot(ab, ac), dot(ac, ac)
        denominator = aa * cc - bb * bb
        if denominator:
            beta = (cc * dot(delta, ab) - bb * dot(delta, ac)) / denominator
            gamma = (aa * dot(delta, ac) - bb * dot(delta, ab)) / denominator
            if beta >= 0 and gamma >= 0 and beta + gamma <= 1:
                return dot(offset, normal) ** 2 / normal_squared
    nearest = math.inf
    for start, end in ((a, b), (b, c), (c, a)):
        edge = sub(end, start)
        squared = dot(edge, edge)
        along = max(0, min(1, dot(sub(point, start), edge) / squared)) if squared else 0
        delta = sub(point, add(start, mul(edge, along)))
        nearest = min(nearest, dot(delta, delta))
    return nearest


def workshop_triangles():
    source = test.ROOT / 'assets/models/workshop.eim'
    data = source.read_bytes()
    groups = struct.unpack_from('<I', data, 8)[0]
    offset = 12
    triangles = []
    # layout-v1旧渡口中心的实际接地高度；此处只作独立几何参照。
    ground = 2 + 1.1 * math.sin(-12 * 0.063) * math.cos(36 * 0.055)
    ground += 9 * math.exp(-((36 + 39) ** 2 / 280 + (-12) ** 2 / 3200))
    for _ in range(groups):
        name_size, vertex_count = struct.unpack_from('<II', data, offset)
        offset += 8 + name_size
        vertices = []
        for v in struct.iter_unpack('<9f', data[offset:offset + vertex_count * 36]):
            vertices.append((-8.7 - v[0], ground + v[1], 34.2 - v[2]))
        offset += vertex_count * 36
        triangles.extend(tuple(vertices[index:index + 3]) for index in range(0, len(vertices), 3))
    assert offset == len(data) and triangles
    return triangles, sha256(data), ground


def read_state(frame):
    value = frame.evaluate('''() => ({
        snapshot: Module.UTF8ToString(Module._energy_island_debug_snapshot()),
        camera: JSON.parse(Module.UTF8ToString(Module._energy_island_debug_camera()))
    })''')
    camera = value['camera']
    assert all(math.isfinite(x) for key in ('eye', 'target') for x in camera[key]), camera
    assert camera['queries'] > 0 and camera['nodes'] > 0, camera
    value['player'] = [float(x) for x in test.fields(value['snapshot'])['player'][:10]]
    return value


def view_identity(value):
    return {key: value['camera'][key] for key in ('eye', 'target', 'framed', 'blocked')}


def project(point, camera):
    view = unit(sub(camera['target'], camera['eye']))
    right = unit(cross(view, (0, 1, 0)))
    up = cross(right, view)
    delta = sub(point, camera['eye'])
    depth = dot(delta, view)
    assert depth > 0, ('目标在镜头后方', point, camera)
    focal = 240 / math.tan(math.radians(55) / 2)
    return (320 + dot(delta, right) / depth * focal, 240 - dot(delta, up) / depth * focal)


def check_core_default(value):
    player = value['player'][:3]
    core_ground = 2 + 9 * math.exp(-9 / 280)
    points = {'tower_light': (0, core_ground + 6.21, -40.93),
              'player_feet': add(player, (0, 0.05, 0)),
              'player_head': add(player, (0, 1.8, 0))}
    points.update({f'buffer_{index}': (x, core_ground + 2.92, z)
                   for index, (x, z) in enumerate(((1.8, -42), (0, -40.2),
                                                   (-1.8, -42), (0, -43.8)))})
    projections = {name: project(point, value['camera']) for name, point in points.items()}
    assert value['camera']['framed'], ('默认中枢没有构图偏移', value)
    for name, (x, y) in projections.items():
        assert 20 <= x <= 620 and 18 <= y <= 424, ('默认中枢目标仍出屏', name, x, y, value)
    return projections


def load_seed(page, frame, seed, case):
    assert frame.evaluate('(text) => Module.ccall("energy_island_debug_load", "number", '
                          '["string"], [text])', seed) == 0, '合法镜头种子被拒绝'
    restored = test.snapshot(frame)
    if restored != seed:
        expected_header = seed.splitlines()[0].split()
        actual_header = restored.splitlines()[0].split()
        assert expected_header[:4] == actual_header[:4], '支撑高度规范化改变了存档代数或版本'
        expected_fields = test.fields(seed)
        actual_fields = test.fields(restored)
        expected_player = expected_fields['player']
        actual_player = actual_fields['player']
        expected_player[1] = actual_player[1]
        expected_body = seed.split('\n', 1)[1]
        expected_lines = expected_body.splitlines()
        actual_lines = restored.splitlines()
        expected_lines[0] = ' '.join(['player', *expected_player])
        assert expected_lines == actual_lines[1:], 'debug_load除地形三角落脚高度外没有完整恢复种子'
        assert abs(float(actual_fields['player'][1]) - float(test.fields(seed)['player'][1])) <= 0.08, \
            '真实地形支撑高度偏离旧存档过大'
        case.setdefault('support_height_reconciliations', 0)
        case['support_height_reconciliations'] += 1
        seed = restored
    require_panel(tap_action(page, frame, 'a', case), 1, 0, '合法诊断种子标题继续')
    page.wait_for_timeout(250)
    return read_state(frame)


def sample_cases(page, frame, case, output, seeds, workshop, ground):
    for name in seeds:
        value = load_seed(page, frame, seeds[name], case)
        player = value['player']
        shoulder = add(player[:3], (0, 1.1, 0))
        distance = math.sqrt(dot(sub(value['camera']['eye'], shoulder),
                                 sub(value['camera']['eye'], shoulder)))
        assert distance <= 10.01, ('镜头超过合法总距离', name, distance)
        record = {'name': name, 'seed_sha256': sha256(seeds[name].encode()),
                  'camera': value['camera'], 'player': player,
                  'eye_to_shoulder_m': distance, 'requested_distance_m': player[6]}
        case['samples'].append(record)
        if name in SHORTENED:
            assert distance < player[6] - 0.02, ('真实穿透输入没有缩距', name, record)
            record['shortened'] = True
        if name.startswith('workshop'):
            clearance = math.sqrt(min(point_distance_squared(value['camera']['eye'], triangle)
                                      for triangle in workshop))
            assert clearance >= 0.249, ('Web眼点未保留工作坊球半径', name, clearance)
            record['workshop_surface_clearance_m'] = clearance
        elif name.startswith('shelter'):
            center = (-7.1, ground + 2.2, 39.5)
            half = (1.65, 0.08, 1.35)
            clearance = math.sqrt(sum(max(abs(x - middle) - extent, 0) ** 2
                                      for x, middle, extent in zip(value['camera']['eye'], center, half)))
            assert clearance >= 0.249, ('Web眼点未保留棚顶球半径', name, clearance)
            record['shelter_roof_clearance_m'] = clearance
        if name == 'core-default':
            record['projections'] = check_core_default(value)
        elif name == 'core-interaction':
            core_ground = 2 + 9 * math.exp(-9 / 280)
            record['tower_light_projection'] = project((0, core_ground + 6.21, -40.93), value['camera'])
            assert abs(player[2] + 42 - 2.39) < 0.00001, '互动种子没有保持2.39米位置'
            record['interaction_distance_m'] = player[2] + 42
        frame.locator('canvas').screenshot(path=str(output / f'{case["name"]}-{name}.png'))
        require_panel(tap_action(page, frame, 'start', case), 0, 2, '镜头样本暂停')
        paused = read_state(frame)
        page.wait_for_timeout(350)
        later = read_state(frame)
        assert later['snapshot'] == paused['snapshot'], ('纯绘制改写暂停快照', name)
        assert view_identity(later) == view_identity(paused), ('菜单期间镜头仍恢复', name)
        record['paused_render_read_only'] = True


def reload_saved(page, frame, hosted, saved_text):
    if hosted:
        test.wait_js(page, 'window.saved["island.save"]?.startsWith("ENERGY_ISLAND")')
        assert page.evaluate('window.saved["island.save"]') == saved_text, '宿主未收到当前代'
        target = '/isolated/index.html?debug=1&audio=0&window=640x480&camera_reload=1'
        with page.expect_event('framenavigated', predicate=lambda current: target in current.url):
            page.evaluate('(url) => {document.querySelector("iframe").src = url}', target)
        frame = next(current for current in page.frames if target in current.url)
    else:
        page.reload()
    test.ready(frame)
    assert test.snapshot(frame) == saved_text, '普通继续没有加载完整同代快照'
    if hosted:
        page.mouse.click(850, 650)
    else:
        page.click('canvas')
    return frame


def lifecycle_case(page, frame, hosted, case, output, seed):
    first = load_seed(page, frame, seed, case)
    page.evaluate('controlProbe.connected = true')
    case['axis_changes'] = []
    for axis, state_index in ((2, 4), (3, 5)):
        before = read_state(frame)
        axes = [0, 0, 0, 0]
        axes[axis] = 0.6
        gamepad(page, axes)
        page.wait_for_timeout(250)
        gamepad(page)
        page.wait_for_timeout(100)
        after = read_state(frame)
        change = math.remainder(after['player'][state_index] - before['player'][state_index],
                                2 * math.pi)
        assert change < -0.01, ('真实官方右轴没有反向', axis, change)
        assert view_identity(before) != view_identity(after), ('官方右轴没有改变实际镜头', axis)
        before_fields, after_fields = test.fields(before['snapshot']), test.fields(after['snapshot'])
        for key in ('inventory', 'upgrades', 'ending'):
            assert before_fields[key] == after_fields[key], ('单纯转镜头改变事务状态', key)
        assert before_fields['ENERGY_ISLAND'][2] == after_fields['ENERGY_ISLAND'][2], '转镜头改变事务代数'
        case['axis_changes'].append({'axis': axis, 'input': 0.6, 'state_change': change,
                                     'before': before['camera'], 'after': after['camera']})
    # 官方输入优先当前Gamepad；切回键盘前先断开虚拟设备，保持实际输入选择。
    page.evaluate('controlProbe.connected = false')
    require_panel(tap_action(page, frame, 'start', case), 0, 2, '右轴后暂停')
    paused = read_state(frame)
    page.evaluate('controlProbe.connected = true')
    gamepad(page, [0, 0, 0.8, 0.8])
    page.wait_for_timeout(450)
    assert test.snapshot(frame) == paused['snapshot'], '暂停期间右轴改变快照'
    assert view_identity(read_state(frame)) == view_identity(paused), '暂停期间镜头仍变化'
    gamepad(page)
    page.evaluate('controlProbe.connected = false')
    require_panel(tap_action(page, frame, 'start', case), 2, 0, '暂停继续')
    page.wait_for_timeout(150)
    assert read_state(frame)['player'][9] > paused['player'][9], 'Pause恢复没有推进世界'
    if hosted:
        page.evaluate('controlProbe.connected = true')
        page.evaluate('Object.defineProperty(document,"hidden",{value:true,configurable:true});'
                      'document.dispatchEvent(new Event("visibilitychange"))')
        page.wait_for_timeout(200)
        inactive = read_state(frame)
        gamepad(page, [0, 0, 0.8, 0.8])
        page.wait_for_timeout(450)
        assert test.snapshot(frame) == inactive['snapshot'], '官方guest inactive仍推进世界或右轴'
        assert view_identity(read_state(frame)) == view_identity(inactive), 'guest inactive仍恢复镜头'
        gamepad(page)
        page.evaluate('delete document.hidden;document.dispatchEvent(new Event("visibilitychange"))')
        page.mouse.click(850, 650)
        page.wait_for_timeout(250)
        assert read_state(frame)['player'][9] > inactive['player'][9], '官方guest active恢复失败'
        case['guest_inactive_freezes_camera_and_snapshot'] = True
        case['guest_inactive_scope'] = '官方宿主可见性事件模拟失焦，非掌机实体FN按键'
    page.evaluate('controlProbe.connected = false')
    load_seed(page, frame, seed, case)
    require_panel(tap_action(page, frame, 'start', case), 0, 2, '普通保存前暂停')
    require_panel(tap_action(page, frame, 'down', case), 2, 2, '选择显式保存')
    require_panel(tap_action(page, frame, 'a', case), 2, 2, '提交完整状态')
    saved_text = test.snapshot(frame)
    assert test.saved(frame)['island.save'] == saved_text, '官方storage没有完整当前代'
    frame = reload_saved(page, frame, hosted, saved_text)
    require_panel(tap_action(page, frame, 'a', case), 1, 0, '普通保存后标题继续')
    page.wait_for_timeout(250)
    restored = read_state(frame)
    case['continued_core_projections'] = check_core_default(restored)
    case['ordinary_continue_saved_sha256'] = sha256(saved_text.encode())
    frame.locator('canvas').screenshot(path=str(output / f'{case["name"]}-continued.png'))
    require_panel(tap_action(page, frame, 'start', case), 0, 2, '菜单退出前暂停')
    require_panel(tap_action(page, frame, 'up', case), 2, 2, '选择保存并退出')
    tap_action(page, frame, 'a', case)
    page.wait_for_timeout(400)
    final = test.snapshot(frame)
    assert test.saved(frame)['island.save'] == final, '菜单退出没有保存最终代'
    assert len(case['final_reports']) == 1, ('没有唯一正常菜单退出报告', case['final_reports'])
    case.update(paused_axes_read_only=True, ordinary_continue_exact=True,
                final_sha256=sha256(final.encode()), saved_equals_final=True,
                initial_core_camera=first['camera'])


def run_case(browser, base, hosted, case, output, seeds, workshop, ground):
    context = browser.new_context(viewport={'width': 960, 'height': 900})
    page = context.new_page()
    page.on('console', lambda message: observe_console(message, case))
    page.on('pageerror', lambda error: case['pageerrors'].append(str(error)))
    page.add_init_script('''
        globalThis.controlProbe = {id: '能源岛镜头标准Gamepad验证', index: 0,
            connected: false, mapping: 'standard', axes: [0,0,0,0], timestamp: 1,
            buttons: Array.from({length:17}, () => ({pressed:false,touched:false,value:0}))};
        Object.defineProperty(navigator,'getGamepads',{
            value:() => controlProbe.connected ? [controlProbe] : []});
    ''')
    frame = page
    try:
        page.goto(base + ('/host.html' if hosted else '/index.html?debug=1&audio=0&window=640x480'))
        if hosted:
            test.wait_js(page, 'window.hostReady')
            frame = next(current for current in page.frames if '/isolated/index.html?' in current.url)
        test.ready(frame)
        assert frame.evaluate('typeof Module._energy_island_debug_camera === "function"'), 'wasm缺少镜头调试导出'
        if hosted:
            assert page.locator('iframe').get_attribute('sandbox') == 'allow-scripts'
            assert frame.evaluate('(()=>{try{localStorage.getItem("x");return false}catch{return true}})()')
            page.mouse.click(850, 650)
            case['isolated_storage_and_official_guest'] = True
        else:
            page.click('canvas')
        sample_cases(page, frame, case, output, seeds, workshop, ground)
        lifecycle_case(page, frame, hosted, case, output, seeds['core-default'])
        assert not case['pageerrors'], case['pageerrors']
        case['status'] = 'passed'
    except BaseException as error:
        case['failure'] = str(error)
        try:
            page.screenshot(path=str(output / f'{case["name"]}-failure.png'))
            (output / f'{case["name"]}-failure.save').write_text(test.snapshot(frame))
        except BaseException as diagnostic_error:
            case['failure_capture_error'] = str(diagnostic_error)
        raise
    finally:
        context.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=test.ROOT / 'build/camera-web/results.json')
    parser.add_argument('--seeds', type=Path, default=SEEDS)
    args = parser.parse_args()
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    seed_generation = None
    if args.seeds == SEEDS:
        spec = importlib.util.spec_from_file_location('camera_seed_tool',
                                                      Path(__file__).with_name('device-camera.py'))
        assert spec is not None and spec.loader is not None
        seed_tool = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(seed_tool)
        seed_generation = seed_tool.generate_seeds(SEEDS)
    seeds = {name: (args.seeds / (name + '.save')).read_text() for name in SAMPLES}
    seeds['core-interaction'] = interaction_seed(seeds['core-close'])
    (output.parent / 'core-interaction-seed.save').write_text(seeds['core-interaction'])
    workshop, workshop_hash, ground = workshop_triangles()
    wasm = test.ROOT / 'dist/web/game.wasm'
    result = {'artifact': 'dist/web/game.wasm', 'wasm_sha256': sha256(wasm.read_bytes()),
              'script_sha256': sha256(Path(__file__).read_bytes()),
              'workshop_eim_sha256': workshop_hash,
              'recorded_utc': datetime.now(timezone.utc).isoformat(),
              'seed_generation': seed_generation,
              'scope': '真实wasm／官方guest／12合法镜头及2.39米互动诊断输入；不代表实体按键、FN或G07品质验收',
              'cases': [], 'status': 'failed'}
    server = ThreadingHTTPServer(('127.0.0.1', 0), test.Handler)
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with test.sync_playwright() as playwright:
            browser = playwright.chromium.launch(headless=True, executable_path=str(test.BROWSER),
                                                args=['--no-sandbox', '--enable-unsafe-swiftshader'])
            try:
                base = f'http://127.0.0.1:{server.server_port}'
                for hosted in (False, True):
                    case = {'name': 'camera-hosted' if hosted else 'camera-standalone',
                            'events': [], 'console': [], 'final_reports': [], 'pageerrors': [],
                            'official_keys': {}, 'samples': [], 'status': 'failed'}
                    result['cases'].append(case)
                    run_case(browser, base, hosted, case, output.parent, seeds, workshop, ground)
                    print(case['name'], '13镜头／真实右轴／暂停／普通继续与菜单退出通过', flush=True)
            finally:
                browser.close()
        assert sha256(wasm.read_bytes()) == result['wasm_sha256'], '测试期间wasm变化'
        result['status'] = 'passed'
    except BaseException as error:
        result['failure'] = str(error)
        raise
    finally:
        server.shutdown()
        server.server_close()
        text = json.dumps(result, ensure_ascii=False, indent=2) + '\n'
        output.write_text(text)
        attempt = output.with_name(output.stem + '-attempt-' +
                                  datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S-%f') + '.json')
        attempt.write_text(text)
    print(json.dumps({key: value for key, value in result.items() if key != 'cases'}, ensure_ascii=False))


if __name__ == '__main__':
    main()
