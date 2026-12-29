# P07 粒子朝向候选 Web 复测

执行者：`web_validation` Agent，2026-12-30。本执行者同时承担 Scene 与捕获工具制作，本报告是制作后的工程复测；独立总验收另行完成。本次没有改动游戏生产源码、字体、资产或 Web 脚本，没有重新构建或操作设备，也没有提交／推送。

**新粒子候选的13项功能、3场控制、2场音频与3场切片检查全部通过。** 两包校验通过，固定官方提交检查0 error／0 warning。全部结果重新针对本候选执行，旧 `8689/e6` 的 [Web报告](web.md) 与 `evidence/web-*` 原样保留。G07仍未通过，实体体验与设备预算不由本报告批准。

## 冻结候选

| 产物 | SHA-256 |
| --- | --- |
| Web wasm | `bcc36fb36c0a9420b0afb0d9a9913df4c4994661e0ea9ad60eba6efb6886d8c8` |
| aarch64/lite 包 | `95c86b4b39526d57ec1de9d099a908832539f06df10efef736244e3d4a457573` |
| 包内 aarch64 ELF | `368953a76f828010e0548610a08fb11d91edfa5380ccc4eae1b56da9aa4d768e` |
| Web/full 包 | `9bedb40f96cfc53d9bd7169e978615406d8b43139ba50f3fbacbbfc2718eaf6f` |
| Scene | `eb4922b48b2028e887f554154cdacc5e212e3075dff2cd708347537b8f15838c` |
| 切片检查脚本 | `7050a04c23811aa28fdd235f40918c55c88537f013b0f0a803d42d936fba334a` |

开始前、各脚本结果与全部检查结束后的 wasm 相同；独立读取两包，包内 ELF／wasm与本地冻结构建产物逐字节一致。旧 `web-*` 证据和旧 `packaging/hosted-audio-baseline.json` 在本次前后逐项 SHA-256一致。完整身份、大小、结果及保留核对见 [particles-web-provenance.json](evidence/particles-web-provenance.json)。

## 实际执行

在游戏目录用 `/home/jark006/.cache/energy-island-tools/venv/bin/python` 顺序运行未修改的 `test_web.py`、`test_controls.py`、`test_hosted_audio.py` 和 `test_slice_web.py`。音频脚本仅在内存执行时替换固定报告路径为本轮 `particles-web-audio-results.json`；切片脚本使用 `--output build/web-test/particles/slice-results.json`，原脚本SHA保持 `7050…`。没有调用会重新构建的统一 Web 入口。

另运行 `python3 scripts/verify.py`，以及同源固定提交 `662b75076cebcbc89ce2a69692c6822e8fbb6a76` 的 `check-project.py .`。

| 检查 | 本候选实际结果与证据 |
| --- | --- |
| 功能／存档保护 | 13项通过，`errors=[]`：普通页输入／保存恢复、官方隔离宿主 CSP／输入／存储／失焦恢复、超限／未来档／有效备份／读异常／拷贝竞态及键盘音频解锁；[结果](evidence/particles-web-functional-results.json)、[日志](evidence/particles-web-functional.log) |
| 标准 Gamepad／菜单退出 | 普通页、隔离宿主均四向镜头反向、四向人物朝向、组合键不退出、菜单退出保存等于完整 State；独立标题退出不创建新档。3场通过，pageerror为空；[结果](evidence/particles-web-controls-results.json)、[日志](evidence/particles-web-controls.log) |
| 隔离宿主音频 | 2个独立冷 Context，真实 CSP／`allow-scripts`／localStorage拒绝，AudioContext running，每场五次2048样本有限且非零，pageerror为空，无自动播放策略覆盖；[结果](evidence/particles-web-audio-results.json)、[日志](evidence/particles-web-audio.log) |
| 切片真实菜单／长正文 | 3个独立冷 Context全部通过，详见下表；[结果](evidence/particles-web-slice-results.json)、[日志](evidence/particles-web-slice.log) |
| 包／官方检查 | 两目标 `verify.py` 通过；官方0 error／0 warning；[包日志](evidence/particles-web-package-check.log)、[官方日志](evidence/particles-web-official-check.log) |

## 切片三场

| 场次 | 诊断起点与可观察结果 |
| --- | --- |
| `slice-standalone` | 五种库存各100，仅渡口／未修苗圃已发现、苗圃安全点，无记录／升级／结尾。种子加载逐字节相同；真实 A 进入设施与确认，库存96／98／100／99／99，只增加一代。留面板3300ms世界／快照冻结，无修复开始；B关闭后恰好一次地点2／1.2秒反馈，暂停550ms／恢复不重播。砾页键盘／阅读／返回只读，最后菜单退出保存等于最终 State。修复／结尾总数1／0 |
| `slice-hosted` | 同一未修种子与独立隔离 CSP／存储，通过官方宿主键盘执行同流程；guest保存和宿主实际收到的文本均等于最终 State。修复／结尾总数1／0 |
| `slice-companion-scroll` | 独立全发现／全未修／无记录或结尾的纯显示种子。真实砾长正文区域Down后PNG变化，Up后逐字节恢复；世界快照在阅读、滚动、返回前后相同。菜单退出保存等于最终 State，修复／结尾总数0／0 |

两流程种子均为 `cbc6659d2ff69f1467295e7aa701904e1eb4372da9cf5f95f5a913a311b8b3a2`；第三显示种子为 `10675f5969b700299bdaeed10bcbd0647b02ba432f0287cd59dd6132907c5d93`。原始种子与最后保存分别归档为 `evidence/particles-web-slice-*-seed.save`／`*-final.save`。这些库存和发现事实是合法诊断配置，不是玩家采集或探索成果，三场没有合并为通关路线。

实际正文图：[滚动前](evidence/particles-web-slice-scroll-before.png)、[向下后](evidence/particles-web-slice-scroll-down.png)、[向上恢复](evidence/particles-web-slice-scroll-restored.png)。本轮没有修改此前修正过的官方宿主键位查询或反馈行解析，也没有新增失败场。

## 边界与捕获工具

本轮 Web 检查证明新粒子代码没有破坏输入、菜单、反馈时序、只读笔记、存档与音频输出；它没有逐方向检验粒子 GPU 可见性。粒子四向真实渲染、三视口与设备30 FPS预算由主 Agent／设备 Agent 的对应证据确认，不能用这些浏览器短场帧数代替。

Web复测结束后，捕获工具另追加4项 `repair-view-late-*`，flash=.5；原flash=.9四向保留。工具 SHA-256为 `a3c282efde555cad3bec8f4f6e59ad787e480f8350176f63389fc75f063090b2`，总56情境、P07开关24情境。该工具不进入生产ELF，Game／Scene／字体／wasm未变化；制作者轻量 `-Werror` 语法与差异检查通过，主 Agent负责重新捕获。

早期yaw=0仍可能被采光器模型的真实深度遮挡，和首稿固定XY平面的背面剔除不同；原XZ扩散轨迹与深度判断保留。不能据此宣称24粒子每帧都可见，详见 [Scene说明](scene.md)。

音频采样不是人的听感，headless Chromium含 `--mute-audio`；未请求截图时的默认 `screenshot_ok=true`也不表示截图成功。实体按键、FN／SIGTERM、屏幕／扬声器耳机、玩家理解与G07品质冻结继续依赖实际验收。
