#!/usr/bin/env python3
"""用真实 wasm／官方输入验证切片菜单与反馈；诊断材料不是玩家成果。"""
import argparse
from datetime import datetime, timezone
import hashlib
import importlib.util
from http.server import ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread
import time

import test_web as test

SEEDS = test.ROOT / 'build/slice-web-seeds/seeds'


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


def envelope(body, generation=0):
    value = 14695981039346656037
    for byte in (f'1 1 {generation}\n' + body).encode():
        value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return f'ENERGY_ISLAND 1 1 {generation} {len(body.encode())} {value}\n{body}'


def diagnostic_seed(original, all_discovered=False):
    """保留真实快照的稳定节点ID，只配置合法未修苗圃的诊断起点。"""
    header, body = original.split('\n', 1)
    assert header.split()[:3] == ['ENERGY_ISLAND', '1', '1'], '种子只支持当前快照版本'
    lines = []
    for line in body.splitlines():
        fields = line.split()
        if fields[0] == 'player':
            # 同一源码工具从完整CPU世界选择安全检修站位，保留精确快照断言。
            generated = (SEEDS / 'garden.save').read_text()
            player = test.fields(generated)['player']
            line = ' '.join(['player', *player])
        elif fields[0] == 'inventory':
            line = 'inventory ' + ' '.join(f'{item} 100' for item in fields[1::2])
        elif fields[0] == 'place':
            discovered = int(all_discovered or fields[1] in ('landing_workshop', 'sun_garden'))
            line = f'place {fields[1]} {discovered} 0 0'
        elif fields[0] == 'boosts':
            line = 'boosts - - - -'
        elif fields[0] == 'node':
            line = f'node {fields[1]} 90'
        elif fields[0] == 'records':
            line = 'records 0'
        elif fields[0] == 'upgrades':
            line = 'upgrades 0 0'
        elif fields[0] == 'ending':
            line = 'ending 0'
        elif fields[0] == 'settings':
            line = 'settings 1 0'
        lines.append(line)
    return envelope('\n'.join(lines) + '\n')


def inventory(snapshot):
    values = test.fields(snapshot)['inventory']
    return {item: int(amount) for item, amount in zip(values[::2], values[1::2])}


def world_seconds(frame):
    return float(test.fields(test.snapshot(frame))['player'][9])


def observe_console(message, case):
    case['console'].append(message.text)
    try:
        event = json.loads(message.text)
    except ValueError:
        return
    if not isinstance(event, dict):
        return
    if event.get('event') in ('feedback', 'feedback_totals', 'input'):
        case['events'].append(event)
    elif 'target_fps' in event and 'frames' in event:
        case['final_reports'].append(event)


def tap_action(page, frame, action, case):
    # 隔离guest不拥有键盘映射，使用同一个官方connectFrame宿主查询键位。
    keys = (page.evaluate('(action) => window.host.keysFor(action)', action) if frame is not page
            else frame.evaluate('(action) => gizletInput.keysFor(action)', action))
    assert keys and isinstance(keys[0], str), ('官方输入没有键位', action, keys)
    case['official_keys'][action] = keys
    # 同一官方动作有多个键位时优先字母键，避免浏览器Backspace导航／焦点行为。
    key = next((key for key in keys if key.startswith('Key')), keys[0])
    case.setdefault('selected_keys', {})[action] = key
    before = len(case['events'])
    test.tap(page, key)
    events = [event for event in case['events'][before:] if event.get('event') == 'input']
    assert events, ('真实键盘没有输入事件', action, keys)
    return events[-1]


def repairs(case):
    return [event for event in case['events']
            if event.get('event') == 'feedback' and event.get('repair_started')]


def require_panel(event, before, after, label):
    assert event['active'] and event['panel_before'] == before and event['panel_after'] == after, (
        label, event)


def run_case(browser, base, hosted, case, output):
    context = browser.new_context(viewport={'width': 960, 'height': 900})
    page = context.new_page()
    page.on('console', lambda message: observe_console(message, case))
    page.on('pageerror', lambda error: case['pageerrors'].append(str(error)))
    frame = page
    try:
        page.goto(base + ('/host.html' if hosted else '/index.html?debug=1&audio=0&window=640x480'))
        if hosted:
            test.wait_js(page, 'window.hostReady')
            frame = next(frame for frame in page.frames if '/isolated/index.html?' in frame.url)
        test.ready(frame)
        seed = diagnostic_seed(test.snapshot(frame))
        seeded = test.fields(seed)
        assert inventory(seed) == dict.fromkeys(('wood', 'stone', 'crystal', 'brace', 'wire'), 100)
        assert seeded['place:sun_garden'] == ['1', '0', '0']
        assert all(value[1:] == ['0', '0'] for key, value in seeded.items() if key.startswith('place:'))
        assert seeded['records'] == ['0'] and seeded['ending'] == ['0']
        assert seeded['upgrades'] == ['0', '0'] and seeded['player'][10] == 'sun_garden'
        (output.parent / f'{case["name"]}-seed.save').write_text(seed)
        case['seed_sha256'] = digest(seed)
        case['seed_scope'] = '五种库存各100、只发现渡口／未修苗圃、无记录／升级／结尾；诊断材料不是采集成果'
        if hosted:
            page.evaluate('(seed)=>{window.saved={"island.save":seed};}', seed)
            target = '/isolated/index.html?debug=1&audio=0&window=640x480&slice=1'
            with page.expect_event('framenavigated', predicate=lambda current: target in current.url):
                page.evaluate('(url)=>{document.querySelector("iframe").src=url}', target)
            frame = next(frame for frame in page.frames if target in frame.url)
            test.ready(frame)
            assert frame.evaluate('(()=>{try{localStorage.getItem("x");return false}catch{return true}})()')
            page.mouse.click(850, 650)
        else:
            page.evaluate('(seed)=>{localStorage.clear();localStorage.setItem("island.save",seed);}', seed)
            page.reload()
            test.ready(frame)
            page.click('canvas')
        assert test.snapshot(frame) == seed, 'Launcher／宿主存档交接没有恢复诊断种子'
        case['seed_loaded_exactly'] = True
        require_panel(tap_action(page, frame, 'a', case), 1, 0, '标题继续')
        require_panel(tap_action(page, frame, 'a', case), 0, 4, 'A进入苗圃设施')
        before = test.snapshot(frame)
        require_panel(tap_action(page, frame, 'a', case), 4, 4, 'A确认修复后仍留设施面板')
        confirmed = test.snapshot(frame)
        assert int(test.fields(confirmed)['ENERGY_ISLAND'][2]) == int(test.fields(before)['ENERGY_ISLAND'][2]) + 1
        assert inventory(confirmed) == {'wood': 96, 'stone': 98, 'crystal': 100, 'brace': 99, 'wire': 99}
        assert test.fields(confirmed)['place:sun_garden'] == ['1', '1', '1']
        assert not repairs(case), '确认材料时提前播放了世界反馈'
        frozen = world_seconds(frame)
        page.wait_for_timeout(3300)
        assert world_seconds(frame) == frozen and test.snapshot(frame) == confirmed, '设施面板仍在推进世界'
        assert not repairs(case), '面板停留期间开始了修复反馈'
        case['facility_wait_ms'] = 3300
        case['confirmation_inventory'] = inventory(confirmed)
        case['confirmation_generation'] = int(test.fields(confirmed)['ENERGY_ISLAND'][2])
        case['confirmation_snapshot_sha256'] = digest(confirmed)
        case['panel_freezes_world_and_feedback'] = True
        require_panel(tap_action(page, frame, 'b', case), 4, 0, 'B关闭设施')
        assert len(repairs(case)) == 1 and repairs(case)[0]['repair_place'] == 2, '关闭后未恰好一次启动实际苗圃反馈'
        assert abs(repairs(case)[0]['repair_flash'] - 1.2) < 0.001, repairs(case)
        require_panel(tap_action(page, frame, 'start', case), 0, 2, '反馈中暂停')
        paused = test.snapshot(frame)
        page.wait_for_timeout(550)
        assert test.snapshot(frame) == paused, '暂停仍推进世界'
        require_panel(tap_action(page, frame, 'start', case), 2, 0, '暂停后恢复')
        page.wait_for_timeout(250)
        assert len(repairs(case)) == 1, '暂停恢复重播修复反馈'
        case['feedback_started_exactly_once_after_close'] = True
        case['pause_freezes_snapshot_and_does_not_replay'] = True
        require_panel(tap_action(page, frame, 'select', case), 0, 3, 'SELECT打开笔记')
        journal = test.snapshot(frame)
        require_panel(tap_action(page, frame, 'r1', case), 3, 3, 'R1切巡路笔记页')
        for _ in range(5):
            require_panel(tap_action(page, frame, 'down', case), 3, 3, '选择第5项砾页面')
        require_panel(tap_action(page, frame, 'a', case), 3, 13, 'A打开砾页面')
        reading = test.snapshot(frame)
        assert reading == journal, '进入砾页面改变世界快照'
        page.wait_for_timeout(550)
        assert test.snapshot(frame) == reading, '砾阅读期间推进世界'
        require_panel(tap_action(page, frame, 'down', case), 13, 13, '砾正文向下')
        require_panel(tap_action(page, frame, 'up', case), 13, 13, '砾正文向上')
        assert test.snapshot(frame) == reading, '正文滚动改变了世界快照'
        require_panel(tap_action(page, frame, 'b', case), 13, 3, 'B返回笔记')
        assert test.snapshot(frame) == reading, '返回笔记改变了世界快照'
        case['companion_reading_snapshot_sha256'] = digest(reading)
        case['companion_reading_and_scroll_keys_are_read_only'] = True
        case['scroll_limit'] = '只有渡口／苗圃已知，正文可能未超出视口；上下键消费和只读成立，不宣称像素实际滚动'
        require_panel(tap_action(page, frame, 'b', case), 3, 0, 'B关闭笔记')
        require_panel(tap_action(page, frame, 'start', case), 0, 2, '暂停菜单退出')
        require_panel(tap_action(page, frame, 'up', case), 2, 2, '选择保存并退出')
        tap_action(page, frame, 'a', case)
        test.wait_js(frame, 'globalThis.energyIslandRuntimeReady')
        page.wait_for_timeout(500)
        assert len(case['final_reports']) == 1 and case['final_reports'][0]['target_fps'] == 30, case['final_reports']
        final = test.snapshot(frame)
        assert test.saved(frame)['island.save'] == final, '菜单退出未提交最新完整状态'
        if hosted:
            deadline = time.monotonic() + 5
            while page.evaluate('window.saved["island.save"]') != final:
                assert time.monotonic() < deadline, '隔离宿主未收到最终完整状态'
                page.wait_for_timeout(50)
        totals = [event for event in case['events'] if event.get('event') == 'feedback_totals']
        assert len(totals) == 1 and totals[0]['repair_started'] == 1 and totals[0]['ending'] == 0, totals
        assert len(repairs(case)) == 1, '退出前重播了修复反馈'
        assert not case['pageerrors'], case['pageerrors']
        (output.parent / f'{case["name"]}-final.save').write_text(final)
        case.update(final_snapshot_sha256=digest(final), saved_equals_final=True,
                    feedback_totals=totals[0], status='passed')
    except BaseException as error:
        case['failure'] = str(error)
        try:
            page.screenshot(path=str(output.parent / f'{case["name"]}-failure.png'))
            (output.parent / f'{case["name"]}-failure.save').write_text(test.snapshot(frame))
        except BaseException as diagnostic_error:
            case['failure_capture_error'] = str(diagnostic_error)
        raise
    finally:
        context.close()


def scroll_case(browser, base, case, output):
    """独立全发现／全未修显示种子，只检验长正文滚动，不混用修复流程成果。"""
    context = browser.new_context(viewport={'width': 960, 'height': 900})
    page = context.new_page()
    page.on('console', lambda message: observe_console(message, case))
    page.on('pageerror', lambda error: case['pageerrors'].append(str(error)))
    try:
        page.goto(base + '/index.html?debug=1&audio=0&window=640x480')
        test.ready(page)
        seed = diagnostic_seed(test.snapshot(page), all_discovered=True)
        seeded = test.fields(seed)
        assert all(value == ['1', '0', '0'] for key, value in seeded.items() if key.startswith('place:'))
        assert seeded['records'] == ['0'] and seeded['ending'] == ['0']
        case['seed_sha256'] = digest(seed)
        case['seed_scope'] = '全部地点已发现但全部未修、无记录／升级／结尾；纯诊断显示事实，不代表玩家发现成果'
        (output.parent / f'{case["name"]}-seed.save').write_text(seed)
        page.evaluate('(seed)=>{localStorage.clear();localStorage.setItem("island.save",seed);}', seed)
        page.reload()
        test.ready(page)
        page.click('canvas')
        assert test.snapshot(page) == seed, '长正文显示种子未恢复'
        require_panel(tap_action(page, page, 'a', case), 1, 0, '纯显示种子继续')
        require_panel(tap_action(page, page, 'select', case), 0, 3, '纯显示种子打开笔记')
        reading = test.snapshot(page)
        require_panel(tap_action(page, page, 'r1', case), 3, 3, '纯显示种子切巡路笔记')
        for _ in range(5):
            require_panel(tap_action(page, page, 'down', case), 3, 3, '纯显示种子选择砾页')
        require_panel(tap_action(page, page, 'a', case), 3, 13, '纯显示种子打开砾长正文')
        assert test.snapshot(page) == reading, '纯显示阅读改变世界'
        box = page.locator('canvas').bounding_box()
        assert box, '缺少实际Canvas布局'
        # 只比较正文区，避开上方会变化的调试FPS文字；世界在阅读时冻结。
        clip = {'x': box['x'] + box['width'] * 46 / 640,
                'y': box['y'] + box['height'] * 124 / 480,
                'width': box['width'] * 548 / 640, 'height': box['height'] * 277 / 480}
        before = page.screenshot(clip=clip, path=str(output.parent / 'slice-scroll-before.png'))
        require_panel(tap_action(page, page, 'down', case), 13, 13, '长正文向下滚动')
        after = page.screenshot(clip=clip, path=str(output.parent / 'slice-scroll-down.png'))
        assert before != after, '真实长正文画面未随向下键变化'
        require_panel(tap_action(page, page, 'up', case), 13, 13, '长正文向上恢复')
        restored = page.screenshot(clip=clip, path=str(output.parent / 'slice-scroll-restored.png'))
        assert restored == before, '向上键未恢复同一正文画面'
        assert test.snapshot(page) == reading, '长正文滚动改变世界快照'
        require_panel(tap_action(page, page, 'b', case), 13, 3, '长正文返回笔记')
        assert test.snapshot(page) == reading, '长正文返回改变世界快照'
        case.update(reading_snapshot_sha256=digest(reading), visible_scroll_changed_body=True,
                    upward_scroll_restored_body=True, reading_and_scroll_are_read_only=True,
                    body_png_sha256={'before': hashlib.sha256(before).hexdigest(),
                                     'down': hashlib.sha256(after).hexdigest(),
                                     'restored': hashlib.sha256(restored).hexdigest()})
        require_panel(tap_action(page, page, 'b', case), 3, 0, '纯显示种子关闭笔记')
        require_panel(tap_action(page, page, 'start', case), 0, 2, '纯显示种子退出菜单')
        require_panel(tap_action(page, page, 'up', case), 2, 2, '纯显示种子保存退出')
        tap_action(page, page, 'a', case)
        page.wait_for_timeout(500)
        final = test.snapshot(page)
        assert test.saved(page)['island.save'] == final, '纯显示种子退出未保存最新State'
        totals = [event for event in case['events'] if event.get('event') == 'feedback_totals']
        assert len(case['final_reports']) == 1 and case['final_reports'][0]['target_fps'] == 30
        assert len(totals) == 1 and totals[0]['repair_started'] == 0 and totals[0]['ending'] == 0
        assert not repairs(case) and not case['pageerrors'], case
        (output.parent / f'{case["name"]}-final.save').write_text(final)
        case.update(final_snapshot_sha256=digest(final), saved_equals_final=True,
                    feedback_totals=totals[0], status='passed')
    except BaseException as error:
        case['failure'] = str(error)
        try:
            page.screenshot(path=str(output.parent / f'{case["name"]}-failure.png'))
            (output.parent / f'{case["name"]}-failure.save').write_text(test.snapshot(page))
        except BaseException as diagnostic_error:
            case['failure_capture_error'] = str(diagnostic_error)
        raise
    finally:
        context.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=test.ROOT / 'build/web-test/slice-results.json')
    args = parser.parse_args()
    spec = importlib.util.spec_from_file_location('slice_seed_tool',
                                                  Path(__file__).with_name('device-camera.py'))
    assert spec is not None and spec.loader is not None
    seed_tool = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(seed_tool)
    seed_tool.generate_seeds(SEEDS)
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    wasm = test.ROOT / 'dist/web/game.wasm'
    result = {'artifact': 'dist/web/game.wasm', 'wasm_sha256': hashlib.sha256(wasm.read_bytes()).hexdigest(),
              'script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              'recorded_utc': datetime.now(timezone.utc).isoformat(),
              'author_role': 'P07 Scene制作者执行Web工程检查，独立总验收另行进行',
              'scope': '真实wasm／官方guest键盘／合法未修诊断种子；不是玩家采集或G07／实体体验验收',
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
                    case = {'name': 'slice-hosted' if hosted else 'slice-standalone', 'cold_context': True,
                            'events': [], 'console': [], 'final_reports': [], 'pageerrors': [],
                            'official_keys': {}, 'status': 'failed'}
                    result['cases'].append(case)
                    run_case(browser, base, hosted, case, output)
                    print(case['name'], '真实菜单修复／延后一次反馈／砾笔记只读／菜单退出通过', flush=True)
                case = {'name': 'slice-companion-scroll', 'cold_context': True, 'events': [],
                        'console': [], 'final_reports': [], 'pageerrors': [],
                        'official_keys': {}, 'status': 'failed'}
                result['cases'].append(case)
                scroll_case(browser, base, case, output)
                print(case['name'], '独立显示种子／长正文像素滚动／只读／菜单退出通过', flush=True)
            finally:
                browser.close()
        assert hashlib.sha256(wasm.read_bytes()).hexdigest() == result['wasm_sha256'], '测试期间wasm变化'
        result['status'] = 'passed'
    except BaseException as error:
        result['failure'] = str(error)
        raise
    finally:
        server.shutdown()
        server.server_close()
        data = json.dumps(result, ensure_ascii=False, indent=2) + '\n'
        output.write_text(data)
        attempt = output.with_name(output.stem + '-attempt-' + datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S-%f') + '.json')
        attempt.write_text(data)
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()
