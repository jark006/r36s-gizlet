# P06 隔离宿主Web音频验证

2026-12-29以Bob新候选 `dist/web/game.wasm`完成可重复检查。受测wasm SHA256为`e8ba7ce48e902e36975e780e86e1bd3235b956a9e1953cc49b5562f8662f988a`；它已包含反向镜头、菜单退出与Bob模型。旧`1dbb61c7…`基线曾通过相同检查，本次两场使用新候选从独立冷Context重新实测。脚本不负责构建、不修改CSP，也不能代替掌机听感或批准G06。

## 入口与原始记录

在`games/energy-island/`执行：

```sh
/home/jark006/.cache/energy-island-tools/venv/bin/python scripts/test_hosted_audio.py
```

[检查脚本](../../../games/energy-island/scripts/test_hosted_audio.py)复用`test_web.py`的Handler、ready、tap、snapshot、官方connectFrame宿主与Playwright。将该进程中的测试HOST初始URL由audio0改为audio1，再首次导航host.html；不先创建旧audio0 iframe，也不二次导航同iframe。结束关闭各Context、浏览器与本机HTTP服务，恢复测试模块中的HOST。

完整结果：[hosted-audio-baseline.json](../../../games/energy-island/packaging/hosted-audio-baseline.json)。实际脚本SHA256为`513ccc8b6998e6f53493ea0ac84126cd0a8dfe5071d80d0e73ce0d8d75b55852`，原临时探针SHA256为`2460ad933064b135ae2fb5d6ad19534b90e107bb6dd57c0e733d1402a5d242a8`；报告同时保存共享test_web.py、HOST文本、wasm与浏览器身份，运行结束再次核对wasm未变更。

## 两种独立冷启动

两场分别创建新的BrowserContext，初始宿主保存为空，未继承上一场的存档或页面激活。第一场全程没有鼠标手势，只向宿主按／抬两次KeyK，先进入新档Intro，再关闭Intro进入Game。第二场先真实点击子canvas，再点击宿主空白恢复宿主键盘焦点，随后同样通过宿主两次KeyK启动与关闭Intro；报告逐项记录实际手势。

两场实际iframe属性均为`sandbox="allow-scripts"`，响应CSP包含：

```text
sandbox allow-scripts; default-src 'self' data: blob:;
script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval';
style-src 'self' 'unsafe-inline'; connect-src 'self';
img-src 'self' data: blob:
```

没有allow-same-origin，直接访问localStorage均抛出SecurityError。两场首次KeyK后的Intro世界时间均为0，第二次KeyK关闭后世界时间转正，官方输入与宿主启动路径成立。音频上下文在手势前未创建；第二场canvas点击后也尚无音频上下文，不能把本结果描述成“canvas点击单独启动音频”。随后宿主KeyK启动时，真实miniaudio AudioContext与scriptNode出现并持续running。

## 真实音频输出

在已有miniaudio scriptNode上旁接FFT2048的Analyser，获取五次真实时间域Float32输出。没有创建测试振荡器，没有调用resume、改动PCM或替换游戏音频；观察结束只断开旁接的Analyser，原输出仍保留。每次断言2048样本有限、RMS大于0.00001、peak大于0.0001、上下文running，并验证currentTime持续增长。完整五样本均保存，没有只取最大值。

| 场景 | 五次RMS范围 | 五次peak范围 | AudioContext时间范围 |
| --- | --- | --- | --- |
| 纯宿主键盘 | 0.009148～0.012616 | 0.018845～0.035781 | 1.068118～1.996916秒 |
| canvas点击后宿主键盘 | 0.008758～0.012288 | 0.018845～0.035781 | 1.068118～1.985306秒 |

两场`status=passed`，均`pageerrors=[]`。Chromium实际版本141.0.7390.37；通过Browser.getBrowserCommandLine确认没有autoplay-policy覆盖参数。实际运行是headless，并带Playwright默认的mute-audio：这些采样证明游戏音频引擎在隔离宿主中输出真实非零信号，未验证设备扬声器、耳机或人的听感。

本轮新Web候选两种冷启动均通过，原始结果另归档至`p06/evidence/bob-audio-results.json`。模型／输入／菜单的独立检查见`validation-bob.md`；真机音频与整体G06仍待实际设备重验。之后产物改变时继续保存新的wasm／脚本身份与完整结果。
