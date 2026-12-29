#!/usr/bin/env python3
"""通过官方Web输入验证反向镜头、四向朝向及菜单退出；不代表实体手柄。"""
import hashlib
from http.server import ThreadingHTTPServer
import json
import math
from threading import Thread

import test_web as test


def player(frame):
    return [float(value) for value in test.fields(test.snapshot(frame))['player'][:10]]


def gamepad(page, axes=None, buttons=()):
    # 标准Gamepad是浏览器接口；按钮／轴仍由官方guest/connectFrame解析。
    page.evaluate('''({axes, buttons}) => {
        globalThis.controlProbe.axes = axes;
        globalThis.controlProbe.buttons = Array.from({length: 17}, (_, index) => ({
            pressed: buttons.includes(index), touched: buttons.includes(index),
            value: buttons.includes(index) ? 1 : 0
        }));
        globalThis.controlProbe.timestamp = performance.now();
    }''', {'axes': axes or [0, 0, 0, 0], 'buttons': list(buttons)})


def console_report(message, reports):
    try:
        value = json.loads(message.text)
    except ValueError:
        return
    if isinstance(value, dict) and 'target_fps' in value and 'frames' in value:
        reports.append(value)


def controls_case(browser, base, hosted):
    context = browser.new_context(viewport={'width': 960, 'height': 900})
    page = context.new_page()
    reports, errors = [], []
    page.on('console', lambda message: console_report(message, reports))
    page.on('pageerror', lambda error: errors.append(str(error)))
    try:
        page.add_init_script('''
            globalThis.controlProbe = {id: 'Energy Island standard Gamepad probe', index: 0,
                connected: false, mapping: 'standard', axes: [0, 0, 0, 0], timestamp: 1,
                buttons: Array.from({length: 17}, () => ({pressed: false, touched: false, value: 0}))};
            Object.defineProperty(navigator, 'getGamepads', {value: () => controlProbe.connected ? [controlProbe] : []});
        ''')
        page.goto(base + ('/host.html' if hosted else '/index.html?debug=1&audio=0&window=640x480'))
        if hosted:
            test.wait_js(page, 'window.hostReady')
            frame = next(frame for frame in page.frames if '/isolated/index.html?' in frame.url)
            test.ready(frame)
            page.mouse.click(850, 650)
        else:
            frame = page
            test.ready(frame)
            page.click('canvas')
        test.tap(page, 'KeyK')
        test.tap(page, 'KeyK')
        test.wait_js(frame, 'Number(Module.UTF8ToString(Module._energy_island_debug_snapshot())'
                     '.split("\\n")[1].split(" ")[10]) > 0')
        page.evaluate('controlProbe.connected = true')
        result = {'name': 'hosted' if hosted else 'standalone', 'look': [], 'movement': []}
        for axis, value, state_index in ((2, 1, 4), (2, -1, 4), (3, 1, 5), (3, -1, 5)):
            before = player(frame)
            axes = [0, 0, 0, 0]
            axes[axis] = value
            gamepad(page, axes)
            page.wait_for_timeout(350)
            gamepad(page)
            page.wait_for_timeout(150)
            after = player(frame)
            change = after[state_index] - before[state_index]
            assert change * value < -0.01, ('右轴没有反向', axis, value, before, after)
            result['look'].append({'axis': axis, 'input': value, 'change': change})
        for axes in ([1, 0, 0, 0], [-1, 0, 0, 0], [0, 1, 0, 0], [0, -1, 0, 0]):
            before = player(frame)
            gamepad(page, axes)
            page.wait_for_timeout(250)
            gamepad(page)
            page.wait_for_timeout(150)
            after = player(frame)
            dx, dz = after[0] - before[0], after[2] - before[2]
            assert math.hypot(dx, dz) > 0.1, ('左轴未移动', axes, before, after)
            expected = math.atan2(dx, -dz)
            error = abs(math.remainder(after[3] - expected, 2 * math.pi))
            assert error < 0.03, ('人物朝向与实际位移不一致', axes, expected, after[3])
            result['movement'].append({'axes': axes[:2], 'dx': dx, 'dz': dz, 'facing_error': error})
        gamepad(page, buttons=(8, 9))
        page.wait_for_timeout(300)
        gamepad(page)
        page.wait_for_timeout(150)
        frozen = player(frame)[9]
        page.wait_for_timeout(250)
        assert not reports and player(frame)[9] == frozen, 'START＋SELECT触发退出或未正常暂停'
        page.evaluate('controlProbe.connected = false')
        test.tap(page, 'KeyP')
        page.wait_for_timeout(200)
        assert player(frame)[9] > frozen and not reports, '组合键后无法继续游戏'
        result['combination_does_not_quit'] = True
        test.tap(page, 'KeyP')
        test.tap(page, 'ArrowUp')  # 从“继续”绕回最后一项“保存并退出”。
        test.tap(page, 'KeyK')
        test.wait_js(frame, 'globalThis.energyIslandRuntimeReady')
        page.wait_for_timeout(500)
        assert len(reports) == 1 and reports[0]['target_fps'] == 30, ('菜单退出没有最终报告', reports)
        final = test.snapshot(frame)
        assert test.saved(frame)['island.save'] == final, '菜单退出未提交最新完整状态'
        if hosted:
            test.wait_js(page, 'Object.values(window.saved).some(value=>value.startsWith("ENERGY_ISLAND"))')
            assert page.evaluate('window.saved["island.save"]') == final, '宿主未接收最终存档'
        assert not errors, errors
        result.update(menu_exit_report=reports[0], final_sha256=hashlib.sha256(final.encode()).hexdigest(),
                      saved_equals_final=True, pageerrors=errors)
        return result
    finally:
        context.close()


def title_case(browser, base):
    context = browser.new_context()
    page = context.new_page()
    reports, errors = [], []
    page.on('console', lambda message: console_report(message, reports))
    page.on('pageerror', lambda error: errors.append(str(error)))
    try:
        page.goto(base + '/index.html?debug=1&audio=0&window=640x480')
        test.ready(page)
        page.click('canvas')
        test.tap(page, 'ArrowDown')
        test.tap(page, 'ArrowDown')
        test.tap(page, 'KeyK')
        page.wait_for_timeout(300)
        assert len(reports) == 1 and not test.saved(page) and not errors, (reports, errors)
        return {'name': 'title-menu-exit', 'report': reports[0], 'no_new_save': True, 'pageerrors': errors}
    finally:
        context.close()


def main():
    wasm = test.ROOT / 'dist/web/game.wasm'
    result = {'artifact': 'dist/web/game.wasm', 'wasm_sha256': hashlib.sha256(wasm.read_bytes()).hexdigest(),
              'script_sha256': hashlib.sha256(test.ROOT.joinpath('scripts/test_controls.py').read_bytes()).hexdigest(),
              'scope': '真实wasm及官方输入，标准Gamepad模拟；实体手感与掌机生命周期待测',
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
                    result['cases'].append(controls_case(browser, base, hosted))
                result['cases'].append(title_case(browser, base))
            finally:
                browser.close()
        assert hashlib.sha256(wasm.read_bytes()).hexdigest() == result['wasm_sha256'], '测试期间wasm发生变化'
        result['status'] = 'passed'
    except BaseException as error:
        result['failure'] = str(error)
        raise
    finally:
        server.shutdown()
        server.server_close()
        output = test.ROOT / 'build/web-test/controls-results.json'
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()
