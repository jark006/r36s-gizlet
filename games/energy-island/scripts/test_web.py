#!/usr/bin/env python3
"""在真实 wasm 上测试官方输入、同代保存、失焦与隔离宿主；不伪造物理真机。"""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
import hashlib
import mimetypes
import os
import time
from pathlib import Path
from threading import Thread
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent.parent
TOOLS = Path(os.environ.get('GIZLET_WEB_TOOLS', '/home/jark006/.cache/energy-island-tools'))
BROWSER = Path(os.environ.get('GIZLET_BROWSER', str(TOOLS/'browsers/chromium_headless_shell-1194/chrome-linux/headless_shell')))
INPUT = Path(os.environ.get('GIZLET_WEB_INPUT_DIR', str(TOOLS/'sdk-input-2.1.0')))
RESULTS = ROOT/'build/web-test'
HOST = '''<!doctype html><meta charset="utf-8"><title>能源岛隔离测试宿主</title>
<iframe id="game" width="640" height="480" sandbox="allow-scripts"></iframe>
<script type="module">
import {connectFrame} from '/sdk/input/1.js';
window.saved={};
const game=document.querySelector('iframe');
game.addEventListener('load',()=>{
 window.host?.stop();
 window.host=connectFrame(game,{storage:{load:()=>window.saved,save:(k,v)=>{if(v===null)delete window.saved[k];else window.saved[k]=v;}}});
 window.hostReady=true;
});
game.src='/isolated/index.html?debug=1&audio=0&window=640x480';
</script>'''


class Handler(SimpleHTTPRequestHandler):
    def do_GET(self):
        path=urlsplit(self.path).path
        if path=='/host.html':
            data=HOST.encode(); content_type='text/html'
        elif path=='/sdk/input/1.js':
            data=b'export * from "./2.1.0/index.js";'; content_type='text/javascript'
        elif path.startswith('/sdk/input/2.1.0/'):
            source=INPUT/Path(path).name
            if not source.is_file(): self.send_error(404); return
            data=source.read_bytes(); content_type='text/javascript'
        else:
            source=ROOT/'dist/web'/Path(path).name
            if not source.is_file(): self.send_error(404); return
            data=source.read_bytes(); content_type=mimetypes.guess_type(str(source))[0] or 'application/octet-stream'
        self.send_response(200)
        self.send_header('Content-Type',content_type)
        self.send_header('Access-Control-Allow-Origin','*')
        if path=='/isolated/index.html':
            self.send_header('Content-Security-Policy',"sandbox allow-scripts; default-src 'self' data: blob:; script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; connect-src 'self'; img-src 'self' data: blob:")
        self.end_headers(); self.wfile.write(data)

    def log_message(self,*args):
        pass


def wait_js(frame, expression, timeout=30000):
    # Playwright wait_for_function 的内部 eval 会被真实 CSP 拒绝；
    # 通过调试协议 evaluate 检查事实，不降低应用页面的 CSP。
    deadline=time.monotonic()+timeout/1000
    while time.monotonic()<deadline:
        if frame.evaluate('() => Boolean('+expression+')'):
            return
        time.sleep(0.05)
    raise AssertionError('等待状态超时: '+expression)


def snapshot(frame):
    return frame.evaluate('Module.UTF8ToString(Module._energy_island_debug_snapshot())')


def fields(text):
    result={}
    for line in text.splitlines():
        data=line.split()
        if data and data[0] == 'place':
            result['place:'+data[1]]=data[2:]
        elif data and data[0] not in ('node','place'):
            result[data[0]]=data[1:]
    return result


def tap(page,key):
    page.keyboard.down(key); page.wait_for_timeout(100)
    page.keyboard.up(key); page.wait_for_timeout(100)


def ready(frame):
    wait_js(frame, 'globalThis.energyIslandRuntimeReady && globalThis.Module && typeof Module._energy_island_debug_snapshot === "function" && Module.UTF8ToString(Module._energy_island_debug_snapshot()).startsWith("ENERGY_ISLAND")',timeout=60000)


def saved(frame):
    return frame.evaluate('Object.fromEntries(gizletInput.storage.keys().map(key=>[key,gizletInput.storage.getItem(key)]))')


def play(page,frame,label):
    ready(frame)
    new_game=not any(str(v).startswith('ENERGY_ISLAND') for v in saved(frame).values())
    tap(page,'KeyK')
    if new_game:
        # 新档先展示可跳过的Intro；恢复档只按一次A，避免误开设施。
        assert float(fields(snapshot(frame))['player'][9])==0, label+' 简介仍在推进'
        page.screenshot(path=str(RESULTS/f'{label}-intro-30.png'))
        tap(page,'KeyK')
    wait_js(frame, 'Number(Module.UTF8ToString(Module._energy_island_debug_snapshot()).split("\\n")[1].split(" ")[10]) > 0')
    original=fields(snapshot(frame))
    page.keyboard.down('KeyW');page.wait_for_timeout(600);page.keyboard.up('KeyW');page.wait_for_timeout(120)
    moved=fields(snapshot(frame))
    assert original['player'][:3]!=moved['player'][:3], label+' 官方移动未生效'
    tap(page,'KeyP')
    frozen=fields(snapshot(frame))['player'][9]
    page.wait_for_timeout(450)
    assert fields(snapshot(frame))['player'][9]==frozen, label+' 暂停仍在推进'
    # 暂停第二项显式保存，提交同一文本快照给官方storage。
    tap(page,'ArrowDown');tap(page,'KeyK')
    stored=saved(frame)
    assert any(str(v).startswith('ENERGY_ISLAND') for v in stored.values()), label+' 未提交官方存档'
    paused_snapshot=snapshot(frame)
    page.screenshot(path=str(RESULTS/f'{label}-pause.png'))
    tap(page,'KeyP')
    tap(page,'KeyO');page.screenshot(path=str(RESULTS/f'{label}-journal.png'));tap(page,'KeyJ')
    return stored,paused_snapshot


def require_protected(page, frame, original, get_original, label):
    ready(frame)
    # 一条真实、可恢复的供能请求事务会请求保存；受保护状态必须拒绝落盘。
    assert frame.evaluate('Module._energy_island_debug_command(6,0)') == 1
    page.wait_for_timeout(1400)
    assert get_original() == original, label+' 保存事务覆盖了原档'
    # 点击“新游戏”仍须先出现显式确认；未确认前继续保留原字符串。
    tap(page,'KeyK')
    page.wait_for_timeout(250)
    assert get_original() == original, label+' 未确认新游戏就覆盖原档'
    tap(page,'ArrowDown');tap(page,'KeyK')
    deadline=time.monotonic()+5
    while time.monotonic()<deadline:
        current=get_original()
        if current != original and isinstance(current,str) and current.startswith('ENERGY_ISLAND 1 1 '):
            tap(page,'KeyK')
            wait_js(frame, 'Number(Module.UTF8ToString(Module._energy_island_debug_snapshot()).split("\\n")[1].split(" ")[10]) > 0')
            return
        time.sleep(0.05)
    raise AssertionError(label+' 显式新档确认后仍未恢复保存')


def storage_protection(browser, page, child, base, valid_snapshot, results):
    # 宿主直接提供超限主档，仍走官方 connectFrame/guest.storage 的真实交接。
    oversized='X'*2_000_001
    page.evaluate('(text)=>{window.saved={"island.save":text};}',oversized)
    target='/isolated/index.html?debug=1&audio=0&window=640x480&fault=oversize'
    with page.expect_event('framenavigated',predicate=lambda frame:target in frame.url):
        page.evaluate('(url)=>{document.querySelector("iframe").src=url}',target)
    child=page.frames[1];ready(child);page.mouse.click(850,650)
    require_protected(page,child,oversized,lambda:page.evaluate('window.saved["island.save"]'),'宿主超限主档')
    results['checks'].append('官方隔离宿主超限主档拒绝保存，显式新档确认才解除')
    print(results['checks'][-1],flush=True)

    future='ENERGY_ISLAND 99 1 0 6 0\nfuture'
    # 有效旧备份不能掩盖未知超大/未来主档；使用宿主2MB限制以下的样本。
    medium='X'*(300*1024)
    large_future=future+'X'*(1200*1024)
    cases=[('oversize-main','island.save',oversized,None,None),
           ('oversize-backup','island.previous',oversized,None,None),
           ('future-main','island.save',future,None,None),
           ('medium-main-valid-backup','island.save',medium,None,valid_snapshot),
           ('large-future-valid-backup','island.save',large_future,None,valid_snapshot),
           ('future-main-valid-backup','island.save',future,None,valid_snapshot),
           ('medium-backup','island.previous',medium,None,None),
           ('read-error','island.save',valid_snapshot,'error',None),
           ('copy-race','island.save',valid_snapshot,'race',None)]
    for label,key,original,fault,backup in cases:
        context=browser.new_context(viewport={'width':960,'height':900})
        probe=context.new_page()
        case_errors=[]
        probe.on('pageerror',lambda error:case_errors.append(str(error)))
        if fault:
            probe.add_init_script(script='''(mode => {
                let input;
                Object.defineProperty(globalThis,'gizletInput',{configurable:true,
                    get(){return input},set(value){
                        input=value;
                        const get=value.storage.getItem.bind(value.storage);
                        let reads=0;
                        value.storage.getItem=key=>{
                            if(key==='island.save'){
                                if(mode==='error')throw new Error('test storage read failed');
                                ++reads;
                                if(reads===2)return get(key)+' ';
                            }
                            return get(key);
                        };
                    }});
            })(MODE)'''.replace('MODE',json.dumps(fault)))
        probe.goto(base+'/index.html?debug=1&audio=0&window=640x480');ready(probe)
        probe.evaluate('([key,text])=>{localStorage.clear();localStorage.setItem(key,text)}',[key,original])
        if backup is not None:
            probe.evaluate('(text)=>localStorage.setItem("island.previous",text)',backup)
        probe.reload();ready(probe);probe.click('canvas')
        # JS读取失败注入不影响原localStorage检查，不使用被注入的getItem。
        read_key='island.save' if key=='island.previous' else key
        read=lambda:probe.evaluate('(key)=>localStorage.getItem(key)',read_key)
        if key=='island.previous':
            assert probe.evaluate('localStorage.getItem("island.previous")')==original
            # 缺主档时也须保留超限备份；事务不能悄悄创建主档。
            assert probe.evaluate('Module._energy_island_debug_command(6,0)')==1
            probe.wait_for_timeout(1400)
            assert read() is None
            assert probe.evaluate('localStorage.getItem("island.previous")')==original
            tap(probe,'KeyK');probe.wait_for_timeout(250)
            assert read() is None
            tap(probe,'ArrowDown');tap(probe,'KeyK')
            wait_js(probe,'localStorage.getItem("island.save")?.startsWith("ENERGY_ISLAND 1 1 ")')
            tap(probe,'KeyK')
            wait_js(probe, 'Number(Module.UTF8ToString(Module._energy_island_debug_snapshot()).split("\\n")[1].split(" ")[10]) > 0')
        else:
            require_protected(probe,probe,original,read,label)
        results['checks'].append(label+' 原始存档保留/保存拒绝/显式新档解除')
        print(results['checks'][-1],flush=True)
        assert not case_errors,(label,case_errors)
        context.close()


def main():
    assert BROWSER.is_file(), '缺少 Chromium；设置 GIZLET_BROWSER'
    assert (INPUT/'index.js').is_file(), '缺少官方输入缓存；设置 GIZLET_WEB_INPUT_DIR'
    assert (ROOT/'dist/web/game.wasm').is_file(), '请先运行 scripts/dev.sh web'
    RESULTS.mkdir(parents=True,exist_ok=True)
    server=ThreadingHTTPServer(('127.0.0.1',0),Handler)
    Thread(target=server.serve_forever,daemon=True).start()
    base=f'http://127.0.0.1:{server.server_port}'
    results={'platform':'Chromium '+str(BROWSER),'artifact':'dist/web/game.wasm','wasm_sha256':hashlib.sha256((ROOT/'dist/web/game.wasm').read_bytes()).hexdigest(),'target_fps':30,'checks':[]}
    errors=[]
    try:
        with sync_playwright() as playwright:
            browser=playwright.chromium.launch(headless=True,executable_path=str(BROWSER),args=['--no-sandbox','--enable-unsafe-swiftshader'])
            page=browser.new_page(viewport={'width':960,'height':900})
            page.on('pageerror',lambda error:errors.append(str(error)))
            page.goto(base+'/index.html?debug=1&audio=0&window=640x480')
            ready(page);assert not errors,errors;page.click('canvas')
            solo_saves,solo_snapshot=play(page,page,'standalone')
            page.reload();ready(page)
            loaded=fields(snapshot(page));prior=fields(solo_snapshot)
            assert loaded['inventory']==prior['inventory']
            assert {k:v for k,v in loaded.items() if k.startswith('place:')}=={k:v for k,v in prior.items() if k.startswith('place:')}
            assert loaded['ENERGY_ISLAND'][2]==prior['ENERGY_ISLAND'][2], '普通页恢复代数不同'
            results['checks'].append('普通页真实输入/移动/暂停/笔记/保存/刷新恢复')
            print(results['checks'][-1],flush=True)
            page.goto(base+'/host.html');wait_js(page, 'window.hostReady')
            child=page.frames[1];ready(child)
            assert child.evaluate('(()=>{try{localStorage.getItem("x");return false}catch{return true}})()'), 'iframe没有隔离存储'
            page.mouse.click(850,650)
            host_saves,host_snapshot=play(page,child,'hosted')
            wait_js(page, 'Object.values(window.saved).some(value=>value.startsWith("ENERGY_ISLAND"))')
            with page.expect_event('framenavigated',predicate=lambda frame:'/isolated/index.html?debug=1&audio=0&window=640x480&reload=1' in frame.url):
                page.evaluate('document.querySelector("iframe").src="/isolated/index.html?debug=1&audio=0&window=640x480&reload=1"')
            child=page.frames[1];ready(child)
            assert fields(snapshot(child))['ENERGY_ISLAND'][2]==fields(host_snapshot)['ENERGY_ISLAND'][2], '隔离宿主恢复代数不同'
            tap(page,'KeyK');page.wait_for_timeout(200)
            page.evaluate('Object.defineProperty(document,"hidden",{value:true,configurable:true});document.dispatchEvent(new Event("visibilitychange"))')
            page.wait_for_timeout(150)
            inactive=fields(snapshot(child))['player'][9]
            page.wait_for_timeout(450)
            assert fields(snapshot(child))['player'][9]==inactive, '宿主隐藏未暂停模拟'
            page.evaluate('delete document.hidden;document.dispatchEvent(new Event("visibilitychange"))')
            page.mouse.click(850,650);page.wait_for_timeout(150)
            assert fields(snapshot(child))['player'][9]!=inactive, '宿主恢复未继续模拟'
            results['checks'].append('隔离宿主/CSP/官方输入/保存消息/iframe重建恢复/失焦恢复')
            print(results['checks'][-1],flush=True)
            storage_protection(browser,page,child,base,solo_snapshot,results)
            page.goto(base+'/index.html?debug=1&audio=1&window=640x480');ready(page)
            tap(page,'ArrowDown')
            wait_js(page, 'globalThis.miniaudio?.devices?.some(device=>device?.webaudio)',timeout=30000)
            tap(page,'KeyK')
            wait_js(page, 'globalThis.miniaudio.devices.some(device=>device?.webaudio?.state==="running")')
            results['checks'].append('Web 音频设备初始化与纯键盘手势解锁')
            results['errors']=errors
            assert not errors,errors
            browser.close()
    except BaseException as error:
        results['failure']=str(error)
        results['errors']=errors
        raise
    finally:
        server.shutdown()
        (RESULTS/'results-30.json').write_text(json.dumps(results,ensure_ascii=False,indent=2)+'\n')
    print(json.dumps(results,ensure_ascii=False))


if __name__=='__main__':
    main()
