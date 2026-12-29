// 只处理页面布局与官方输入的接入；按键映射由 gizlet-input 负责。
import { guest } from 'gizlet-input';

const canvas = document.querySelector('#canvas');
const input = guest({target:canvas});
if (input.hosted) document.documentElement.classList.add('hosted');
const params = new URLSearchParams(location.search);
const language = params.get('lang') ?? navigator.language;
if (language.startsWith('en')) {
    document.documentElement.lang = 'en';
    document.querySelector('#loading').textContent = 'Preparing the island…';
    document.querySelector('#hint').innerHTML = 'D-pad: move · A: interact · B: sprint / back · X: hop<br>Y: safe return · START: pause · SELECT: journal';
}
// raylib 的 Web 音频默认只认点击；这里把键盘视作解锁手势，不解析或拦截按键。
document.addEventListener('keydown', () => {
    const audio = globalThis.miniaudio;
    if (audio?.devices?.some(device => device?.webaudio?.state === 'suspended')) audio.unlock();
}, true);
const buttons = [...document.querySelectorAll('[data-button]')];
for (const button of buttons) {
    const action = button.dataset.button;
    const label = document.createElement('kbd');
    label.textContent = input.keysFor(action).slice(0,2).map(key => key.replace(/^Key/, '').replace('Arrow', '')).join(' ');
    button.append(label);
    button.addEventListener('pointerdown', event => {
        if (event.button !== 0) return;
        event.preventDefault();
        canvas.focus({preventScroll:true});
        button.setPointerCapture(event.pointerId);
        input.press(`pointer-${event.pointerId}`, action);
        button.classList.add('pressed');
    });
    for (const type of ['pointerup', 'pointercancel', 'lostpointercapture']) {
        button.addEventListener(type, event => {
            input.release(`pointer-${event.pointerId}`);
            button.classList.remove('pressed');
        });
    }
    button.addEventListener('click', event => {
        if (event.detail !== 0) return;
        input.press(`activate-${action}`, action);
        setTimeout(() => input.release(`activate-${action}`), 100);
    });
}
function viewport() {
    const rect = canvas.getBoundingClientRect();
    const ratio = window.devicePixelRatio || 1;
    window.gizletViewport = {width:rect.width,height:rect.height,pixelRatio:ratio,
        pixelWidth:Math.max(1,Math.round(rect.width*ratio)),pixelHeight:Math.max(1,Math.round(rect.height*ratio)),
        aspectRatio:rect.width/rect.height};
    window.dispatchEvent(new CustomEvent('gizlet:resize',{detail:window.gizletViewport}));
}
new ResizeObserver(viewport).observe(canvas);
window.addEventListener('resize', viewport);
viewport();

// 隔离播放器把存档交接完成后才允许 C++ 启动。
await input.ready;
globalThis.energyIslandReady = true;
globalThis.Module = {
    canvas,
    print: text => console.log(text),
    printErr: text => console.error(text),
    preRun: [() => {
        // Emscripten preRun 中 ENV 是实际 C 环境，不读写 localStorage。
        const environment = {
            GIZLET_LANG:language,
            GIZLET_APP_DIR:'.',
            GIZLET_SAVE_DIR:'save',
            GIZLET_SDK_WINDOW:params.get('window') ?? `${window.gizletViewport.pixelWidth}x${window.gizletViewport.pixelHeight}`,
            GIZLET_SDK_DEBUG_STATE:params.has('debug') ? 'web-test' : '',
            GIZLET_SDK_AUTOPLAY:params.get('autoplay') ?? '0',
            GIZLET_SDK_FRAMES:params.get('frames') ?? '0',
            GIZLET_SDK_AUDIO:params.get('audio') ?? '1',
        };
        for (const [key,value] of Object.entries(environment)) ENV[key]=value;
    }],
    onRuntimeInitialized:() => {
        globalThis.energyIslandRuntimeReady = true;
        document.querySelector('#loading').hidden = true;
        if (!input.hosted) canvas.focus({preventScroll:true});
    },
    onAbort: reason => { document.querySelector('#loading').textContent = `${language.startsWith('en')?'Unable to start':'启动失败'}: ${reason}`; },
};
const script = document.createElement('script');
script.src = './game.js';
script.onerror = () => { document.querySelector('#loading').textContent = language.startsWith('en') ? 'Game files could not load.' : '游戏文件加载失败。'; };
document.body.append(script);
