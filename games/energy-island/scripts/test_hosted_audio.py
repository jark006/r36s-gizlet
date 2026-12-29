#!/usr/bin/env python3
"""测量隔离宿主真实Web音频输出；沿用现有产物，不构建、不改变CSP。"""
from datetime import UTC, datetime
import hashlib
from http.server import ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread

import test_web as test


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def audio_contexts(frame):
    return frame.evaluate('''() => (globalThis.miniaudio?.devices || [])
        .filter(device => device?.webaudio).map(device => ({
            state: device.webaudio.state,
            current_time: device.webaudio.currentTime,
            script_node: Boolean(device.scriptNode || device.scriptProcessorNode)
        }))''')


def measure_audio(page, frame):
    # 旁接已在播放的真实输出节点，不创建振荡器，不resume或改动播放状态。
    frame.evaluate('''() => {
        const device = miniaudio.devices.find(device => device?.webaudio?.state === 'running');
        const node = device.scriptNode || device.scriptProcessorNode;
        if (!node) throw new Error('缺少真实音频输出scriptNode');
        const analyser = device.webaudio.createAnalyser();
        analyser.fftSize = 2048;
        node.connect(analyser);
        globalThis.energyIslandHostedAudioProbe = {device, node, analyser};
    }''')
    samples = []
    try:
        page.wait_for_timeout(400)
        for _ in range(5):
            samples.append(frame.evaluate('''() => {
                const {device, analyser} = energyIslandHostedAudioProbe;
                const data = new Float32Array(analyser.fftSize);
                analyser.getFloatTimeDomainData(data);
                return {
                    state: device.webaudio.state,
                    current_time: device.webaudio.currentTime,
                    sample_count: data.length,
                    finite: data.every(Number.isFinite),
                    rms: Math.sqrt(data.reduce((sum, value) => sum + value * value, 0) / data.length),
                    peak: Math.max(...data.map(Math.abs))
                };
            }'''))
            page.wait_for_timeout(200)
        assert all(sample['state'] == 'running' and sample['finite'] for sample in samples), samples
        assert all(sample['rms'] > 0.00001 and sample['peak'] > 0.0001 for sample in samples), samples
        assert samples[-1]['current_time'] > samples[0]['current_time'] + 0.3, samples
        return samples
    finally:
        frame.evaluate('''() => {
            const {node, analyser} = energyIslandHostedAudioProbe;
            node.disconnect(analyser);
            delete globalThis.energyIslandHostedAudioProbe;
        }''')


def cold_case(browser, base, canvas_first):
    # 每场独立BrowserContext，不继承上一场激活或存档。
    context = browser.new_context(viewport={'width': 960, 'height': 900})
    result = {
        'name': 'canvas-then-host-keyboard' if canvas_first else 'host-keyboard-only',
        'cold_context': True,
        'gestures': [],
        'pageerrors': [],
    }
    page = context.new_page()
    page.on('pageerror', lambda error: result['pageerrors'].append(str(error)))
    isolated_headers = []
    page.on('response', lambda response: isolated_headers.append(response.all_headers())
            if '/isolated/index.html?' in response.url else None)
    try:
        page.goto(base + '/host.html')
        test.wait_js(page, 'window.hostReady')
        frame = next(frame for frame in page.frames if '/isolated/index.html?' in frame.url)
        test.ready(frame)
        result['child_url'] = frame.url
        result['sandbox'] = page.locator('iframe').get_attribute('sandbox')
        result['csp'] = isolated_headers[-1].get('content-security-policy', '')
        result['local_storage'] = frame.evaluate('''() => {
            try { localStorage.getItem('energy-island-isolation-probe'); return {denied: false}; }
            catch (error) { return {denied: true, error_name: error.name}; }
        }''')
        assert result['sandbox'] == 'allow-scripts', result
        assert result['csp'].startswith('sandbox allow-scripts;'), result
        assert 'allow-same-origin' not in result['csp'], result
        assert result['local_storage'] == {'denied': True, 'error_name': 'SecurityError'}, result
        assert 'audio=1' in frame.url and page.evaluate('Object.keys(window.saved).length') == 0
        result['before_gestures'] = audio_contexts(frame)
        if canvas_first:
            page.frame_locator('iframe').locator('canvas').click()
            result['gestures'].append('真实点击子画面canvas')
            result['after_canvas_click'] = audio_contexts(frame)
            page.mouse.click(850, 650)
            result['gestures'].append('真实点击宿主空白恢复宿主键盘焦点')
        test.tap(page, 'KeyK')
        result['gestures'].append('宿主KeyK按下/抬起：新档进入Intro')
        intro = test.fields(test.snapshot(frame))
        assert float(intro['player'][9]) == 0, '新档Intro没有冻结世界'
        result['intro_game_seconds'] = float(intro['player'][9])
        test.tap(page, 'KeyK')
        result['gestures'].append('宿主KeyK按下/抬起：关闭Intro进入Game')
        test.wait_js(frame, 'Number(Module.UTF8ToString(Module._energy_island_debug_snapshot())'
                     '.split("\\n")[1].split(" ")[10]) > 0')
        result['game_seconds'] = float(test.fields(test.snapshot(frame))['player'][9])
        test.wait_js(frame, 'globalThis.miniaudio?.devices?.some(device => '
                     'device?.webaudio?.state === "running" && (device.scriptNode || device.scriptProcessorNode))')
        result['running_contexts'] = audio_contexts(frame)
        result['audio_samples'] = measure_audio(page, frame)
        assert not result['pageerrors'], result['pageerrors']
        result['status'] = 'passed'
        return result
    except BaseException as error:
        result['status'] = 'failed'
        result['failure'] = str(error)
        return result
    finally:
        context.close()


def main():
    script = Path(__file__).resolve()
    wasm = test.ROOT / 'dist/web/game.wasm'
    output = test.ROOT / 'packaging/hosted-audio-baseline.json'
    result = {
        'recorded_utc': datetime.now(UTC).isoformat(),
        'scope': '当前已构建Web产物的隔离宿主音频检查；产物改变后重新构建复测',
        'artifact': 'dist/web/game.wasm',
        'wasm_sha256': digest(wasm),
        'script_sha256': digest(script),
        'shared_test_script_sha256': digest(test.ROOT / 'scripts/test_web.py'),
        'original_probe_sha256': digest(test.ROOT / 'build/probe_hosted_audio.py')
            if (test.ROOT / 'build/probe_hosted_audio.py').is_file() else None,
        'browser': str(test.BROWSER),
        'browser_args': ['--no-sandbox', '--enable-unsafe-swiftshader'],
        'autoplay_policy_override': False,
        'audio_observer': '现有miniaudio scriptNode旁接Analyser，FFT2048，五次真实时间域采样',
        'listening_verified': False,
        'cases': [],
        'status': 'failed',
    }
    # 首次导航直接进入audio1，不先加载audio0再让iframe二次导航。
    original_host = test.HOST
    test.HOST = original_host.replace('audio=0', 'audio=1')
    assert test.HOST != original_host and 'audio=0' not in test.HOST
    result['host_html_sha256'] = hashlib.sha256(test.HOST.encode()).hexdigest()
    server = ThreadingHTTPServer(('127.0.0.1', 0), test.Handler)
    Thread(target=server.serve_forever, daemon=True).start()
    try:
        with test.sync_playwright() as playwright:
            browser = playwright.chromium.launch(headless=True,
                                                 executable_path=str(test.BROWSER),
                                                 args=result['browser_args'])
            result['browser_version'] = browser.version
            try:
                diagnostic = browser.new_browser_cdp_session()
                command_line = diagnostic.send('Browser.getBrowserCommandLine')['arguments']
                result['browser_audio_flags'] = [argument for argument in command_line
                                                if any(word in argument for word in
                                                       ('audio', 'autoplay', 'headless'))]
                result['autoplay_policy_override'] = any('autoplay-policy=' in argument
                                                        for argument in command_line)
                assert not result['autoplay_policy_override'], result['browser_audio_flags']
                diagnostic.detach()
                base = f'http://127.0.0.1:{server.server_port}'
                for canvas_first in (False, True):
                    case = cold_case(browser, base, canvas_first)
                    result['cases'].append(case)
                    assert case['status'] == 'passed', case
                    print(case['name'], '隔离／Intro关闭／AudioContext运行／五次非零输出通过', flush=True)
            finally:
                browser.close()
        assert digest(wasm) == result['wasm_sha256'], '测试期间wasm已变更，不能混用候选'
        result['status'] = 'passed'
    except BaseException as error:
        result['failure'] = str(error)
        raise
    finally:
        server.shutdown()
        server.server_close()
        test.HOST = original_host
        output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()
