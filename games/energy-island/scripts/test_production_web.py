#!/usr/bin/env python3
"""真实Wasm与官方输入验证P08任务阅读、标记和保存；不替代实体体验。"""

import argparse
from datetime import datetime, timezone
import hashlib
from http.server import ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread
import time
from urllib.parse import quote, urlsplit

import test_web as test
from test_slice_web import envelope, observe_console, require_panel, tap_action, world_seconds


HOST = test.HOST.replace(
    "game.src='/isolated/index.html?debug=1&audio=0&window=640x480';",
    "game.src='/isolated/index.html?debug=1&audio=0&window=640x480&lang=' + "
    "encodeURIComponent(new URLSearchParams(location.search).get('lang') || 'zh-CN');",
)


class Handler(test.Handler):
    def do_GET(self):
        if urlsplit(self.path).path != '/host.html':
            return super().do_GET()
        data = HOST.encode()
        self.send_response(200)
        self.send_header('Content-Type', 'text/html')
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)


def digest(data):
    return hashlib.sha256(data.encode() if isinstance(data, str) else data).hexdigest()


def require_unchanged(frame, original, label):
    assert test.snapshot(frame) == original, label


def pinned_snapshot(original, destination):
    """只按旧存档契约构造预期标记变化，不修改游戏或浏览器中的任何事实。"""
    header, body = original.split('\n', 1)
    assert header.split()[:3] == ['ENERGY_ISLAND', '1', '1']
    lines = body.splitlines()
    player = lines[0].split()
    assert player[0] == 'player' and len(player) == 13
    player[-1] = '-' if player[-1] == destination else destination
    lines[0] = ' '.join(player)
    return envelope('\n'.join(lines) + '\n', int(header.split()[3]) + 1)


def body_clip(frame):
    box = frame.locator('canvas').bounding_box()
    assert box, '缺少真实Canvas布局'
    sx, sy = box['width'] / 640, box['height'] / 480
    return {'x': box['x'] + 42 * sx, 'y': box['y'] + 124 * sy,
            'width': 554 * sx, 'height': 276 * sy}


def run_case(browser, base, hosted, language, case, directory):
    context = browser.new_context(viewport={'width': 960, 'height': 900}, locale=language)
    page = context.new_page()
    page.on('console', lambda message: observe_console(message, case))
    page.on('pageerror', lambda error: case['pageerrors'].append(str(error)))
    frame = page
    try:
        target = ('/host.html?lang=' if hosted else
                  '/index.html?debug=1&audio=0&window=640x480&lang=') + quote(language)
        page.goto(base + target)
        if hosted:
            test.wait_js(page, 'window.hostReady')
            frame = next(current for current in page.frames if '/isolated/index.html?' in current.url)
        test.ready(frame)
        assert frame.evaluate('document.documentElement.lang') == (
            'en' if language.startswith('en') else 'zh-CN'), 'bootstrap未按实际lang选择语言'
        assert not test.saved(frame), '冷启动上下文意外带入其他存档'
        if hosted:
            assert frame.evaluate('(()=>{try{localStorage.getItem("x");return false}catch{return true}})()'), (
                '隔离guest意外拥有localStorage')
            page.mouse.click(850, 650)
        else:
            page.click('canvas')

        # App::init在无存档标题中默认选中“新游戏”，直接走实际确认动作。
        require_panel(tap_action(page, frame, 'a', case), 1, 0, '官方确认实际新游戏')
        assert world_seconds(frame) == 0, '开场介绍期间推进世界时间'
        page.screenshot(path=str(directory / f'{case["name"]}-intro.png'))
        require_panel(tap_action(page, frame, 'a', case), 12, 0, '关闭可回看的开场')
        require_panel(tap_action(page, frame, 'select', case), 0, 3, 'SELECT打开笔记')
        journal = test.snapshot(frame)
        for _ in range(4):
            require_panel(tap_action(page, frame, 'r1', case), 3, 3, '切换到第5页行程')
        require_panel(tap_action(page, frame, 'down', case), 3, 3, '选择苗圃任务')
        entered = tap_action(page, frame, 'a', case)
        require_panel(entered, 3, 14, '打开苗圃任务详情')
        assert entered['target_kind'] == 2 and entered['target_index'] == 2, entered
        require_unchanged(frame, journal, '任务翻页与打开改变了旧存档事实')
        reading = test.snapshot(frame)
        seconds = world_seconds(frame)
        page.wait_for_timeout(350)
        require_unchanged(frame, reading, '任务阅读期间改变完整快照')
        assert world_seconds(frame) == seconds, '任务阅读期间推进世界时间'

        clip = body_clip(frame)
        before = page.screenshot(path=str(directory / f'{case["name"]}-body-before.png'), clip=clip)
        require_panel(tap_action(page, frame, 'down', case), 14, 14, '任务正文向下滚动')
        down = page.screenshot(path=str(directory / f'{case["name"]}-body-down.png'), clip=clip)
        require_panel(tap_action(page, frame, 'up', case), 14, 14, '任务正文向上恢复')
        restored = page.screenshot(path=str(directory / f'{case["name"]}-body-restored.png'), clip=clip)
        assert down != before, '实际任务正文像素没有随Down变化'
        assert restored == before, '实际任务正文Up未恢复原始像素'
        require_unchanged(frame, reading, '任务正文滚动改变世界快照')
        case['body_png_sha256'] = {'before': digest(before), 'down': digest(down),
                                   'restored': digest(restored)}
        case['visible_scroll_changed_body'] = True
        case['upward_scroll_restored_body'] = True
        case['reading_and_scroll_are_read_only'] = True

        require_panel(tap_action(page, frame, 'a', case), 14, 14, '仅标记任务目的地')
        marked = test.snapshot(frame)
        assert marked == pinned_snapshot(reading, 'sun_garden'), '任务标记改变了标记与代数之外的事实'
        assert world_seconds(frame) == seconds, '任务标记期间推进世界时间'
        require_panel(tap_action(page, frame, 'b', case), 14, 3, '返回原任务列表')
        reopened = tap_action(page, frame, 'a', case)
        require_panel(reopened, 3, 14, '原位置重新打开同一任务')
        assert reopened['target_kind'] == 2 and reopened['target_index'] == 2, reopened
        require_unchanged(frame, marked, '任务返回或重新打开改变快照')
        require_panel(tap_action(page, frame, 'b', case), 14, 3, '返回行程')
        require_panel(tap_action(page, frame, 'select', case), 3, 0, 'SELECT回到世界')
        require_panel(tap_action(page, frame, 'start', case), 0, 2, '打开常规暂停菜单')
        require_panel(tap_action(page, frame, 'up', case), 2, 2, '选择保存并退出')
        require_panel(tap_action(page, frame, 'a', case), 2, 2, '常规菜单保存退出')
        deadline = time.monotonic() + 8
        while len(case['final_reports']) != 1:
            assert time.monotonic() < deadline, '常规退出没有唯一最终报告'
            page.wait_for_timeout(50)
        final = test.snapshot(frame)
        assert case['final_reports'][0]['target_fps'] == 30, case['final_reports']
        assert test.saved(frame)['island.save'] == final, '退出未提交最新完整存档'
        if hosted:
            deadline = time.monotonic() + 5
            while page.evaluate('window.saved["island.save"]') != final:
                assert time.monotonic() < deadline, '官方隔离宿主未接收最终完整存档'
                page.wait_for_timeout(50)
        assert test.fields(final)['player'][-1] == 'sun_garden', '常规退出丢失任务目的地'
        assert not case['pageerrors'], case['pageerrors']
        (directory / f'{case["name"]}-reading.save').write_text(reading)
        (directory / f'{case["name"]}-marked.save').write_text(marked)
        (directory / f'{case["name"]}-final.save').write_text(final)
        case.update(reading_snapshot_sha256=digest(reading), marked_snapshot_sha256=digest(marked),
                    final_snapshot_sha256=digest(final), saved_equals_final=True,
                    task_marker_only_changes_existing_destination_and_generation=True,
                    reopen_preserves_selected_task=True, status='passed')
    except BaseException as error:
        case['failure'] = str(error)
        try:
            page.screenshot(path=str(directory / f'{case["name"]}-failure.png'))
            (directory / f'{case["name"]}-failure.save').write_text(test.snapshot(frame))
        except BaseException as capture_error:
            case['failure_capture_error'] = str(capture_error)
        raise
    finally:
        context.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=test.ROOT / 'build/p08-web/results.json')
    args = parser.parse_args()
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    recorded = datetime.now(timezone.utc)
    directory = output.parent / recorded.strftime('run-%Y%m%d-%H%M%S-%f')
    directory.mkdir()
    paths = [test.ROOT / 'dist/web' / name for name in
             ('game.wasm', 'game.js', 'index.html', 'bootstrap.js', 'style.css')]
    paths += [Path(__file__), Path(test.__file__), Path(__file__).with_name('test_slice_web.py')]
    inputs = {str(path.relative_to(test.ROOT)): digest(path.read_bytes()) for path in paths}
    result = {'recorded_utc': recorded.isoformat(), 'status': 'failed',
              'scope': '真实Wasm、官方guest输入、冷启动新游戏、任务阅读与菜单退出；不含实体手感或掌机',
              'language_source': '实际bootstrap.js支持的lang查询参数',
              'wasm_sha256': inputs['dist/web/game.wasm'], 'input_sha256': inputs,
              'evidence_directory': str(directory), 'cases': []}
    server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with test.sync_playwright() as playwright:
            browser = playwright.chromium.launch(headless=True, executable_path=str(test.BROWSER),
                                                args=['--no-sandbox', '--enable-unsafe-swiftshader'])
            try:
                base = f'http://127.0.0.1:{server.server_port}'
                for language in ('zh-CN', 'en-US'):
                    for hosted in (False, True):
                        case = {'name': f'production-{language}-' + ('hosted' if hosted else 'standalone'),
                                'language': language, 'hosted': hosted, 'cold_context': True,
                                'events': [], 'console': [], 'final_reports': [], 'pageerrors': [],
                                'official_keys': {}, 'status': 'failed'}
                        result['cases'].append(case)
                        run_case(browser, base, hosted, language, case, directory)
                        print(case['name'], '真实任务滚动／只读／标记／返回／保存退出通过', flush=True)
            finally:
                browser.close()
        assert all(digest((test.ROOT / name).read_bytes()) == value for name, value in inputs.items()), (
            '验收期间Web交付物或脚本发生变化')
        result['status'] = 'passed'
    except BaseException as error:
        result['failure'] = str(error)
        raise
    finally:
        server.shutdown()
        server.server_close()
        serialized = json.dumps(result, ensure_ascii=False, indent=2) + '\n'
        (directory / 'results.json').write_text(serialized)
        output.write_text(serialized)
    print('P08独立Web验收通过：2语言×普通页／隔离宿主共4场。')
    print(output)


if __name__ == '__main__':
    main()
